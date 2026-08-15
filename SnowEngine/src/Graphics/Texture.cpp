#include "Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Core/Logger.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkDescriptorSet.hpp"

namespace SnowEngine {
stbi_uc *LoadImage(const std::string &filePath, int *width, int *height,
                   int *channels) {
    stbi_uc *data =
        stbi_load(filePath.c_str(), width, height, channels, STBI_rgb_alpha);
    if (!data) {
        LOG_ERROR("Failed to load image: {}", filePath);
        return nullptr;
    }
    return data;
}

Texture::Texture(std::shared_ptr<Vulkan::VkCore> core,
                 const std::string &filePath)
    : mCore(core) {
    int width, height, channels;
    stbi_uc *data = LoadImage(filePath, &width, &height, &channels);

    mImage = std::make_unique<Vulkan::VkImage>(mCore, width, height,
                                               VK_FORMAT_R8G8B8A8_SRGB, data);

    stbi_image_free(data);

    mSampler = std::make_unique<Vulkan::VkImageSampler>(mCore);
}

void Texture::Bind(std::shared_ptr<Vulkan::VkDescriptorSet> descriptorSet,
                   const std::string &binding, uint32_t frameIndex) {
    descriptorSet->BindImage(binding, mImage.get(), mSampler.get(), frameIndex);
}
} // namespace SnowEngine