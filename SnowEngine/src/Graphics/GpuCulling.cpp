#include "Graphics/GpuCulling.h"

#include <algorithm>

#include "Core/AssetLoader.h"
#include "Graphics/GpuScene.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {

void GpuCulling::Initialize(u32 imageCount) {
    mImageCount = imageCount;

    if (!mPipeline) {
        Asset<Shader> cullShader = AssetLoader::LoadShader(
            "SnowEngine/assets/shaders/gpuCull.comp", ShaderStage::Compute);

        mPipeline = std::shared_ptr<ComputePipeline>(
            ComputePipeline::Create(cullShader, "GpuCullingPipeline"));
    }

    if (!mDummyHzbTexture) {
        // Occlusion is off for cascades and the prepass, but the shared
        // descriptor layout always declares the HZB sampler.
        f32 one = 1.0f;
        mDummyHzbImage = std::shared_ptr<Image>(Image::Create(
            1, 1, ImageFormat::R32_SFLOAT, &one,
            ImageLayout::ShaderReadOnly, 1, false, "GpuCullDummyHzb"));
        mDummyHzbTexture = std::make_shared<Texture>(
            mDummyHzbImage,
            ImageSampler::Create(AddressMode::ClampToEdge, FilterMode::Nearest,
                                 BorderColor::OpaqueBlack, CompareOp::Always));
    }

    // Per-view buffers and descriptor sets are created lazily; dropping the
    // view list is enough to pick up a new swapchain image count.
    mViews.clear();

    // The task shader always writes its counters, including on the CPU
    // draw-list path, so keep a valid zeroed binding for every image slot.
    mFallbackStats.clear();
    for (u32 i = 0; i < imageCount; ++i) {
        auto stats = std::unique_ptr<IndirectBuffer<u32>>(
            IndirectBuffer<u32>::Create(kStatsElementCount,
                                        MeshManager::Get().GetFramePool(),
                                        "GpuCullingFallbackStats"));
        u32 zeros[kStatsElementCount]{};
        stats->Update(zeros, 0, kStatsElementCount);
        mFallbackStats.push_back(std::move(stats));
    }
}

void GpuCulling::Resize(u32 imageCount) {
    if (imageCount == mImageCount) {
        return;
    }
    Initialize(imageCount);
}

void GpuCulling::Record(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        u32 viewIndex, u32 frameIndex, const mat4 &viewProj,
                        const mat4 &view, const mat4 &proj,
                        const std::array<vec4, 6> &frustumPlanes,
                        GpuScene &gpuScene, u32 entityCount, Texture *hzb,
                        uvec2 hzbExtent, u32 hzbMipCount, b8 occlusion) {
    View &viewSlot = EnsureView(viewIndex);

    // Create the view's output buffers first so consumers can always bind
    // them, even when the scene is empty.
    EnsureCapacity(viewSlot, frameIndex, entityCount);

    auto *instances = GetDrawInstances(viewIndex, frameIndex);
    auto *commands = GetIndirect(viewIndex, frameIndex);
    auto *count = GetDrawCount(viewIndex, frameIndex);
    auto *entities = gpuScene.GetEntities(frameIndex);
    if (!instances || !commands || !count || !entities) {
        return;
    }

    // Zero the counter block every frame. Element 0 is the atomic instance
    // count; the task shader accumulates meshlets and vertices in the other
    // elements. This is a CPU write at record time; the image slot was
    // re-acquired, so the previous submission that used it has completed.
    u32 zeros[kStatsElementCount]{};
    count->Update(zeros, 0, kStatsElementCount);
    if (frameIndex < viewSlot.statsPending.size()) {
        viewSlot.statsPending[frameIndex] = true;
    }

    GpuCullCameraData camera{
        .ViewProj = viewProj,
        .View = view,
        .Proj = proj,
        .FrustumPlanes = frustumPlanes,
        .HzbSize = vec4(static_cast<f32>(hzbExtent.x),
                        static_cast<f32>(hzbExtent.y),
                        hzbExtent.x > 0 ? 1.0f / hzbExtent.x : 0.0f,
                        hzbExtent.y > 0 ? 1.0f / hzbExtent.y : 0.0f),
        .EntityCount = entityCount,
        .HzbMipCount = hzb ? hzbMipCount : 0u,
        .EnableOcclusion = (occlusion && hzb) ? 1u : 0u,
    };
    viewSlot.cameraBuffers[frameIndex]->Update(&camera);

    if (entityCount == 0) {
        // Nothing to cull; the counter stays at zero so the indirect draw
        // dispatches nothing.
        return;
    }

    mPipeline->Bind(commandBuffer);

    const std::shared_ptr<DescriptorSet> &descriptorSet =
        viewSlot.descriptorSets[frameIndex];
    descriptorSet->BindStorageBuffer(0, entities, frameIndex);
    descriptorSet->BindStorageBuffer(1, instances, frameIndex);
    descriptorSet->BindIndirectBuffer(2, commands, frameIndex);
    descriptorSet->BindIndirectBuffer(3, count, frameIndex);
    descriptorSet->BindUniformBuffer(4,
                                     viewSlot.cameraBuffers[frameIndex].get(),
                                     frameIndex);
    descriptorSet->BindTexture(
        5, hzb ? hzb : mDummyHzbTexture.get(), frameIndex,
        ImageLayout::ShaderReadOnly);

    mPipeline->BindDescriptorSet(commandBuffer, descriptorSet);

    mPipeline->Dispatch(commandBuffer,
                        (entityCount + kGroupSize - 1) / kGroupSize);

    // Make the compacted instances/commands/count visible to the indirect
    // draw and to the task shader that reads the instances back.
    commandBuffer->MemoryBarrierIndirect();
}

GpuCulling::View &GpuCulling::EnsureView(u32 viewIndex) {
    if (mViews.size() <= viewIndex) {
        mViews.resize(viewIndex + 1);
    }
    return mViews[viewIndex];
}

void GpuCulling::EnsureCapacity(View &view, u32 frameIndex,
                                u32 maxDrawCount) {
    if (view.drawInstances.size() < mImageCount) {
        view.drawInstances.resize(mImageCount);
        view.drawCommands.resize(mImageCount);
        view.drawCounts.resize(mImageCount);
        view.cameraBuffers.resize(mImageCount);
        view.descriptorSets.resize(mImageCount);
        view.statsPending.resize(mImageCount, false);
    }
    if (frameIndex >= mImageCount) {
        return;
    }

    if (!view.drawInstances[frameIndex]) {
        static constexpr u32 kInitialCapacity = 256;
        u32 capacity = std::max(maxDrawCount, kInitialCapacity);

        MemoryPool *framePool = MeshManager::Get().GetFramePool();

        view.drawInstances[frameIndex] =
            std::shared_ptr<StorageBuffer<MeshDrawInstance>>(
                StorageBuffer<MeshDrawInstance>::Create(
                    capacity, framePool, "GpuCulledInstances"));

        view.drawCommands[frameIndex] =
            std::unique_ptr<IndirectBuffer<MeshTasksIndirectCommand>>(
                IndirectBuffer<MeshTasksIndirectCommand>::Create(
                    capacity, framePool, "GpuCulledCommands"));

        // Element 0 is the atomic draw counter; the extra elements pad the
        // buffer to a comfortable SSBO binding size.
        view.drawCounts[frameIndex] = std::unique_ptr<IndirectBuffer<u32>>(
            IndirectBuffer<u32>::Create(64, framePool, "GpuDrawCount"));

        view.cameraBuffers[frameIndex] =
            std::unique_ptr<UniformBuffer<GpuCullCameraData>>(
                UniformBuffer<GpuCullCameraData>::Create(
                    nullptr, nullptr, "GpuCullCameraUBO_" +
                                          std::to_string(frameIndex)));
    } else if (view.drawInstances[frameIndex]->GetCapacity() < maxDrawCount) {
        u32 capacity = std::max(
            maxDrawCount, view.drawInstances[frameIndex]->GetCapacity() * 2);
        view.drawInstances[frameIndex]->Resize(capacity);
        view.drawCommands[frameIndex]->Resize(capacity);
    }

    // Descriptor sets reference the buffers, so create them once the buffers
    // for this frame exist.
    if (!view.descriptorSets[frameIndex]) {
        view.descriptorSets[frameIndex] = std::shared_ptr<DescriptorSet>(
            DescriptorSet::Create(mPipeline.get(), 0, mImageCount));
    }
}

StorageBuffer<MeshDrawInstance> *
GpuCulling::GetDrawInstances(u32 viewIndex, u32 frameIndex) const {
    if (viewIndex >= mViews.size() ||
        frameIndex >= mViews[viewIndex].drawInstances.size()) {
        return nullptr;
    }
    return mViews[viewIndex].drawInstances[frameIndex].get();
}

IndirectBuffer<MeshTasksIndirectCommand> *
GpuCulling::GetIndirect(u32 viewIndex, u32 frameIndex) const {
    if (viewIndex >= mViews.size() ||
        frameIndex >= mViews[viewIndex].drawCommands.size()) {
        return nullptr;
    }
    return mViews[viewIndex].drawCommands[frameIndex].get();
}

IndirectBuffer<u32> *GpuCulling::GetDrawCount(u32 viewIndex,
                                             u32 frameIndex) const {
    if (viewIndex >= mViews.size() ||
        frameIndex >= mViews[viewIndex].drawCounts.size()) {
        return nullptr;
    }
    return mViews[viewIndex].drawCounts[frameIndex].get();
}

bool GpuCulling::ConsumeViewStats(u32 viewIndex, u32 frameIndex,
                                  GpuViewStats &out) {
    if (viewIndex >= mViews.size()) {
        return false;
    }
    View &view = mViews[viewIndex];
    if (frameIndex >= view.drawCounts.size() ||
        frameIndex >= view.statsPending.size() || !view.statsPending[frameIndex]) {
        return false;
    }

    auto *countBuffer = view.drawCounts[frameIndex].get();
    view.statsPending[frameIndex] = false;
    if (!countBuffer) {
        return false;
    }

    const u32 *pData = static_cast<const u32 *>(countBuffer->GetDataPointer());
    if (!pData) {
        return false;
    }

    out.Instances = pData[kStatsElementInstances];
    out.Meshlets = pData[kStatsElementMeshlets];
    out.Vertices = pData[kStatsElementVertices];
    return true;
}

void GpuCulling::DiscardViewStats(u32 viewIndex, u32 frameIndex) {
    if (viewIndex >= mViews.size()) {
        return;
    }
    View &view = mViews[viewIndex];
    if (frameIndex < view.statsPending.size()) {
        view.statsPending[frameIndex] = false;
    }
}

void GpuCulling::ResetViewStats(u32 viewIndex) {
    if (viewIndex >= mViews.size()) {
        return;
    }
    std::fill(mViews[viewIndex].statsPending.begin(),
              mViews[viewIndex].statsPending.end(), false);
}

void GpuCulling::ResetStats() {
    for (View &view : mViews) {
        std::fill(view.statsPending.begin(), view.statsPending.end(), false);
    }
}

IndirectBuffer<u32> *GpuCulling::GetFallbackStats(u32 frameIndex) const {
    if (frameIndex >= mFallbackStats.size()) {
        return nullptr;
    }
    return mFallbackStats[frameIndex].get();
}
} // namespace SnowEngine
