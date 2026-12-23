#pragma once

#include <memory>
#include <string>
#include <vector>

#include <vk_mem_alloc.h>

#include "Core/Types.h"
#include "Graphics/Renderer/MemoryPool.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine::Vulkan {
class VkBuffer;
class VkCore;
class VkMemoryPool;

/**
 * Vulkan implementation of SnowEngine::ImageHeap: a raw VMA allocation that
 * images are bound into at overlapping offsets (placed-resource aliasing).
 * The allocation is optionally carved out of a memory pool so heaps freed
 * during a render graph rebuild are reused by the next compile.
 */
class VkImageHeap : public ImageHeap {
public:
    /**
     * @param memoryTypeBits Memory type requirements for dedicated heaps
     * (when @param pool is null); ignored for pooled heaps, which use the
     * memory type of their pool.
     */
    static std::shared_ptr<VkImageHeap>
    Create(std::shared_ptr<VkCore> core, VkDeviceSize size,
           std::shared_ptr<VkMemoryPool> pool = nullptr,
           uint32_t memoryTypeBits = 0);
    /** @brief Releases the Vulkan image heap. */
    ~VkImageHeap() override;

    /**
     * @brief Gets the heap size in bytes.
     *
     * @return u64 The heap size.
     */
    u64 GetSize() const override { return mSize; }
    /**
     * @brief Gets the VMA allocation backing the heap.
     *
     * @return VmaAllocation The allocation handle.
     */
    inline VmaAllocation GetAllocation() const { return mAllocation; }
    /**
     * Memory type index of the underlying allocation, for bind compat checks.
     */
    inline uint32_t GetMemoryType() const { return mMemoryType; }
    /**
     * @brief Gets the heap alignment in bytes.
     *
     * @return u64 The memory alignment.
     */
    inline u64 GetAlignment() const { return mAlignment; }

private:
    VkImageHeap(std::shared_ptr<VkCore> core, VkDeviceSize size,
                std::shared_ptr<VkMemoryPool> pool, uint32_t memoryTypeBits);

    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkMemoryPool> mPool;
    VmaAllocation mAllocation{VK_NULL_HANDLE};
    u64 mSize{0};
    u64 mAlignment{65536};
    uint32_t mMemoryType{0};
};

/**
 * @brief Vulkan implementation of ImageSampler.
 */
class VkImageSampler : public ImageSampler {
public:
    /**
     * @brief Creates the Vulkan sampler matching the requested parameters.
     *
     * @param vkCore The Vulkan core.
     * @param addressMode The addressing mode.
     * @param filterMode The filtering mode.
     * @param borderColor The border color for ClampToBorder.
     * @param compareOp The depth comparison operation.
     */
    VkImageSampler(std::shared_ptr<VkCore> vkCore, AddressMode addressMode,
                   FilterMode filterMode, BorderColor borderColor,
                   CompareOp compareOp, f32 maxAnisotropy = 1.0f);
    /** @brief Destroys the Vulkan image sampler. */
    ~VkImageSampler() override;

    /**
     * @brief Gets the underlying Vulkan sampler.
     *
     * @return VkSampler The sampler handle.
     */
    inline VkSampler GetSampler() const { return mSampler; }

private:
    void CreateSampler(VkSamplerAddressMode addressMode, VkFilter filterMode,
                       VkBorderColor borderColor, VkCompareOp compareOp,
                       f32 maxAnisotropy);

    std::shared_ptr<VkCore> mVkCore;
    VkSampler mSampler{VK_NULL_HANDLE};
};

/**
 * @brief Vulkan implementation of Image, either owning its allocation or bound
 * into an aliased VkImageHeap for render graph aliasing.
 */
class VkImage : public Image {
public:
    /**
     * @brief Creates an uninitialized Vulkan image.
     *
     * @param core The Vulkan core.
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The Vulkan image format.
     * @param usage The Vulkan image usage flags.
     * @param layout The initial image layout.
     * @param arrayLayers The number of array layers.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param sampleCount The number of samples per pixel.
     * @param memoryPool Optional static image pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, b8 separateViews,
            u32 sampleCount = 1,
            std::shared_ptr<VkMemoryPool> memoryPool = nullptr,
            const std::string &debugName = "");
    /**
     * @brief Creates an image without any memory bound to it yet.
     *
     * Used for render graph aliasing: create the image first, size a heap
     * from its real memory requirements (GetRequiredMemorySize), then bind
     * it into an ImageHeap with BindToHeap(). Views and the initial layout
     * transition are deferred until the image is bound; the image is not
     * usable until then.
     */
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, b8 separateViews, u32 sampleCount,
            const std::string &debugName);
    /**
     * @brief Creates a Vulkan image initialized from pixel data.
     *
     * @param core The Vulkan core.
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The Vulkan image format.
     * @param layout The initial image layout.
     * @param data Pointer to the initial pixel data.
     * @param arrayLayers The number of array layers.
     * @param mipLevels The number of mip levels.
     * @param separateViews Whether to create separate per-mip views.
     * @param memoryPool Optional static image pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageLayout layout, const void *data,
            u32 arrayLayers, u32 mipLevels, b8 separateViews,
            std::shared_ptr<VkMemoryPool> memoryPool = nullptr,
            const std::string &debugName = "");
    /**
     * @brief Wraps an externally created Vulkan image without owning it.
     *
     * @param core The Vulkan core.
     * @param image The external Vulkan image handle.
     * @param width The image width in pixels.
     * @param height The image height in pixels.
     * @param format The Vulkan image format.
     * @param debugName An optional debug name.
     */
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format, const std::string &debugName = "");
    /** @brief Releases the Vulkan image resources. */
    ~VkImage() override;

    /**
     * @brief Gets the image extent in pixels.
     *
     * @return uvec2 The width and height.
     */
    inline uvec2 GetExtent() const override {
        return {mExtent.width, mExtent.height};
    }

    /**
     * @brief Records an image layout transition through a command buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param newLayout The layout to transition to.
     * @param baseMipLevel The first mip level to transition.
     * @param mipLevels The number of mip levels; 0 means all remaining.
     */
    void ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      ImageLayout newLayout, u32 baseMipLevel = 0,
                      u32 mipLevels = 0) override;
    /**
     * @brief Transitions the image layout immediately.
     *
     * @param newLayout The layout to transition to.
     * @param baseMipLevel The first mip level to transition.
     * @param mipLevels The number of mip levels; 0 means all remaining.
     */
    void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel = 0,
                      u32 mipLevels = 0) override;
    /**
     * @brief Copies the image contents into another image.
     *
     * @param commandBuffer The command buffer to record into.
     * @param dstImage The destination image.
     */
    void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                Image *dstImage) override;
    /**
     * @brief Clears the image to a constant color.
     *
     * @param commandBuffer The command buffer to record into.
     * @param color The clear color.
     * @param layout The layout used during the clear.
     */
    void Clear(const std::shared_ptr<CommandBuffer> &commandBuffer,
               const ClearColorValue &color, ImageLayout layout) override;

    /**
     * @brief Copies the image contents into host memory synchronously.
     *
     * @param outData Receives the tightly packed pixel data.
     * @param mipLevel The mip level to read back.
     * @return b8 True on success.
     */
    b8 Readback(std::vector<u8> &outData, u32 mipLevel = 0) override;
    /**
     * @brief Records an asynchronous GPU copy into a persistent host-cached
     * readback buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param mipLevel The mip level to read back.
     * @return b8 True on success.
     */
    b8 RecordReadback(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      u32 mipLevel = 0) override;
    /**
     * @brief Copies the bytes written by a completed RecordReadback() into
     * host memory.
     *
     * @param outData Receives the tightly packed pixel data.
     * @param frameIndex The frame-in-flight index to fetch from.
     * @return b8 True on success.
     */
    b8 FetchReadback(std::vector<u8> &outData,
                     u32 frameIndex = 0) const override;

    /**
     * @brief Updates the tracked layout of a range of subresources.
     *
     * @param layout The new tracked layout.
     * @param baseMipLevel The first mip level affected.
     * @param mipLevelCount The number of mip levels; 0 means all remaining.
     * @param baseArrayLayer The first array layer affected.
     * @param arrayLayerCount The number of array layers; 0 means all
     * remaining.
     */
    void TrackLayout(VkImageLayout layout, u32 baseMipLevel = 0,
                     u32 mipLevelCount = 0, u32 baseArrayLayer = 0,
                     u32 arrayLayerCount = 0);

    /**
     * @brief Gets the underlying Vulkan image handle.
     *
     * @return ::VkImage The image handle.
     */
    inline ::VkImage GetImage() const { return mImage; }
    /**
     * @brief Gets the global image view spanning all mips and layers.
     *
     * @return VkImageView The global image view.
     */
    inline VkImageView GetImageView() const { return mGlobalImageView; }
    /**
     * @brief Gets the image view for a mip level.
     *
     * @param mipLevel The mip level.
     * @return VkImageView The mip view.
     */
    inline VkImageView GetMipImageView(u32 mipLevel) const {
        return mMipImageViews[mipLevel];
    }
    /**
     * @brief Gets the image view for an array layer.
     *
     * @param arrayLayer The array layer.
     * @return VkImageView The layer view.
     */
    inline VkImageView GetArrayImageView(u32 arrayLayer) const {
        return mLayerImageViews[arrayLayer];
    }
    /**
     * @brief Gets the tracked layout of a subresource.
     *
     * @param mipLevel The mip level.
     * @param arrayLayer The array layer.
     * @return VkImageLayout The tracked layout, or VK_IMAGE_LAYOUT_UNDEFINED
     * if out of range.
     */
    inline VkImageLayout GetLayout(u32 mipLevel = 0, u32 arrayLayer = 0) const {
        const u32 index = mipLevel * mArrayLayers + arrayLayer;
        return index < mImageLayouts.size() ? mImageLayouts[index]
                                            : VK_IMAGE_LAYOUT_UNDEFINED;
    }
    /**
     * @brief Gets the Vulkan image format.
     *
     * @return VkFormat The image format.
     */
    inline VkFormat GetFormat() const { return mFormat; }
    /**
     * @brief Gets the number of mip levels.
     *
     * @return u32 The mip level count.
     */
    inline u32 GetMipLevels() const { return mMipLevels; }
    /**
     * @brief Gets the number of array layers.
     *
     * @return u32 The array layer count.
     */
    inline u32 GetArrayLayers() const { return mArrayLayers; }

    /**
     * @brief Gets the driver-reported memory requirement in bytes.
     *
     * @return u64 The required memory size.
     */
    u64 GetRequiredMemorySize() const override { return mRequiredSize; }
    /**
     * @brief Gets the driver-reported memory alignment in bytes.
     *
     * @return u64 The required alignment.
     */
    u64 GetRequiredAlignment() const override { return mRequiredAlignment; }
    /**
     * @brief Gets the bitmask of memory types the image can be bound into.
     *
     * @return u32 The supported memory type bits.
     */
    u32 GetRequiredMemoryTypeBits() const override { return mRequiredTypeBits; }

    /**
     * @brief Binds the image into a heap at offset zero (placed resource).
     *
     * Also runs the initial layout transition (and mip generation) that the
     * image deferred until its memory exists. Returns false when the image
     * is already bound, the heap is null, does not hold an allocation, is
     * too small for the image, or its memory type is not supported; the
     * image then stays unbound.
     */
    b8 BindToHeap(const std::shared_ptr<ImageHeap> &heap) override;

private:
    void AllocateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageUsageFlags usage, b8 separateViews);

    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkMemoryPool> mMemoryPool;

    ::VkImage mImage{VK_NULL_HANDLE};
    VkExtent2D mExtent{0, 0};
    VkFormat mFormat{VK_FORMAT_UNDEFINED};
    // True when this object created the VkImage and must destroy it. Images
    // wrapping externally created handles (for example swapchain images) are
    // not destroyed here.
    b8 mOwnsImage{false};

    u32 mMipLevels{1};
    u32 mSampleCount{1};
    std::vector<VkImageLayout> mImageLayouts;

    u32 mArrayLayers{1};

    VkImageView mGlobalImageView{VK_NULL_HANDLE};
    std::vector<VkImageView> mLayerImageViews;
    std::vector<VkImageView> mMipImageViews;

    VmaAllocation mAllocation{VK_NULL_HANDLE};
    // The aliased heap this image is bound into, if any. Keeps the heap alive
    // until the last image bound to it is destroyed.
    std::shared_ptr<ImageHeap> mAliasedHeap;

    // Real memory requirements of the image, queried from the driver when
    // the VkImage is created. Only meaningful for unbound images.
    u64 mRequiredSize{0};
    u64 mRequiredAlignment{1};
    u32 mRequiredTypeBits{0};
    // Layout the image was created for; the initial transition into it is
    // deferred until the image is bound to memory.
    VkImageLayout mPendingLayout{VK_IMAGE_LAYOUT_UNDEFINED};
    // View configuration and debug name for unbound images; views can only
    // be created once memory is bound, so they are deferred to BindToHeap.
    VkImageUsageFlags mPendingUsage{0};
    b8 mPendingSeparateViews{false};
    std::string mPendingDebugName;

    // Per-frame-in-flight host-cached readback buffer ring so concurrent
    // frames never overwrite an in-flight readback transfer.
    struct ReadbackSlot {
        std::unique_ptr<VkBuffer> Buffer;
        u64 Capacity{0};
        u64 Size{0};
    };
    std::vector<ReadbackSlot> mReadbackSlots;
};
} // namespace SnowEngine::Vulkan
