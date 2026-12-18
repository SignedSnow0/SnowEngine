#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class ImageHeap;
class MemoryPool;

class ImageSampler {
public:
    static ImageSampler *
    Create(AddressMode addressMode = AddressMode::Repeat,
           FilterMode filterMode = FilterMode::Linear,
           BorderColor borderColor = BorderColor::OpaqueBlack,
           CompareOp compareOp = CompareOp::Never);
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
     * @brief Creates an image whose memory is carved out of a memory pool.
     *
     * The pool must be a static image pool (MemoryPool::CreateStaticImage) so
     * that all pooled textures share a few large device-local blocks.
     */
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         ImageLayout layout, u32 layerCount, u32 mipLevels,
                         bool separateViews, u32 sampleCount, ImageUsage usage,
                         const std::shared_ptr<MemoryPool> &memoryPool,
                         const std::string &debugName = "");
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data, ImageLayout layout, u32 mipLevels,
                         bool separateViews,
                         const std::shared_ptr<MemoryPool> &memoryPool,
                         const std::string &debugName = "");

    /**
     * @brief Creates an image without any memory bound to it yet.
     *
     * Used for render graph aliasing: create the image first, size a heap
     * from its real memory requirements (GetRequiredMemorySize), then bind
     * it into an ImageHeap with BindToHeap(). The image is not usable until
     * it is bound.
     */
    static Image *CreateUnbound(u32 width, u32 height, ImageFormat format,
                                ImageLayout layout, u32 layerCount = 1,
                                u32 mipLevels = 1, bool separateViews = false,
                                u32 sampleCount = 1,
                                ImageUsage usage = ImageUsage::None,
                                const std::string &debugName = "");

    /** Real memory requirement in bytes, as reported by the driver. */
    virtual u64 GetRequiredMemorySize() const = 0;
    /** Real memory alignment in bytes, as reported by the driver. */
    virtual u64 GetRequiredAlignment() const = 0;
    /** Bitmask of the memory types the image can be bound into. */
    virtual u32 GetRequiredMemoryTypeBits() const = 0;

    /**
     * @brief Binds the image into a heap at offset zero (placed resource).
     *
     * Also runs the initial layout transition (and mip generation) deferred
     * from creation. Returns false when the image is already bound, the heap
     * is null, too small for the image, or of an unsupported memory type;
     * the image then stays unbound.
     */
    virtual b8 BindToHeap(const std::shared_ptr<ImageHeap> &heap) = 0;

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

    /**
     * @brief Copies the image contents into host memory.
     *
     * The image is transitioned to a transfer source layout, copied through a
     * staging buffer and restored to its previous layout. Intended for the
     * editor frame readback path; returns false when unsupported. The output
     * is tightly packed, top-left origin, in the image's native format.
     */
    virtual b8 Readback(std::vector<u8> &outData, u32 mipLevel = 0) {
        (void)outData;
        (void)mipLevel;
        return false;
    }

    /**
     * @brief Records an asynchronous GPU copy into a persistent host-cached
     * readback buffer inside @p commandBuffer.
     */
    virtual b8 RecordReadback(
        const std::shared_ptr<CommandBuffer> &commandBuffer, u32 mipLevel = 0) {
        (void)commandBuffer;
        (void)mipLevel;
        return false;
    }

    /**
     * @brief Copies the bytes written by the last completed RecordReadback()
     * for @p frameIndex into @p outData. Caller must ensure that frame's GPU
     * fence has completed first.
     */
    virtual b8 FetchReadback(std::vector<u8> &outData,
                             u32 frameIndex = 0) const {
        (void)outData;
        (void)frameIndex;
        return false;
    }

protected:
    Image() = default;
};

class Texture {
public:
    Texture(const std::string &filePath, const std::string &debugName = "");
    Texture(const std::string &filePath, ImageFormat format,
            const std::string &debugName = "");
    Texture(const void *data, u32 width, u32 height, ImageFormat format,
            u32 mipLevels = 1, const std::string &debugName = "");
    Texture(const std::shared_ptr<Image> &image,
            ImageSampler *sampler = nullptr);
    Texture(const std::shared_ptr<Image> &image,
            std::shared_ptr<ImageSampler> sampler);

    Image *GetImage() { return mImage.get(); }
    const Image *GetImage() const { return mImage.get(); }
    const ImageSampler *GetSampler() const { return mSampler.get(); }

private:
    std::shared_ptr<Image> mImage;
    std::shared_ptr<ImageSampler> mSampler;
};
} // namespace SnowEngine