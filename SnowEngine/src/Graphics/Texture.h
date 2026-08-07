#pragma once

#include <cstdint>
#include <string>

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkGraphicsPipeline.h"

namespace SnowEngine {
class Texture {
public:
    Texture(VkCore *core, const std::string &filePath);
    ~Texture();

    void Bind(VkDescriptorSet *descriptorSet, const std::string &binding,
              uint32_t frameIndex);

private:
    VkCore *mCore;
    VkImage *mImage;
    VkImageSampler *mSampler;
};
} // namespace SnowEngine