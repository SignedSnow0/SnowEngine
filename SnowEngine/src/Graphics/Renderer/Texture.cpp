#include "Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkGui.h"
#include "RHI/VkImage.h"
#include "RHI/VkMemoryPool.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {
stbi_uc *LoadImage(const std::string &filePath, i32 *width, i32 *height,
                   i32 *channels) {
    stbi_uc *data =
        stbi_load(filePath.c_str(), width, height, channels, STBI_rgb_alpha);
    if (!data) {
        LOG_ERROR("Failed to load image: {}", filePath);
        return nullptr;
    }

    return data;
}

ImageSampler *ImageSampler::Create(AddressMode addressMode,
                                   FilterMode filterMode,
                                   BorderColor borderColor,
                                   CompareOp compareOp) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImageSampler(vkCore, addressMode, filterMode,
                                      borderColor, compareOp);
}

static VkImageUsageFlags DeriveImageUsageFlags(ImageLayout layout,
                                               ImageUsage usage) {
    if (usage == ImageUsage::None) {
        // Keep the historical behaviour: derive a sensible set of usages from
        // the initial layout when the caller does not specify any.
        if (layout == ImageLayout::ColorAttachment) {
            return VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT;
        } else if (layout == ImageLayout::DepthStencilAttachment) {
            return VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT;
        } else {
            return VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
                   VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        }
    }

    VkImageUsageFlags vkUsage{};
    if (HasImageUsage(usage, ImageUsage::Sampled)) {
        vkUsage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::Storage)) {
        vkUsage |= VK_IMAGE_USAGE_STORAGE_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::ColorAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::DepthStencilAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::InputAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::TransferSrc)) {
        vkUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::TransferDst)) {
        vkUsage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    return vkUsage;
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     const void *data, ImageLayout layout, u32 mipLevels,
                     bool separateViews, const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(vkCore, width, height,
                               Vulkan::ConvertImageFormat(format),
                               Vulkan::ConvertImageLayout(layout), data, 1,
                               mipLevels, separateViews, nullptr, debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     ImageLayout layout, u32 layerCount, u32 mipLevels,
                     bool separateViews, u32 sampleCount, ImageUsage usage,
                     const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(
        vkCore, width, height, Vulkan::ConvertImageFormat(format),
        DeriveImageUsageFlags(layout, usage),
        Vulkan::ConvertImageLayout(layout), layerCount, mipLevels,
        separateViews, sampleCount, nullptr, debugName);
}

Image *Image::CreateUnbound(u32 width, u32 height, ImageFormat format,
                            ImageLayout layout, u32 layerCount, u32 mipLevels,
                            bool separateViews, u32 sampleCount,
                            const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(
        vkCore, width, height, Vulkan::ConvertImageFormat(format),
        DeriveImageUsageFlags(layout, ImageUsage::None),
        Vulkan::ConvertImageLayout(layout), layerCount, mipLevels,
        separateViews, sampleCount, debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     ImageLayout layout, u32 layerCount, u32 mipLevels,
                     bool separateViews, u32 sampleCount, ImageUsage usage,
                     const std::shared_ptr<MemoryPool> &memoryPool,
                     const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(
        vkCore, width, height, Vulkan::ConvertImageFormat(format),
        DeriveImageUsageFlags(layout, usage),
        Vulkan::ConvertImageLayout(layout), layerCount, mipLevels,
        separateViews, sampleCount,
        std::dynamic_pointer_cast<Vulkan::VkMemoryPool>(memoryPool),
        debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     const void *data, ImageLayout layout, u32 mipLevels,
                     bool separateViews,
                     const std::shared_ptr<MemoryPool> &memoryPool,
                     const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkImage(
        vkCore, width, height, Vulkan::ConvertImageFormat(format),
        Vulkan::ConvertImageLayout(layout), data, 1, mipLevels, separateViews,
        std::dynamic_pointer_cast<Vulkan::VkMemoryPool>(memoryPool),
        debugName);
}

Texture::Texture(const std::string &filePath, const std::string &debugName) {
    i32 width, height, channels;
    stbi_uc *data = LoadImage(filePath, &width, &height, &channels);

    u32 mipLevels =
        static_cast<u32>(std::floor(std::log2(std::max(width, height)))) + 1;

    auto vkCore = Application::Get()->GetGraphicsCore();
    mImage = std::shared_ptr<Image>(Image::Create(
        width, height, ImageFormat::R8G8B8A8_UNORM, data,
        ImageLayout::ShaderReadOnly, mipLevels, false, debugName));

    stbi_image_free(data);

    mSampler = std::unique_ptr<ImageSampler>(ImageSampler::Create());
}

Texture::Texture(const void *data, u32 width, u32 height, ImageFormat format,
                 u32 mipLevels, const std::string &debugName) {
    auto vkCore = Application::Get()->GetGraphicsCore();
    mImage = std::shared_ptr<Image>(Image::Create(width, height, format, data,
                                                  ImageLayout::ShaderReadOnly,
                                                  mipLevels, false, debugName));

    mSampler = std::unique_ptr<ImageSampler>(ImageSampler::Create());
}

Texture::Texture(const std::shared_ptr<Image> &image, ImageSampler *sampler)
    : mImage(image) {
    if (sampler) {
        mSampler = std::unique_ptr<ImageSampler>(sampler);
    } else {
        mSampler = std::unique_ptr<ImageSampler>(ImageSampler::Create());
    }
}

ImTextureID Texture::GetImGuiTexture() {
    if (mImGuiTextureId == 0) {
        mImGuiTextureId = Vulkan::VkGui::GetImGuiTexture(
            reinterpret_cast<Vulkan::VkImage *>(mImage.get()),
            reinterpret_cast<Vulkan::VkImageSampler *>(mSampler.get()));
    }
    return mImGuiTextureId;
}
} // namespace SnowEngine