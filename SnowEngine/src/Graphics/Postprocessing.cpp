#include "Postprocessing.h"

#include <algorithm>
#include <cmath>

#include "Core/Application.h"
#include "Core/Assets/AssetLoader.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
BloomPass::BloomPass(u32 mipLevels)
    : mMaxBloomMipLevels(std::max(1u, mipLevels)),
      mBloomMipLevels(std::max(1u, mipLevels)) {
    Asset<Shader> bloomDownsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomDownsample.comp", ShaderStage::Compute);
    Asset<Shader> bloomUpsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomUpsample.comp", ShaderStage::Compute);

    mBloomDownsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomDownsampleShader));
    mBloomUpsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomUpsampleShader));
}

u32 BloomPass::ComputeMipLevelsForExtent(uvec2 extent) const {
    const u32 maxDim = std::max(1u, std::max(extent.x, extent.y));
    const u32 maxValidMips =
        static_cast<u32>(std::floor(std::log2(static_cast<f64>(maxDim)))) + 1u;
    return std::clamp(mMaxBloomMipLevels, 1u, maxValidMips);
}

void BloomPass::Setup(
    const std::vector<std::shared_ptr<Texture>> &sceneTextures,
    const std::vector<std::shared_ptr<Texture>> &bloomTextures, uvec2 size) {
    mSceneTextures = sceneTextures;
    mBloomTextures = bloomTextures;
    mSize = size;
    mBloomMipLevels = ComputeMipLevelsForExtent(size);

    const u32 imageCount = static_cast<u32>(mSceneTextures.size());
    const u32 frameCount =
        std::max(imageCount, Application::Get()->GetFrameCount());

    mBloomDownsampleDescriptorSets.resize(mBloomMipLevels);
    mBloomUpsampleDescriptorSets.resize(
        mBloomMipLevels > 0 ? mBloomMipLevels - 1 : 0);

    for (u32 mip = 0; mip < mBloomMipLevels; mip++) {
        auto &descriptorSet = mBloomDownsampleDescriptorSets[mip];
        descriptorSet = std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
            mBloomDownsamplePipeline.get(), 0, frameCount));

        for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
            if (mip == 0) {
                descriptorSet->BindTexture(
                    "uSourceTexture", mSceneTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly);
            } else {
                descriptorSet->BindTexture(
                    "uSourceTexture", mBloomTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly, mip - 1);
            }

            descriptorSet->BindImage("uOutputImage",
                                     mBloomTextures[frameIndex]->GetImage(),
                                     frameIndex, ImageLayout::General, mip);
        }
    }

    if (mBloomMipLevels > 1) {
        for (u32 mip = mBloomMipLevels - 1; mip > 0; mip--) {
            const u32 targetMip = mip - 1;
            auto &descriptorSet = mBloomUpsampleDescriptorSets[targetMip];
            descriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    mBloomUpsamplePipeline.get(), 0, frameCount));

            for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
                descriptorSet->BindTexture(
                    "uLowerMipTexture", mBloomTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly, mip);

                descriptorSet->BindImage(
                    "uTargetMipImage", mBloomTextures[frameIndex]->GetImage(),
                    frameIndex, ImageLayout::General, targetMip);
            }
        }
    }
}

void BloomPass::Render(const std::shared_ptr<CommandBuffer> &commandBuffer) {
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    mSceneTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    mBloomDownsamplePipeline->Bind(commandBuffer);

    for (u32 mipLevel = 0; mipLevel < mBloomMipLevels; mipLevel++) {
        u32 currentWidth = std::max(1u, mSize.x >> mipLevel);
        u32 currentHeight = std::max(1u, mSize.y >> mipLevel);

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, mipLevel, 1);

        u32 groupCountX = (currentWidth + 15) / 16;
        u32 groupCountY = (currentHeight + 15) / 16;

        struct DownSampleSettings {
            i32 uMipLevel;
            f32 treshold;
        } settings;
        settings.uMipLevel = static_cast<i32>(mipLevel);
        settings.treshold = mBloomSettings.Threshold;

        mBloomDownsamplePipeline->PushConstant(
            commandBuffer, "Settings", &settings, sizeof(DownSampleSettings));
        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomDownsampleDescriptorSets[mipLevel];
        mBloomDownsamplePipeline->BindDescriptorSet(commandBuffer,
                                                    descriptorSet);

        mBloomDownsamplePipeline->Dispatch(commandBuffer,
                                           {groupCountX, groupCountY});

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, mipLevel, 1);
    }

    mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    if (mBloomMipLevels <= 1) {
        return;
    }

    mBloomUpsamplePipeline->Bind(commandBuffer);

    for (u32 mipLevel = mBloomMipLevels - 1; mipLevel > 0; mipLevel--) {
        u32 targetMip = mipLevel - 1;
        u32 targetWidth = std::max(1u, mSize.x >> targetMip);
        u32 targetHeight = std::max(1u, mSize.y >> targetMip);

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, targetMip, 1);

        u32 groupCountX = (targetWidth + 15) / 16;
        u32 groupCountY = (targetHeight + 15) / 16;

        struct UpsampleSettings {
            f32 FilterRadius;
        } upSettings{.FilterRadius = mBloomSettings.Radius};
        mBloomUpsamplePipeline->PushConstant(
            commandBuffer, "Settings", &upSettings, sizeof(UpsampleSettings));

        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomUpsampleDescriptorSets[targetMip];
        mBloomUpsamplePipeline->BindDescriptorSet(commandBuffer, descriptorSet);

        mBloomUpsamplePipeline->Dispatch(commandBuffer,
                                         {groupCountX, groupCountY});

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, targetMip, 1);
    }
}
} // namespace SnowEngine