#pragma once

#include <cstdint>
#include <string>

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkGraphicsPipeline.h"

namespace SnowEngine {
class Texture {
public:
    Texture(std::shared_ptr<VkCore> core, const std::string &filePath);

    void Bind(VkDescriptorSet *descriptorSet, const std::string &binding,
              uint32_t frameIndex);

private:
    std::shared_ptr<VkCore> mCore;

    std::unique_ptr<VkImage> mImage;
    std::unique_ptr<VkImageSampler> mSampler;
};
} // namespace SnowEngine