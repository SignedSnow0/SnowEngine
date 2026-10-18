#include "ProbePlacer.h"

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
ProbePlacer::ProbePlacer() {
    Asset<Shader> probePlacementShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/placeFixedProbes.comp",
        ShaderStage::Compute);

    std::shared_ptr<ComputePipeline> probePlacementPipeline =
        std::shared_ptr<ComputePipeline>(
            ComputePipeline::Create(probePlacementShader));

    mProbePlacementPipeline = AssetLoader::LoadPipeline(
        "ProbePlacementPipeline", probePlacementPipeline);
}

void ProbePlacer::EnsureCapacity(u32 imageCount) {
    if (mProbePlacementDescriptorSet && imageCount == mImageCount) {
        return;
    }

    mImageCount = imageCount;
    mProbePlacementDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mProbePlacementPipeline.Get(), 0, imageCount));
    mDepthTextures.assign(imageCount, nullptr);
    mNormalTextures.assign(imageCount, nullptr);
}

Texture *ProbePlacer::GetDepthTexture(u32 frameIndex,
                                      const std::shared_ptr<Image> &image) {
    if (frameIndex >= mDepthTextures.size() || !image) {
        return nullptr;
    }
    auto &slot = mDepthTextures[frameIndex];
    if (!slot || slot->GetImage() != image.get()) {
        slot = std::make_shared<Texture>(
            image, ImageSampler::Create(AddressMode::ClampToEdge,
                                        FilterMode::Nearest));
    }
    return slot.get();
}

Texture *ProbePlacer::GetNormalTexture(u32 frameIndex,
                                       const std::shared_ptr<Image> &image) {
    if (frameIndex >= mNormalTextures.size() || !image) {
        return nullptr;
    }
    auto &slot = mNormalTextures[frameIndex];
    if (!slot || slot->GetImage() != image.get()) {
        slot = std::make_shared<Texture>(
            image, ImageSampler::Create(AddressMode::ClampToEdge,
                                        FilterMode::Nearest));
    }
    return slot.get();
}
} // namespace SnowEngine
