#include "Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkDescriptorSet.hpp"
#include "RHI/VkGui.h"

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

VkFormat GetVkFormatFromImageFormat(ImageFormat format) {
    switch (format) {
    case ImageFormat::R8G8B8A8_UNORM:
        return VK_FORMAT_R8G8B8A8_UNORM;
    case ImageFormat::B8G8R8A8_SRGB:
        return VK_FORMAT_B8G8R8A8_SRGB;
    case ImageFormat::R8G8B8A8_SRGB:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case ImageFormat::B8G8R8A8_UNORM:
        return VK_FORMAT_B8G8R8A8_UNORM;
    case ImageFormat::D32_SFLOAT:
        return VK_FORMAT_D32_SFLOAT;
    case ImageFormat::D24_UNORM_S8_UINT:
        return VK_FORMAT_D24_UNORM_S8_UINT;
    default:
        LOG_ERROR("Unsupported image format");
        return VK_FORMAT_UNDEFINED;
    }
}

ImageSampler *ImageSampler::Create() {
    auto vkCore = Application::Get()->GetGraphicsCore();
    return new Vulkan::VkImageSampler(vkCore);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     const void *data) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(vkCore, width, height,
                               GetVkFormatFromImageFormat(format), data);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(
        vkCore, width, height, GetVkFormatFromImageFormat(format),
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        VK_IMAGE_LAYOUT_GENERAL);
}

Texture::Texture(const std::string &filePath) {
    int width, height, channels;
    stbi_uc *data = LoadImage(filePath, &width, &height, &channels);

    auto vkCore = Application::Get()->GetGraphicsCore();
    mImage = std::shared_ptr<Image>(
        Image::Create(width, height, ImageFormat::R8G8B8A8_UNORM, data));

    stbi_image_free(data);

    mSampler = std::unique_ptr<ImageSampler>(ImageSampler::Create());
}

Texture::Texture(const std::shared_ptr<Image> &image)
    : mImage(image),
      mSampler(std::unique_ptr<ImageSampler>(ImageSampler::Create())) {}

ImTextureID Texture::GetImGuiTexture() {
    if (mImGuiTextureId == 0) {
        mImGuiTextureId = Vulkan::VkGui::GetImGuiTexture(
            reinterpret_cast<Vulkan::VkImage *>(mImage.get()),
            reinterpret_cast<Vulkan::VkImageSampler *>(mSampler.get()));
    }
    return mImGuiTextureId;
}
} // namespace SnowEngine