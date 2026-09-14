#pragma once

#include <memory>
#include <string>

#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Types.h"

typedef u64 ImTextureID;

namespace SnowEngine {
class ImageSampler {
public:
    static ImageSampler *
    Create(AddressMode addressMode = AddressMode::Repeat,
           FilterMode filterMode = FilterMode::Linear,
           BorderColor borderColor = BorderColor::OpaqueBlack,
           CompareOp compareOp = CompareOp::Always);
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
    Present,
};

class Image {
public:
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 layerCount = 1, u32 mipLevels = 1,
                         bool separateViews = false);
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 mipLevels = 1, bool separateViews = false);
    virtual ~Image() = default;

    virtual uvec2 GetExtent() const = 0;

    virtual void
    ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 ImageLayout newLayout, u32 baseMipLevel = 0,
                 u32 mipLevels = 0) = 0;
    virtual void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel = 0,
                              u32 mipLevels = 0) = 0;
    virtual void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        Image *dstImage) = 0;

    virtual void ResetLayouts() = 0;

protected:
    Image() = default;
};

class Texture {
public:
    Texture(const std::string &filePath);
    Texture(const void *data, u32 width, u32 height, ImageFormat format,
            u32 mipLevels = 1);
    Texture(const std::shared_ptr<Image> &image,
            ImageSampler *sampler = nullptr);

    ImTextureID GetImGuiTexture();

    Image *GetImage() { return mImage.get(); }
    const Image *GetImage() const { return mImage.get(); }
    const ImageSampler *GetSampler() const { return mSampler.get(); }

private:
    std::shared_ptr<Image> mImage;
    std::unique_ptr<ImageSampler> mSampler;

    ImTextureID mImGuiTextureId{0};
};
} // namespace SnowEngine