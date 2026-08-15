#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace SnowEngine {
namespace Vulkan {
class VkCore;
class VkImage;
class VkImageSampler;
class VkDescriptorSet;
} // namespace Vulkan

class Texture {
public:
    Texture(std::shared_ptr<Vulkan::VkCore> core, const std::string &filePath);

    void Bind(std::shared_ptr<Vulkan::VkDescriptorSet> descriptorSet,
              const std::string &binding, uint32_t frameIndex);

private:
    std::shared_ptr<Vulkan::VkCore> mCore;

    std::unique_ptr<Vulkan::VkImage> mImage;
    std::unique_ptr<Vulkan::VkImageSampler> mSampler;
};
} // namespace SnowEngine