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

    /**
     * @brief Creates an image that shares its memory with other images of a
     * render graph physical block (VRAM aliasing, similar to a placed
     * resource).
     *
     * @param aliasedHeap In/out opaque handle of the backend memory heap the
     * image is bound into. Pass an empty shared_ptr to let the backend
     * allocate a fresh heap sized to this image's real memory requirements
     * (it is returned through this parameter); pass an existing heap to bind
     * the image into it. If the image does not fit the heap, it falls back to
     * a dedicated allocation of its own. The heap is freed when the last
     * image bound to it is destroyed.
     */
    static Image *CreateAliased(u32 width, u32 height, ImageFormat format,
                                ImageLayout layout, u32 layerCount,
                                u32 mipLevels, bool separateViews,
                                u32 sampleCount, std::shared_ptr<void> &aliasedHeap,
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