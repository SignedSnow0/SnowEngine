#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "Core/Types.h"

typedef uint64_t ImTextureID;

namespace SnowEngine {
enum class ImageFormat {
    Undefined,
    R8G8B8A8_UNORM,
    B8G8R8A8_UNORM,
    R8G8B8A8_SRGB,
    B8G8R8A8_SRGB,
    D32_SFLOAT,
    D24_UNORM_S8_UINT
};

class ImageSampler {
public:
    static ImageSampler *Create();
    virtual ~ImageSampler() = default;

protected:
    ImageSampler() = default;
};

class Image {
public:
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data);
    static Image *Create(u32 width, u32 height, ImageFormat format);
    virtual ~Image() = default;

protected:
    Image() = default;
};

class Texture {
public:
    Texture(const std::string &filePath);

    ImTextureID GetImGuiTexture();

    const Image *GetImage() const { return mImage.get(); }
    const ImageSampler *GetSampler() const { return mSampler.get(); }

private:
    std::unique_ptr<Image> mImage;
    std::unique_ptr<ImageSampler> mSampler;

    ImTextureID mImGuiTextureId{0};
};
} // namespace SnowEngine