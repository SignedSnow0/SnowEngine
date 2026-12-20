#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
class ComputePipeline;
class DescriptorSet;
class Texture;
class CommandBuffer;

/**
 * @brief Bloom post-processing parameters.
 */
struct BloomSettings {
    f32 Threshold{1.0f}; ///< Luminance threshold for bloom extraction.
    f32 Radius{0.005f};  ///< Bloom blur radius.
};

/**
 * @brief Computes and renders a bloom effect using a downsample/upsample mip
 * chain.
 */
class BloomPass {
public:
    /**
     * @brief Constructs a bloom pass with the given number of mip levels.
     *
     * @param mipLevels The number of bloom mip levels.
     */
    BloomPass(u32 mipLevels);

    /**
     * @brief Configures the pass for the current scene and bloom textures.
     *
     * @param sceneTextures The scene textures to read from.
     * @param bloomTextures The bloom mip chain textures to write to.
     * @param size The viewport size in pixels.
     */
    void Setup(const std::vector<std::shared_ptr<Texture>> &sceneTextures,
               const std::vector<std::shared_ptr<Texture>> &bloomTextures,
               uvec2 size);
    /**
     * @brief Computes the number of bloom mip levels for a viewport extent.
     *
     * @param extent The viewport extent.
     * @return u32 The number of mip levels.
     */
    u32 ComputeMipLevelsForExtent(uvec2 extent) const;
    /**
     * @brief Gets the number of mip levels in use.
     *
     * @return u32 The bloom mip level count.
     */
    u32 GetMipLevels() const { return mBloomMipLevels; }
    /**
     * @brief Gets the current bloom settings.
     *
     * @return BloomSettings The bloom settings.
     */
    BloomSettings GetBloomSettings() const { return mBloomSettings; }
    /**
     * @brief Sets the bloom settings.
     *
     * @param bloomSettings The new bloom settings.
     */
    void SetBloomSettings(const BloomSettings &bloomSettings) {
        mBloomSettings = bloomSettings;
    }

    /**
     * @brief Records the bloom compute dispatches into a command buffer.
     *
     * @param commandBuffer The command buffer to record into.
     */
    void Render(const std::shared_ptr<CommandBuffer> &commandBuffer);

private:
    BloomSettings mBloomSettings;
    u32 mMaxBloomMipLevels;
    u32 mBloomMipLevels;
    uvec2 mSize;

    std::shared_ptr<ComputePipeline> mBloomDownsamplePipeline;
    std::shared_ptr<ComputePipeline> mBloomUpsamplePipeline;

    std::vector<std::shared_ptr<DescriptorSet>> mBloomDownsampleDescriptorSets;
    std::vector<std::shared_ptr<DescriptorSet>> mBloomUpsampleDescriptorSets;

    std::vector<std::shared_ptr<Texture>> mSceneTextures;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;
};
} // namespace SnowEngine