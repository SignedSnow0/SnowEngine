#pragma once

#include <memory>

#include "Core/Types.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
struct BloomSettings {
    f32 Threshold{1.0f};
    f32 Radius{0.005f};
};

class BloomPass {
public:
    BloomPass(u32 mipLevels);

    void Setup(const std::vector<std::shared_ptr<Texture>> &sceneTextures,
               const std::vector<std::shared_ptr<Texture>> &bloomTextures,
               uvec2 size);
    u32 GetMipLevels() const { return mBloomMipLevels; }
    BloomSettings GetBloomSettings() const { return mBloomSettings; }
    void SetBloomSettings(const BloomSettings &bloomSettings) {
        mBloomSettings = bloomSettings;
    }

    void Render(const std::shared_ptr<CommandBuffer> &commandBuffer);

private:
    BloomSettings mBloomSettings;
    u32 mBloomMipLevels;
    uvec2 mSize;

    std::shared_ptr<ComputePipeline> mBloomDownsamplePipeline;
    std::shared_ptr<ComputePipeline> mBloomUpsamplePipeline;

    std::vector<std::vector<std::shared_ptr<DescriptorSet>>>
        mBloomDownsampleDescriptorSets;
    std::vector<std::vector<std::shared_ptr<DescriptorSet>>>
        mBloomUpsampleDescriptorSets;

    std::vector<std::shared_ptr<Texture>> mSceneTextures;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;
};
} // namespace SnowEngine