#include "Texture.h"

#include <algorithm>
#include <cmath>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/RenderDevice.h"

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
                                   BorderColor borderColor, CompareOp compareOp,
                                   f32 maxAnisotropy) {
    return Application::Get()->GetRenderDevice()->CreateImageSampler(
        addressMode, filterMode, borderColor, compareOp, maxAnisotropy);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     const void *data, ImageLayout layout, u32 mipLevels,
                     bool separateViews, const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateImage(
        width, height, format, data, layout, mipLevels, separateViews, nullptr,
        debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     ImageLayout layout, u32 layerCount, u32 mipLevels,
                     bool separateViews, u32 sampleCount, ImageUsage usage,
                     const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateImage(
        width, height, format, layout, layerCount, mipLevels, separateViews,
        sampleCount, usage, nullptr, debugName);
}

Image *Image::CreateUnbound(u32 width, u32 height, ImageFormat format,
                            ImageLayout layout, u32 layerCount, u32 mipLevels,
                            bool separateViews, u32 sampleCount,
                            ImageUsage usage, const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateUnboundImage(
        width, height, format, layout, layerCount, mipLevels, separateViews,
        sampleCount, usage, debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     ImageLayout layout, u32 layerCount, u32 mipLevels,
                     bool separateViews, u32 sampleCount, ImageUsage usage,
                     const std::shared_ptr<MemoryPool> &memoryPool,
                     const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateImage(
        width, height, format, layout, layerCount, mipLevels, separateViews,
        sampleCount, usage, memoryPool, debugName);
}

Image *Image::Create(u32 width, u32 height, ImageFormat format,
                     const void *data, ImageLayout layout, u32 mipLevels,
                     bool separateViews,
                     const std::shared_ptr<MemoryPool> &memoryPool,
                     const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateImage(
        width, height, format, data, layout, mipLevels, separateViews,
        memoryPool, debugName);
}

Texture::Texture(const std::string &filePath, const std::string &debugName)
    : Texture(filePath, ImageFormat::R8G8B8A8_UNORM, debugName) {}

Texture::Texture(const std::string &filePath, ImageFormat format,
                 const std::string &debugName) {
    i32 width = 0;
    i32 height = 0;
    i32 channels = 0;
    stbi_uc *data = LoadImage(filePath, &width, &height, &channels);

    if (!data || width <= 0 || height <= 0) {
        if (data) {
            stbi_image_free(data);
        }
        static constexpr u8 kFallbackPixel[4] = {255, 0, 255, 255};
        mImage = std::shared_ptr<Image>(
            Image::Create(1, 1, format, kFallbackPixel,
                          ImageLayout::ShaderReadOnly, 1, false, debugName));
    } else {
        const u32 mipLevels =
            static_cast<u32>(std::floor(
                std::log2(static_cast<f64>(std::max(width, height))))) +
            1u;

        mImage = std::shared_ptr<Image>(
            Image::Create(static_cast<u32>(width), static_cast<u32>(height),
                          format, data, ImageLayout::ShaderReadOnly, mipLevels,
                          false, debugName));

        stbi_image_free(data);
    }

    mSampler = std::shared_ptr<ImageSampler>(
        ImageSampler::Create(AddressMode::Repeat, FilterMode::Linear,
                             BorderColor::OpaqueBlack, CompareOp::Never,
                             16.0f));
}

Texture::Texture(const void *data, u32 width, u32 height, ImageFormat format,
                 u32 mipLevels, const std::string &debugName) {
    mImage = std::shared_ptr<Image>(Image::Create(width, height, format, data,
                                                  ImageLayout::ShaderReadOnly,
                                                  mipLevels, false, debugName));

    mSampler = std::shared_ptr<ImageSampler>(
        ImageSampler::Create(AddressMode::Repeat, FilterMode::Linear,
                             BorderColor::OpaqueBlack, CompareOp::Never,
                             mipLevels > 1 ? 16.0f : 1.0f));
}

Texture::Texture(const std::shared_ptr<Image> &image, ImageSampler *sampler)
    : mImage(image) {
    if (sampler) {
        mSampler = std::shared_ptr<ImageSampler>(sampler);
    } else {
        mSampler = std::shared_ptr<ImageSampler>(ImageSampler::Create());
    }
}

Texture::Texture(const std::shared_ptr<Image> &image,
                 std::shared_ptr<ImageSampler> sampler)
    : mImage(image), mSampler(std::move(sampler)) {
    if (!mSampler) {
        mSampler = std::shared_ptr<ImageSampler>(ImageSampler::Create());
    }
}
} // namespace SnowEngine
