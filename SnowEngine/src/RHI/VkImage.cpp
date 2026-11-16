#include "VkImage.h"

#include <algorithm>

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkSamplerAddressMode ConvertAddressMode(AddressMode addressMode) {
    switch (addressMode) {
    case AddressMode::Repeat:
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case AddressMode::MirroredRepeat:
        return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case AddressMode::ClampToEdge:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case AddressMode::ClampToBorder:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    default:
        LOG_ERROR("Unsupported address mode!");
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

VkFilter ConvertFilterMode(FilterMode filterMode) {
    switch (filterMode) {
    case FilterMode::Nearest:
        return VK_FILTER_NEAREST;
    case FilterMode::Linear:
        return VK_FILTER_LINEAR;
    default:
        LOG_ERROR("Unsupported filter mode!");
        return VK_FILTER_LINEAR;
    }
}

VkBorderColor ConvertBorderColor(BorderColor borderColor) {
    switch (borderColor) {
    case BorderColor::TransparentBlack:
        return VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    case BorderColor::OpaqueBlack:
        return VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    case BorderColor::OpaqueWhite:
        return VK_BORDER_COLOR_INT_OPAQUE_WHITE;
    default:
        LOG_ERROR("Unsupported border color!");
        return VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    }
}

VkCompareOp ConvertCompareOp(CompareOp compareOp) {
    switch (compareOp) {
    case CompareOp::Never:
        return VK_COMPARE_OP_NEVER;
    case CompareOp::Less:
        return VK_COMPARE_OP_LESS;
    case CompareOp::Equal:
        return VK_COMPARE_OP_EQUAL;
    case CompareOp::LessOrEqual:
        return VK_COMPARE_OP_LESS_OR_EQUAL;
    case CompareOp::Greater:
        return VK_COMPARE_OP_GREATER;
    case CompareOp::NotEqual:
        return VK_COMPARE_OP_NOT_EQUAL;
    case CompareOp::GreaterOrEqual:
        return VK_COMPARE_OP_GREATER_OR_EQUAL;
    case CompareOp::Always:
        return VK_COMPARE_OP_ALWAYS;
    default:
        LOG_ERROR("Unsupported compare operation!");
        return VK_COMPARE_OP_ALWAYS;
    }
}

VkImageSampler::VkImageSampler(std::shared_ptr<VkCore> vkCore,
                               AddressMode addressMode, FilterMode filterMode,
                               BorderColor borderColor, CompareOp compareOp)
    : mVkCore(vkCore) {
    CreateSampler(ConvertAddressMode(addressMode),
                  ConvertFilterMode(filterMode),
                  ConvertBorderColor(borderColor), ConvertCompareOp(compareOp));
}

VkImageSampler::~VkImageSampler() {
    vkDestroySampler(mVkCore->GetDevice(), mSampler, nullptr);
}

void VkImageSampler::CreateSampler(VkSamplerAddressMode addressMode,
                                   VkFilter filterMode,
                                   VkBorderColor borderColor,
                                   VkCompareOp compareOp) {
    VkSamplerCreateInfo samplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = filterMode,
        .minFilter = filterMode,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = addressMode,
        .addressModeV = addressMode,
        .addressModeW = addressMode,
        .anisotropyEnable = VK_FALSE,
        .compareEnable = compareOp == VK_COMPARE_OP_NEVER ? VK_FALSE : VK_TRUE,
        .compareOp = compareOp,
        .borderColor = borderColor,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VK_CHECK(vkCreateSampler(mVkCore->GetDevice(), &samplerInfo, nullptr,
                             &mSampler));
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
                 u32 arrayLayers, u32 mipLevels, b8 separateViews,
                 u32 sampleCount, const std::string &debugName)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mArrayLayers(arrayLayers == 0 ? 1 : arrayLayers),
      mMipLevels(mipLevels == 0 ? 1 : mipLevels),
      mSampleCount(sampleCount == 0 ? 1 : sampleCount) {
    // Used in copy operations
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (mMipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    mImageLayouts =
        std::vector<VkImageLayout>(mMipLevels * mArrayLayers, layout);

    AllocateImage(usage);
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);

    if (mMipLevels > 1) {
        TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                              mMipLevels, mArrayLayers);
        mImageLayouts.assign(mMipLevels * mArrayLayers,
                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        GenerateMipmaps(mCore, mImage, mFormat, width, height, mMipLevels,
                        mArrayLayers, mImageLayouts[0], layout);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                              mImageLayouts[0], 0, mMipLevels, mArrayLayers);
    }
    mImageLayouts.assign(mMipLevels * mArrayLayers, layout);

    CreateImageView(usage, separateViews);

    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mGlobalImageView,
                 debugName);
    if (separateViews) {
        for (u32 i = 0; i < mMipImageViews.size(); i++) {
            SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW,
                         (u64)mMipImageViews[i],
                         debugName + "_mip_" + std::to_string(i));
        }
    }
    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mLayerImageViews[i],
                     debugName + "_layer_" + std::to_string(i));
    }
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
                 u32 arrayLayers, u32 mipLevels, b8 separateViews,
                 u32 sampleCount, const std::string &debugName,
                 std::shared_ptr<void> &aliasedHeap)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mArrayLayers(arrayLayers == 0 ? 1 : arrayLayers),
      mMipLevels(mipLevels == 0 ? 1 : mipLevels),
      mSampleCount(sampleCount == 0 ? 1 : sampleCount) {
    // Used in copy operations
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (mMipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    mImageLayouts =
        std::vector<VkImageLayout>(mMipLevels * mArrayLayers, layout);

    AllocateImage(usage, aliasedHeap);
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);

    if (mMipLevels > 1) {
        TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                              mMipLevels, mArrayLayers);
        mImageLayouts.assign(mMipLevels * mArrayLayers,
                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        GenerateMipmaps(mCore, mImage, mFormat, width, height, mMipLevels,
                        mArrayLayers, mImageLayouts[0], layout);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                              mImageLayouts[0], 0, mMipLevels, mArrayLayers);
    }
    mImageLayouts.assign(mMipLevels * mArrayLayers, layout);

    CreateImageView(usage, separateViews);

    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mGlobalImageView,
                 debugName);
    if (separateViews) {
        for (u32 i = 0; i < mMipImageViews.size(); i++) {
            SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW,
                         (u64)mMipImageViews[i],
                         debugName + "_mip_" + std::to_string(i));
        }
    }
    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mLayerImageViews[i],
                     debugName + "_layer_" + std::to_string(i));
    }
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageLayout layout, const void *data,
                 u32 arrayLayers, u32 mipLevels, b8 separateViews,
                 const std::string &debugName)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mArrayLayers(arrayLayers), mMipLevels(mipLevels) {
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    AllocateImage(usage);
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);

    TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, mMipLevels,
                          mArrayLayers);
    mImageLayouts = std::vector<VkImageLayout>(
        mMipLevels, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkDeviceSize imageSize = width * height * 4 * mArrayLayers;

    VkBuffer stagingBuffer(
        mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData = stagingBuffer.GetMappedData();
    if (mappedData) {
        memcpy(mappedData, data, static_cast<size_t>(imageSize));
    }

    CopyBufferToImage(mCore, stagingBuffer.GetBuffer(), mImage, width, height);

    if (mMipLevels > 1) {
        GenerateMipmaps(mCore, mImage, mFormat, width, height, mMipLevels,
                        mArrayLayers, mImageLayouts[0], layout);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat, mImageLayouts[0], layout,
                              0, 1, mArrayLayers);
    }
    mImageLayouts.assign(mMipLevels * mArrayLayers, layout);

    CreateImageView(usage, separateViews);

    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mGlobalImageView,
                 debugName);
    if (separateViews) {
        for (u32 i = 0; i < mMipImageViews.size(); i++) {
            SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW,
                         (u64)mMipImageViews[i],
                         debugName + "_mip_" + std::to_string(i));
        }
    }
    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mLayerImageViews[i],
                     debugName + "_layer_" + std::to_string(i));
    }
}

VkImage::VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
                 u32 height, VkFormat format, const std::string &debugName)
    : mCore(core), mImage(image), mExtent({width, height}), mFormat(format),
      mArrayLayers(1), mMipLevels(1),
      mImageLayouts(1, VK_IMAGE_LAYOUT_UNDEFINED) {
    CreateImageView(VK_IMAGE_ASPECT_COLOR_BIT, false);

    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mGlobalImageView,
                 debugName);
    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mLayerImageViews[i],
                     debugName + "_layer_" + std::to_string(i));
    }
}

VkImage::~VkImage() {
    VkDevice device = mCore->GetDevice();

    if (mGlobalImageView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, mGlobalImageView, nullptr);
    }

    for (u32 i = 0; i < mMipImageViews.size(); i++) {
        if (mMipImageViews[i] != VK_NULL_HANDLE) {
            vkDestroyImageView(device, mMipImageViews[i], nullptr);
        }
    }

    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        if (mLayerImageViews[i] != VK_NULL_HANDLE) {
            vkDestroyImageView(device, mLayerImageViews[i], nullptr);
        }
    }

    if (mOwnsImage) {
        if (mAllocation != VK_NULL_HANDLE) {
            vmaDestroyImage(mCore->GetAllocator(), mImage, mAllocation);
        } else if (mImage != VK_NULL_HANDLE) {
            vkDestroyImage(device, mImage, nullptr);
        }
    }
    // mAliasedHeap (if set) is released after the image has been destroyed,
    // so the shared heap outlives every image bound into it and is freed
    // exactly when the last one goes away.
}

void VkImage::ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           ImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels) {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    VkImageLayout newVkLayout = ConvertImageLayout(newLayout);
    const u32 targetMipLevels =
        mipLevels == 0 ? mMipLevels - baseMipLevel : mipLevels;

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                          mImageLayouts, mArrayLayers, newVkLayout,
                          baseMipLevel, targetMipLevels, mArrayLayers);

    TrackLayout(newVkLayout, baseMipLevel, targetMipLevels, 0, mArrayLayers);
}

void VkImage::ChangeLayout(ImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels) {
    VkImageLayout newVkLayout = ConvertImageLayout(newLayout);
    const u32 targetMipLevels =
        mipLevels == 0 ? mMipLevels - baseMipLevel : mipLevels;

    mCore->SubmitInstantCommand([&](::VkCommandBuffer cmdBuffer) {
        TransitionImageLayout(cmdBuffer, mImage, mFormat, mImageLayouts,
                              mArrayLayers, newVkLayout, baseMipLevel,
                              targetMipLevels, mArrayLayers);
    });

    TrackLayout(newVkLayout, baseMipLevel, targetMipLevels, 0, mArrayLayers);
}

void VkImage::TrackLayout(VkImageLayout layout, u32 baseMipLevel,
                          u32 mipLevelCount, u32 baseArrayLayer,
                          u32 arrayLayerCount) {
    if (baseMipLevel >= mMipLevels || baseArrayLayer >= mArrayLayers) {
        return;
    }

    const u32 endMipLevel =
        mipLevelCount == 0 ? mMipLevels
                           : std::min(mMipLevels, baseMipLevel + mipLevelCount);
    const u32 endArrayLayer =
        arrayLayerCount == 0
            ? mArrayLayers
            : std::min(mArrayLayers, baseArrayLayer + arrayLayerCount);

    for (u32 mip = baseMipLevel; mip < endMipLevel; ++mip) {
        for (u32 layer = baseArrayLayer; layer < endArrayLayer; ++layer) {
            mImageLayouts[mip * mArrayLayers + layer] = layout;
        }
    }
}

void VkImage::CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                     Image *dstImage) {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    VkImage *vkDstImage = reinterpret_cast<VkImage *>(dstImage);

    TransitionImageLayout(
        vkCommandBuffer->GetCommandBuffer(), mImage, mFormat, mImageLayouts[0],
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0, mMipLevels, mArrayLayers);

    VkImageLayout dstLayout = vkDstImage->mImageLayouts[0];
    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(),
                          vkDstImage->mImage, vkDstImage->mFormat, dstLayout,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                          vkDstImage->mMipLevels, vkDstImage->mArrayLayers);

    VkImageCopy copyRegion{
        .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, mArrayLayers},
        .srcOffset = {0, 0, 0},
        .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0,
                           vkDstImage->mArrayLayers},
        .dstOffset = {0, 0, 0},
        .extent = {mExtent.width, mExtent.height, 1},
    };

    vkCmdCopyImage(vkCommandBuffer->GetCommandBuffer(), mImage,
                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vkDstImage->mImage,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(),
                          vkDstImage->mImage, vkDstImage->mFormat,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, dstLayout, 0,
                          vkDstImage->mMipLevels, vkDstImage->mArrayLayers);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                          VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          mImageLayouts[0], 0, mMipLevels, mArrayLayers);
}

void VkImage::Clear(const std::shared_ptr<CommandBuffer> &commandBuffer,
                    const ClearColorValue &color, ImageLayout layout) {
    VkImageLayout vkLayout = ConvertImageLayout(layout);
    if (vkLayout != VK_IMAGE_LAYOUT_GENERAL &&
        vkLayout != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        LOG_ERROR("Image clear requires GENERAL or TRANSFER_DST_OPTIMAL, got "
                  "layout {}",
                  static_cast<int>(layout));
        return;
    }

    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    VkClearColorValue clearColor{};
    for (u32 i = 0; i < 4; ++i) {
        clearColor.uint32[i] = color.uint32[i];
    }

    VkImageSubresourceRange subresourceRange{
        .aspectMask = GetImageAspectFlags(mFormat),
        .baseMipLevel = 0,
        .levelCount = mMipLevels,
        .baseArrayLayer = 0,
        .layerCount = mArrayLayers,
    };

    vkCmdClearColorImage(vkCommandBuffer->GetCommandBuffer(), mImage, vkLayout,
                         &clearColor, 1, &subresourceRange);
}

void VkImage::AllocateImage(VkImageUsageFlags usage) {
    VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = mFormat,
        .extent = {mExtent.width, mExtent.height, 1},
        .mipLevels = mMipLevels,
        .arrayLayers = mArrayLayers,
        .samples = static_cast<VkSampleCountFlagBits>(mSampleCount),
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    VmaAllocationCreateInfo allocInfo{
        .usage = VMA_MEMORY_USAGE_AUTO,
    };

    VK_CHECK(vmaCreateImage(mCore->GetAllocator(), &imageInfo, &allocInfo,
                            &mImage, &mAllocation, nullptr));
}

void VkImage::AllocateImage(VkImageUsageFlags usage,
                            std::shared_ptr<void> &aliasedHeap) {
    static constexpr VkDeviceSize kPlacementAlignment = 65536; // 64 KB
    auto alignUp = [](VkDeviceSize value, VkDeviceSize alignment) {
        return (value + alignment - 1) & ~(alignment - 1);
    };

    VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = mFormat,
        .extent = {mExtent.width, mExtent.height, 1},
        .mipLevels = mMipLevels,
        .arrayLayers = mArrayLayers,
        .samples = static_cast<VkSampleCountFlagBits>(mSampleCount),
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    // Create the image unbound first so its real memory requirements are
    // known, then bind it into the (new or shared) heap at offset zero.
    VK_CHECK(vkCreateImage(mCore->GetDevice(), &imageInfo, nullptr, &mImage));

    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(mCore->GetDevice(), mImage, &req);

    VmaAllocator allocator = mCore->GetAllocator();

    if (!aliasedHeap) {
        // First occupant of a block: allocate a fresh heap sized to this
        // image's real requirements, 64 KB placement aligned so any image can
        // be bound at offset zero later on. A little headroom (12.5%) is kept
        // so that later occupants whose real requirements are slightly larger
        // than this image's (driver padding varies between formats and
        // usages) still fit into the same heap.
        VkDeviceSize heapSize =
            alignUp(req.size + req.size / 8, kPlacementAlignment);
        VkMemoryRequirements heapReq{
            .size = heapSize,
            .alignment = kPlacementAlignment,
            .memoryTypeBits = req.memoryTypeBits,
        };
        // Raw allocations cannot use VMA_MEMORY_USAGE_AUTO (it needs the
        // resource details known by vmaCreateImage), so spell out the flags
        // it implies: prefer device-local memory.
        VmaAllocationCreateInfo heapInfo{
            .preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        };

        VmaAllocation heap{VK_NULL_HANDLE};
        VkResult allocResult =
            vmaAllocateMemory(allocator, &heapReq, &heapInfo, &heap, nullptr);
        VkResult bindResult =
            allocResult == VK_SUCCESS
                ? vmaBindImageMemory2(allocator, heap, 0, mImage, nullptr)
                : allocResult;
        if (allocResult == VK_SUCCESS && bindResult == VK_SUCCESS) {
            // Shared ownership: the graph's physical block and every image
            // bound into the heap hold a handle to it.
            aliasedHeap = std::shared_ptr<void>(
                heap, [allocator](void *memory) {
                    vmaFreeMemory(allocator, (VmaAllocation)memory);
                });
            mAliasedHeap = aliasedHeap;
            return;
        }
        if (allocResult != VK_SUCCESS) {
            LOG_ERROR("Vulkan error: {}", string_VkResult(allocResult));
        } else if (bindResult != VK_SUCCESS) {
            LOG_ERROR("Vulkan error: {}", string_VkResult(bindResult));
            vmaFreeMemory(allocator, heap);
        }
    } else {
        VmaAllocationInfo heapInfo{};
        vmaGetAllocationInfo(allocator,
                             static_cast<VmaAllocation>(aliasedHeap.get()),
                             &heapInfo);

        if (req.size <= heapInfo.size &&
            (req.memoryTypeBits & (1u << heapInfo.memoryType)) != 0) {
            VkResult bindResult = vmaBindImageMemory2(
                allocator, static_cast<VmaAllocation>(aliasedHeap.get()), 0,
                mImage, nullptr);
            if (bindResult == VK_SUCCESS) {
                mAliasedHeap = aliasedHeap;
                return;
            }
            LOG_ERROR("Vulkan error: {}", string_VkResult(bindResult));
        } else {
            LOG_WARNING("VkImage: image does not fit aliased heap ({} of {} "
                        "bytes); falling back to dedicated memory.",
                        req.size, heapInfo.size);
        }
    }

    // Fallback: the image cannot share the requested heap, give it dedicated
    // memory of its own.
    vkDestroyImage(mCore->GetDevice(), mImage, nullptr);
    mImage = VK_NULL_HANDLE;

    VmaAllocationCreateInfo allocInfo{
        .usage = VMA_MEMORY_USAGE_AUTO,
    };

    VK_CHECK(vmaCreateImage(mCore->GetAllocator(), &imageInfo, &allocInfo,
                            &mImage, &mAllocation, nullptr));
}

void VkImage::CreateImageView(VkImageUsageFlags usage, b8 separateViews) {
    VkDevice device = mCore->GetDevice();

    VkImageAspectFlags aspectFlags;
    if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
        aspectFlags = VK_IMAGE_ASPECT_DEPTH_BIT;
    } else {
        aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    }

    VkImageSubresourceRange subresourceRange{
        .aspectMask = aspectFlags,
        .baseMipLevel = 0,
        .levelCount = mMipLevels,
        .baseArrayLayer = 0,
        .layerCount = mArrayLayers,
    };

    VkImageViewCreateInfo globalViewInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = mImage,
        .viewType = (mArrayLayers > 1) ? VK_IMAGE_VIEW_TYPE_2D_ARRAY
                                       : VK_IMAGE_VIEW_TYPE_2D,
        .format = mFormat,
        .subresourceRange = subresourceRange,
    };

    VK_CHECK(
        vkCreateImageView(device, &globalViewInfo, nullptr, &mGlobalImageView));

    if (separateViews) {
        mMipImageViews.resize(mMipLevels);
        for (u32 i = 0; i < mMipLevels; i++) {
            VkImageViewCreateInfo mipViewInfo = globalViewInfo;
            mipViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            mipViewInfo.subresourceRange.baseMipLevel = i;
            mipViewInfo.subresourceRange.levelCount = 1;
            mipViewInfo.subresourceRange.layerCount = 1;

            VK_CHECK(vkCreateImageView(device, &mipViewInfo, nullptr,
                                       &mMipImageViews[i]));
        }
    }

    if (mArrayLayers > 1) {
        mLayerImageViews.resize(mArrayLayers);
        for (u32 layer = 0; layer < mArrayLayers; layer++) {
            VkImageSubresourceRange layerSubresourceRange{
                .aspectMask = aspectFlags,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = layer,
                .layerCount = 1,
            };

            VkImageViewCreateInfo layerViewInfo{
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = mImage,
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = mFormat,
                .subresourceRange = layerSubresourceRange,
            };

            VK_CHECK(vkCreateImageView(device, &layerViewInfo, nullptr,
                                       &mLayerImageViews[layer]));
        }
    }
}

} // namespace SnowEngine::Vulkan