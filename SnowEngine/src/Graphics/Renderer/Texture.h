#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class ImageHeap;
class MemoryPool;

/**
 * @brief Backend-agnostic GPU image sampler.
 */
class ImageSampler {
public:
    /**
     * @brief Creates a sampler for the active backend.
     *
     * @param addressMode The addressing mode.
     * @param filterMode The filtering mode.
     * @param borderColor The border color for ClampToBorder.
     * @param compareOp The depth comparison operation.
     * @return ImageSampler* The created sampler.
     */
    static ImageSampler *
    Create(AddressMode addressMode = AddressMode::Repeat,
           FilterMode filterMode = FilterMode::Linear,
           BorderColor borderColor = BorderColor::OpaqueBlack,
           CompareOp compareOp = CompareOp::Never, f32 maxAnisotropy = 1.0f);
    /** @brief Releases the sampler. */
    virtual ~ImageSampler() = default;

protected:
    /** @brief Constructor for derived sampler implementations. */
    ImageSampler() = default;
};

/**
 * @brief Backend-agnostic GPU image, possibly bound into an ImageHeap for
 * aliased transient allocations.
 */
class Image {
public:
    /**
     * @brief Creates an uninitialized image.
     *
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The pixel format.
     * @param layout The initial image layout.
     * @param layerCount The number of array layers.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param sampleCount The number of samples per pixel.
     * @param usage The image usage flags.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 layerCount = 1, u32 mipLevels = 1,
                         bool separateViews = false, u32 sampleCount = 1,
                         ImageUsage usage = ImageUsage::None,
                         const std::string &debugName = "");
    /**
     * @brief Creates an image initialized from pixel data.
     *
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The pixel format.
     * @param data Pointer to the initial pixel data.
     * @param layout The initial image layout.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         const void *data,
                         ImageLayout layout = ImageLayout::ShaderReadOnly,
                         u32 mipLevels = 1, bool separateViews = false,
                         const std::string &debugName = "");

    /**
     * @brief Creates an uninitialized image whose memory is carved out of a
     * memory pool.
     *
     * The pool must be a static image pool (MemoryPool::CreateStaticImage) so
     * that all pooled textures share a few large device-local blocks.
     *
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The pixel format.
     * @param layout The initial image layout.
     * @param layerCount The number of array layers.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param sampleCount The number of samples per pixel.
     * @param usage The image usage flags.
     * @param memoryPool The static image pool to allocate from.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
    static Image *Create(u32 width, u32 height, ImageFormat format,
                         ImageLayout layout, u32 layerCount, u32 mipLevels,
                         bool separateViews, u32 sampleCount, ImageUsage usage,
                         const std::shared_ptr<MemoryPool> &memoryPool,
                         const std::string &debugName = "");
    /**
     * @brief Creates an image initialized from pixel data whose memory is
     * carved out of a memory pool.
     *
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The pixel format.
     * @param data Pointer to the initial pixel data.
     * @param layout The initial image layout.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param memoryPool The static image pool to allocate from.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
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

    /** @brief Releases the image resources. */
    virtual ~Image() = default;

    /**
     * @brief Gets the image extent in pixels.
     *
     * @return uvec2 The width and height.
     */
    virtual uvec2 GetExtent() const = 0;

    /**
     * @brief Transitions the image layout through a command buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param newLayout The layout to transition to.
     * @param baseMipLevel The first mip level to transition.
     * @param mipLevels The number of mip levels; 0 means all remaining.
     */
    virtual void
    ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 ImageLayout newLayout, u32 baseMipLevel = 0,
                 u32 mipLevels = 0) = 0;
    /**
     * @brief Transitions the image layout immediately.
     *
     * @param newLayout The layout to transition to.
     * @param baseMipLevel The first mip level to transition.
     * @param mipLevels The number of mip levels; 0 means all remaining.
     */
    virtual void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel = 0,
                              u32 mipLevels = 0) = 0;
    /**
     * @brief Copies the image contents into another image.
     *
     * @param commandBuffer The command buffer to record into.
     * @param dstImage The destination image.
     */
    virtual void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        Image *dstImage) = 0;

    /**
     * @brief Clears the image to a constant color.
     *
     * @param commandBuffer The command buffer to record into.
     * @param color The clear color.
     * @param layout The layout used during the clear.
     */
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
    virtual b8
    RecordReadback(const std::shared_ptr<CommandBuffer> &commandBuffer,
                   u32 mipLevel = 0) {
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
    /** @brief Constructor for derived image implementations. */
    Image() = default;
};

/**
 * @brief An image together with its sampler, used for material textures.
 */
class Texture {
public:
    /**
     * @brief Loads a texture from a file using the default sampler.
     *
     * @param filePath The texture file path.
     * @param debugName An optional debug name.
     */
    Texture(const std::string &filePath, const std::string &debugName = "");
    /**
     * @brief Loads a texture from a file with an explicit image format.
     *
     * @param filePath The texture file path.
     * @param format The image format to decode into.
     * @param debugName An optional debug name.
     */
    Texture(const std::string &filePath, ImageFormat format,
            const std::string &debugName = "");
    /**
     * @brief Creates a texture from raw pixel data.
     *
     * @param data Pointer to the pixel data.
     * @param width The texture width in pixels.
     * @param height The texture height in pixels.
     * @param format The pixel format.
     * @param mipLevels The number of mip levels.
     * @param debugName An optional debug name.
     */
    Texture(const void *data, u32 width, u32 height, ImageFormat format,
            u32 mipLevels = 1, const std::string &debugName = "");
    /**
     * @brief Wraps an existing image with an optional sampler.
     *
     * @param image The image to wrap.
     * @param sampler The sampler to use, or nullptr for none.
     */
    Texture(const std::shared_ptr<Image> &image,
            ImageSampler *sampler = nullptr);
    /**
     * @brief Wraps an existing image with a shared sampler.
     *
     * @param image The image to wrap.
     * @param sampler The shared sampler to use.
     */
    Texture(const std::shared_ptr<Image> &image,
            std::shared_ptr<ImageSampler> sampler);

    /**
     * @brief Gets the underlying image (mutable).
     *
     * @return Image* The image.
     */
    Image *GetImage() { return mImage.get(); }
    /**
     * @brief Gets the underlying image.
     *
     * @return const Image* The image.
     */
    const Image *GetImage() const { return mImage.get(); }
    /**
     * @brief Gets the sampler associated with the texture.
     *
     * @return const ImageSampler* The sampler, or nullptr if none.
     */
    const ImageSampler *GetSampler() const { return mSampler.get(); }

private:
    std::shared_ptr<Image> mImage;
    std::shared_ptr<ImageSampler> mSampler;
};
} // namespace SnowEngine