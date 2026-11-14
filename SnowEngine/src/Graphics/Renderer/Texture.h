#pragma once

#include <memory>
#include <string>

#include "Core/Types.h"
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

class Image {
public:
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 layerCount = 1, u32 mipLevels = 1,
                         bool separateViews = false, u32 sampleCount = 1,
                         ImageUsage usage = ImageUsage::None,
                         const std::string &debugName = "");
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 mipLevels = 1, bool separateViews = false,
                         const std::string &debugName = "");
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

    virtual void Clear(const std::shared_ptr<CommandBuffer> &commandBuffer,
                       const ClearColorValue &color, ImageLayout layout) = 0;

protected:
    Image() = default;
};

class Texture {
public:
    Texture(const std::string &filePath, const std::string &debugName = "");
    Texture(const void *data, u32 width, u32 height, ImageFormat format,
            u32 mipLevels = 1, const std::string &debugName = "");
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