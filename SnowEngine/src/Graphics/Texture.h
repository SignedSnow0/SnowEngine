#pragma once

#include <memory>
#include <string>

#include "Core/Types.h"
#include "Graphics/CommandBuffer.h"

typedef u64 ImTextureID;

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

enum class RenderStage {
    Graphics,
    Compute,
    Present,
};

enum class ImageLayout {
    Undefined,
    General,
    ShaderReadOnly,
    ColorAttachment,
    DepthStencilAttachment,
};

class Image {
public:
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data);
    static Image *Create(u32 width, u32 height, ImageFormat format);
    virtual ~Image() = default;

    virtual void
    ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 ImageLayout newLayout,
                 RenderStage sourceStage = RenderStage::Graphics,
                 RenderStage destinationStage = RenderStage::Graphics) = 0;
    virtual void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        Image *dstImage) = 0;

protected:
    Image() = default;
};

class Texture {
public:
    Texture(const std::string &filePath);
    Texture(const std::shared_ptr<Image> &image);

    ImTextureID GetImGuiTexture();

    const Image *GetImage() const { return mImage.get(); }
    const ImageSampler *GetSampler() const { return mSampler.get(); }

private:
    std::shared_ptr<Image> mImage;
    std::unique_ptr<ImageSampler> mSampler;

    ImTextureID mImGuiTextureId{0};
};
} // namespace SnowEngine