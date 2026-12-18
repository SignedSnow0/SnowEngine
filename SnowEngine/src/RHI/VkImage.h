#pragma once

#include <memory>
#include <string>
#include <vector>

#include <vk_mem_alloc.h>
#include <volk.h>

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
    ~VkImageHeap() override;

    u64 GetSize() const override { return mSize; }
    inline VmaAllocation GetAllocation() const { return mAllocation; }
    /** Memory type index of the underlying allocation, for bind compat checks. */
    inline uint32_t GetMemoryType() const { return mMemoryType; }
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

class VkImageSampler : public ImageSampler {
public:
    VkImageSampler(std::shared_ptr<VkCore> vkCore, AddressMode addressMode,
                   FilterMode filterMode, BorderColor borderColor,
                   CompareOp compareOp);
    ~VkImageSampler() override;

    inline VkSampler GetSampler() const { return mSampler; }

private:
    void CreateSampler(VkSamplerAddressMode addressMode, VkFilter filterMode,
                       VkBorderColor borderColor, VkCompareOp compareOp);

    std::shared_ptr<VkCore> mVkCore;
    VkSampler mSampler{VK_NULL_HANDLE};
};

class VkImage : public Image {
public:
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
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageLayout layout, const void *data,
            u32 arrayLayers, u32 mipLevels, b8 separateViews,
            std::shared_ptr<VkMemoryPool> memoryPool = nullptr,
            const std::string &debugName = "");
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format, const std::string &debugName = "");
    ~VkImage() override;

    inline uvec2 GetExtent() const override {
        return {mExtent.width, mExtent.height};
    }

    void ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      ImageLayout newLayout, u32 baseMipLevel = 0,
                      u32 mipLevels = 0) override;
    void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel = 0,
                      u32 mipLevels = 0) override;
    void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                Image *dstImage) override;
    void Clear(const std::shared_ptr<CommandBuffer> &commandBuffer,
               const ClearColorValue &color, ImageLayout layout) override;

    b8 Readback(std::vector<u8> &outData, u32 mipLevel = 0) override;
    b8 RecordReadback(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      u32 mipLevel = 0) override;
    b8 FetchReadback(std::vector<u8> &outData,
                     u32 frameIndex = 0) const override;

    void TrackLayout(VkImageLayout layout, u32 baseMipLevel = 0,
                     u32 mipLevelCount = 0, u32 baseArrayLayer = 0,
                     u32 arrayLayerCount = 0);

    inline ::VkImage GetImage() const { return mImage; }
    inline VkImageView GetImageView() const { return mGlobalImageView; }
    inline VkImageView GetMipImageView(u32 mipLevel) const {
        return mMipImageViews[mipLevel];
    }
    inline VkImageView GetArrayImageView(u32 arrayLayer) const {
        return mLayerImageViews[arrayLayer];
    }
    inline VkImageLayout GetLayout(u32 mipLevel = 0, u32 arrayLayer = 0) const {
        const u32 index = mipLevel * mArrayLayers + arrayLayer;
        return index < mImageLayouts.size() ? mImageLayouts[index]
                                            : VK_IMAGE_LAYOUT_UNDEFINED;
    }
    inline VkFormat GetFormat() const { return mFormat; }
    inline u32 GetMipLevels() const { return mMipLevels; }
    inline u32 GetArrayLayers() const { return mArrayLayers; }

    u64 GetRequiredMemorySize() const override { return mRequiredSize; }
    u64 GetRequiredAlignment() const override { return mRequiredAlignment; }
    u32 GetRequiredMemoryTypeBits() const override {
        return mRequiredTypeBits;
    }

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