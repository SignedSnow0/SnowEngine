#pragma once

#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Graphics/Renderer/Pipeline.h"

namespace SnowEngine {
class DescriptorSet;
class Image;
class Texture;

class ProbePlacer {
public:
    ProbePlacer();

    void EnsureCapacity(u32 imageCount);

    const std::shared_ptr<DescriptorSet> &GetDescriptorSet() const {
        return mProbePlacementDescriptorSet;
    }

    const Asset<ComputePipeline> &GetPipeline() const {
        return mProbePlacementPipeline;
    }

    Texture *GetDepthTexture(u32 frameIndex,
                             const std::shared_ptr<Image> &image);
    Texture *GetNormalTexture(u32 frameIndex,
                              const std::shared_ptr<Image> &image);

private:
    Asset<ComputePipeline> mProbePlacementPipeline;

    std::shared_ptr<DescriptorSet> mProbePlacementDescriptorSet;
    u32 mImageCount{0};

    std::vector<std::shared_ptr<Texture>> mDepthTextures;
    std::vector<std::shared_ptr<Texture>> mNormalTextures;
};
} // namespace SnowEngine
