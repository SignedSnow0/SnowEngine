#include "Graphics/AutoExposure.h"

#include <algorithm>
#include <cmath>

#include "Core/Assets/AssetLoader.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
void AutoExposure::OnAttach() {
    Asset<Shader> histogramShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/post/luminanceHistogram.comp",
        ShaderStage::Compute);
    mHistogramPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(histogramShader, "LuminanceHistogramPipeline"));

    Asset<Shader> adaptShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/post/exposureAdapt.comp",
        ShaderStage::Compute);
    mAdaptPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(adaptShader, "ExposureAdaptPipeline"));

    AdaptedExposureData initial{};
    mExposureBuffer = std::shared_ptr<StorageBuffer<AdaptedExposureData>>(
        StorageBuffer<AdaptedExposureData>::Create(
            &initial, 1, nullptr, "AdaptedExposureBuffer"));
    mResetAdaptation = true;
}

void AutoExposure::OnUpdate(f32 deltaTime) {
    mDeltaTime = std::clamp(deltaTime, 0.0f, 0.25f);
}

void AutoExposure::Reset() { mResetAdaptation = true; }

void AutoExposure::AddPasses(RenderGraph &graph, uvec2 extent,
                             ResourceHandle sceneColorHandle) {
    struct HistogramPassData {
        BufferHandle histogram;
        uvec2 extent;
    };

    graph.AddPass<HistogramPassData>(
        "Luminance Histogram", PassType::Compute,
        [this, extent, sceneColorHandle](RgBuilder &builder,
                                         HistogramPassData &passData) {
            passData.histogram = builder.CreateBuffer(
                "LuminanceHistogram",
                {.Size = static_cast<u64>(kHistogramBins) * sizeof(u32)});
            builder.ReadTexture(sceneColorHandle, ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.histogram, ResourceUsage::ShaderWrite);

            mHistogramHandle = passData.histogram;
            passData.extent = extent;
        },
        [this](HistogramPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mSettings.Enabled || !mHistogramPipeline ||
                !mHistogramDescriptorSet) {
                return;
            }
            auto histBuf = ctx.GetBuffer(passData.histogram);
            if (!histBuf) {
                return;
            }

            cmd->FillBuffer(histBuf.get(), 0,
                            static_cast<u64>(kHistogramBins) * sizeof(u32), 0u);
            cmd->MemoryBarrier();

            const f32 minLog = mSettings.MinLogLuminance;
            const f32 logRange =
                std::max(mSettings.MaxLogLuminance - minLog, 0.5f);

            struct HistogramPush {
                f32 MinLogLuminance;
                f32 InvLogLuminanceRange;
                u32 Width;
                u32 Height;
            } push{minLog, 1.0f / logRange, passData.extent.x,
                   passData.extent.y};

            mHistogramPipeline->Bind(cmd);
            mHistogramPipeline->PushConstant(cmd, "PushConstants", &push,
                                             sizeof(push));
            mHistogramPipeline->BindDescriptorSet(cmd, mHistogramDescriptorSet);
            mHistogramPipeline->Dispatch(
                cmd, uvec2{(passData.extent.x + 15u) / 16u,
                           (passData.extent.y + 15u) / 16u});
        });

    struct AdaptPassData {
        BufferHandle histogram;
    };

    graph.AddPass<AdaptPassData>(
        "Exposure Adapt", PassType::Compute,
        [this](RgBuilder &builder, AdaptPassData &passData) {
            passData.histogram = mHistogramHandle;
            mExposureBufferHandle = builder.CreateBuffer(
                "AutoExposureSyncToken", {.Size = sizeof(AdaptedExposureData)});
            builder.ReadBuffer(mHistogramHandle, ResourceUsage::ShaderRead);
            builder.WriteBuffer(mExposureBufferHandle,
                                ResourceUsage::ShaderWrite);
        },
        [this]([[maybe_unused]] AdaptPassData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mSettings.Enabled || !mAdaptPipeline ||
                !mAdaptDescriptorSet || !mExposureBuffer) {
                return;
            }

            const f32 minLog = mSettings.MinLogLuminance;
            const f32 logRange =
                std::max(mSettings.MaxLogLuminance - minLog, 0.5f);
            const f32 lowPct = std::clamp(mSettings.LowPercent, 0.0f, 0.95f);
            const f32 highPct =
                std::clamp(mSettings.HighPercent, lowPct + 0.02f, 1.0f);

            struct AdaptPush {
                f32 MinLogLuminance;
                f32 LogLuminanceRange;
                f32 LowPercent;
                f32 HighPercent;
                f32 SpeedUp;
                f32 SpeedDown;
                f32 DeltaTime;
                f32 ExposureCompensationEV;
                u32 ResetFlag;
            } push{
                minLog,
                logRange,
                lowPct,
                highPct,
                std::max(mSettings.SpeedUp, 0.01f),
                std::max(mSettings.SpeedDown, 0.01f),
                mDeltaTime,
                mSettings.ExposureCompensationEV,
                mResetAdaptation ? 1u : 0u,
            };

            mAdaptPipeline->Bind(cmd);
            mAdaptPipeline->PushConstant(cmd, "PushConstants", &push,
                                         sizeof(push));
            mAdaptPipeline->BindDescriptorSet(cmd, mAdaptDescriptorSet);
            mAdaptPipeline->Dispatch(cmd, 1u);
            cmd->MemoryBarrier();

            mResetAdaptation = false;
        });
}

void AutoExposure::Rebuild(
    u32 imageCount, RenderGraph &graph,
    const std::vector<std::shared_ptr<Texture>> &sceneTextures) {
    if (!mHistogramPipeline || !mAdaptPipeline || !mExposureBuffer) {
        return;
    }

    mHistogramDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mHistogramPipeline.get(), 0, imageCount));
    mAdaptDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mAdaptPipeline.get(), 0, imageCount));

    constexpr u64 kHistBytes = static_cast<u64>(kHistogramBins) * sizeof(u32);
    for (u32 i = 0; i < imageCount; ++i) {
        auto histBuf = graph.GetBuffer(mHistogramHandle, i);
        if (!histBuf || i >= sceneTextures.size() || !sceneTextures[i]) {
            continue;
        }
        mHistogramDescriptorSet->BindTexture(
            "uSceneColor", sceneTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mHistogramDescriptorSet->BindStorageBuffer("Histogram", histBuf.get(),
                                                   i, 0, kHistBytes);

        mAdaptDescriptorSet->BindStorageBuffer("Histogram", histBuf.get(), i, 0,
                                               kHistBytes);
        mAdaptDescriptorSet->BindStorageBuffer("ExposureState",
                                               mExposureBuffer.get(), i);
    }
    mResetAdaptation = true;
}
} // namespace SnowEngine
