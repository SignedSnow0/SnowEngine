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

    void Bind(VkCommandBuffer *commandBuffer, VkDescriptorSet *descriptorSet,
              const std::string &binding);

private:
    VkCore *mCore;
    VkImage *mImage;
    VkImageSampler *mSampler;
};
} // namespace SnowEngine