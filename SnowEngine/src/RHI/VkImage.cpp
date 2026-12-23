#include "VkImage.h"

#include <algorithm>
#include <cassert>
#include <cstring>

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkMemoryPool.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
b8 IsBlockCompressedFormat(VkFormat format) {
    return format >= VK_FORMAT_BC1_RGB_UNORM_BLOCK &&
           format <= VK_FORMAT_BC7_SRGB_BLOCK;
}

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
        return VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    case BorderColor::OpaqueWhite:
        return VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    default:
        LOG_ERROR("Unsupported border color!");
        return VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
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
                               BorderColor borderColor, CompareOp compareOp,
                               f32 maxAnisotropy)
    : mVkCore(vkCore) {
    CreateSampler(ConvertAddressMode(addressMode),
                  ConvertFilterMode(filterMode),
                  ConvertBorderColor(borderColor), ConvertCompareOp(compareOp),
                  maxAnisotropy);
}

VkImageSampler::~VkImageSampler() {
    // Samplers are cached and owned by VkCore; destroyed on device shutdown.
    mSampler = VK_NULL_HANDLE;
}

void VkImageSampler::CreateSampler(VkSamplerAddressMode addressMode,
                                   VkFilter filterMode,
                                   VkBorderColor borderColor,
                                   VkCompareOp compareOp, f32 maxAnisotropy) {
    mSampler = mVkCore->GetOrCreateSampler(addressMode, filterMode, borderColor,
                                           compareOp, maxAnisotropy);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
                 u32 arrayLayers, u32 mipLevels, b8 separateViews,
                 u32 sampleCount, std::shared_ptr<VkMemoryPool> memoryPool,
                 const std::string &debugName)
    : mCore(core), mMemoryPool(memoryPool), mExtent({width, height}),
      mFormat(format), mMipLevels(mipLevels == 0 ? 1 : mipLevels),
      mSampleCount(sampleCount == 0 ? 1 : sampleCount),
      mArrayLayers(arrayLayers == 0 ? 1 : arrayLayers) {
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (mMipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    mImageLayouts =
        std::vector<VkImageLayout>(mMipLevels * mArrayLayers, layout);

    AllocateImage(usage);
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);
    if (mAllocation != VK_NULL_HANDLE) {
        vmaSetAllocationName(mCore->GetAllocator(), mAllocation,
                             debugName.empty() ? "VkImage (unnamed)"
                                               : debugName.c_str());
    }

    if (mMipLevels > 1 && !IsBlockCompressedFormat(mFormat)) {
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
                 u32 sampleCount, const std::string &debugName)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mMipLevels(mipLevels == 0 ? 1 : mipLevels),
      mSampleCount(sampleCount == 0 ? 1 : sampleCount),
      mArrayLayers(arrayLayers == 0 ? 1 : arrayLayers) {
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (mMipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    mPendingLayout = layout;
    // Unbound transient images start in VK_IMAGE_LAYOUT_UNDEFINED; the render
    // graph transitions them inline on first use without blocking stalls.
    mImageLayouts = std::vector<VkImageLayout>(mMipLevels * mArrayLayers,
                                               VK_IMAGE_LAYOUT_UNDEFINED);

    VkImageCreateInfo imageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = VK_IMAGE_CREATE_ALIAS_BIT,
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

    VK_CHECK(vkCreateImage(mCore->GetDevice(), &imageInfo, nullptr, &mImage));
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);

    if (mImage != VK_NULL_HANDLE) {
        // The driver's real requirements decide which heap the image can be
        // bound into; they are only known once the image exists.
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(mCore->GetDevice(), mImage, &req);
        mRequiredSize = static_cast<u64>(req.size);
        mRequiredAlignment = static_cast<u64>(req.alignment);
        mRequiredTypeBits = req.memoryTypeBits;
    }

    // Views and layout transitions are deferred until the image is bound to
    // memory (BindToHeap); both are invalid on images without memory.
    mPendingUsage = usage;
    mPendingSeparateViews = separateViews;
    mPendingDebugName = debugName;
}

b8 VkImage::BindToHeap(const std::shared_ptr<ImageHeap> &heap) {
    if (mAllocation != VK_NULL_HANDLE || mAliasedHeap != nullptr ||
        mImage == VK_NULL_HANDLE) {
        return false;
    }

    auto vkHeap = std::dynamic_pointer_cast<VkImageHeap>(heap);
    if (!vkHeap || vkHeap->GetAllocation() == VK_NULL_HANDLE) {
        return false;
    }
    if (mRequiredSize > vkHeap->GetSize() ||
        mRequiredAlignment > vkHeap->GetAlignment() ||
        (mRequiredTypeBits & (1u << vkHeap->GetMemoryType())) == 0) {
        return false;
    }

    VkResult result = vmaBindImageMemory2(
        mCore->GetAllocator(), vkHeap->GetAllocation(), 0, mImage, nullptr);
    if (result != VK_SUCCESS) {
        LOG_ERROR("Vulkan error: {}", string_VkResult(result));
        return false;
    }
    mAliasedHeap = heap;

    // Transient placed images start in VK_IMAGE_LAYOUT_UNDEFINED and are
    // transitioned inline on the frame command buffer by RenderGraph::Execute.
    // Avoid synchronous SubmitInstantCommand / vkQueueWaitIdle stalls and
    // uninitialized mipmap blits during graph compilation / window resizes.
    mImageLayouts.assign(mMipLevels * mArrayLayers, VK_IMAGE_LAYOUT_UNDEFINED);

    CreateImageView(mPendingUsage, mPendingSeparateViews);

    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mGlobalImageView,
                 mPendingDebugName);
    if (mPendingSeparateViews) {
        for (u32 i = 0; i < mMipImageViews.size(); i++) {
            SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW,
                         (u64)mMipImageViews[i],
                         mPendingDebugName + "_mip_" + std::to_string(i));
        }
    }
    for (u32 i = 0; i < mLayerImageViews.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE_VIEW, (u64)mLayerImageViews[i],
                     mPendingDebugName + "_layer_" + std::to_string(i));
    }

    mPendingUsage = 0;
    mPendingSeparateViews = false;
    mPendingDebugName.clear();

    return true;
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageLayout layout, const void *data,
                 u32 arrayLayers, u32 mipLevels, b8 separateViews,
                 std::shared_ptr<VkMemoryPool> memoryPool,
                 const std::string &debugName)
    : mCore(core), mMemoryPool(memoryPool), mExtent({width, height}),
      mFormat(format), mMipLevels(mipLevels == 0 ? 1 : mipLevels),
      mArrayLayers(arrayLayers == 0 ? 1 : arrayLayers) {
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    AllocateImage(usage);
    mOwnsImage = true;
    SetDebugName(mCore, VK_OBJECT_TYPE_IMAGE, (u64)mImage, debugName);
    if (mAllocation != VK_NULL_HANDLE) {
        vmaSetAllocationName(mCore->GetAllocator(), mAllocation,
                             debugName.empty() ? "VkImage (unnamed)"
                                               : debugName.c_str());
    }

    TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, mMipLevels,
                          mArrayLayers);
    mImageLayouts = std::vector<VkImageLayout>(
        mMipLevels * mArrayLayers, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    const VkDeviceSize imageSize =
        GetImageSize(width, height, mArrayLayers, mFormat);

    VkBuffer stagingBuffer(
        mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, debugName + "_staging");

    void *mappedData = stagingBuffer.GetMappedData();
    if (mappedData && data) {
        std::memcpy(mappedData, data, static_cast<size_t>(imageSize));
    }

    CopyBufferToImage(mCore, stagingBuffer.GetBuffer(), mImage, width, height);

    if (mMipLevels > 1 && !IsBlockCompressedFormat(mFormat)) {
        GenerateMipmaps(mCore, mImage, mFormat, width, height, mMipLevels,
                        mArrayLayers, mImageLayouts[0], layout);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat, mImageLayouts[0], layout,
                              0, mMipLevels, mArrayLayers);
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
      mMipLevels(1), mImageLayouts(1, VK_IMAGE_LAYOUT_UNDEFINED),
      mArrayLayers(1) {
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

b8 VkImage::Readback(std::vector<u8> &outData, u32 mipLevel) {
    if (mImage == VK_NULL_HANDLE || !mCore) {
        return false;
    }

    const u32 mip = mMipLevels > 0 ? std::min(mipLevel, mMipLevels - 1) : 0;
    const u32 width = std::max(1u, mExtent.width >> mip);
    const u32 height = std::max(1u, mExtent.height >> mip);
    const VkDeviceSize imageSize = GetImageSize(width, height, 1, mFormat);
    if (imageSize == 0) {
        return false;
    }

    // Host-visible cached staging buffer that receives the image copy.
    VkBuffer staging(mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                     VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                         VMA_ALLOCATION_CREATE_MAPPED_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 0, nullptr,
                     "ReadbackStaging");
    if (staging.GetMappedData() == nullptr) {
        return false;
    }

    // The composite image is left in its render-graph layout (usually
    // GENERAL). Transition through TRANSFER_SRC_OPTIMAL and restore it so the
    // next frame's graph still observes the layout it expects.
    const VkImageLayout previousLayout = GetLayout(mip, 0);
    const VkImageLayout readbackLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    mCore->SubmitInstantCommand([&](::VkCommandBuffer cmd) {
        if (previousLayout != readbackLayout) {
            TransitionImageLayout(cmd, mImage, mFormat, previousLayout,
                                  readbackLayout, mip, 1, 1);
        }

        VkBufferImageCopy region{};
        region.bufferOffset = 0;
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, 1};
        region.imageOffset = {0, 0, 0};
        region.imageExtent = {width, height, 1};
        vkCmdCopyImageToBuffer(cmd, mImage, readbackLayout, staging.GetBuffer(),
                               1, &region);

        if (previousLayout != readbackLayout &&
            previousLayout != VK_IMAGE_LAYOUT_UNDEFINED) {
            TransitionImageLayout(cmd, mImage, mFormat, readbackLayout,
                                  previousLayout, mip, 1, 1);
        }
    });

    vmaInvalidateAllocation(mCore->GetAllocator(), staging.GetAllocation(), 0,
                            imageSize);
    outData.resize(static_cast<size_t>(imageSize));
    std::memcpy(outData.data(), staging.GetMappedData(),
                static_cast<size_t>(imageSize));
    return true;
}

b8 VkImage::RecordReadback(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           u32 mipLevel) {
    if (mImage == VK_NULL_HANDLE || !mCore || !commandBuffer) {
        return false;
    }

    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    if (!vkCommandBuffer) {
        return false;
    }

    const u32 mip = mMipLevels > 0 ? std::min(mipLevel, mMipLevels - 1) : 0;
    const u32 width = std::max(1u, mExtent.width >> mip);
    const u32 height = std::max(1u, mExtent.height >> mip);
    const VkDeviceSize imageSize = GetImageSize(width, height, 1, mFormat);
    if (imageSize == 0) {
        return false;
    }

    const u32 frameIndex = vkCommandBuffer->GetCurrentFrameIndex();
    if (mReadbackSlots.size() <= frameIndex) {
        mReadbackSlots.resize(frameIndex + 1);
    }
    ReadbackSlot &slot = mReadbackSlots[frameIndex];

    if (!slot.Buffer || slot.Capacity < static_cast<u64>(imageSize)) {
        slot.Buffer = std::make_unique<VkBuffer>(
            mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 0, nullptr,
            "ReadbackRingBuffer_" + std::to_string(frameIndex));
        if (!slot.Buffer || slot.Buffer->GetMappedData() == nullptr) {
            slot.Buffer.reset();
            slot.Capacity = 0;
            slot.Size = 0;
            return false;
        }
        slot.Capacity = static_cast<u64>(imageSize);
    }
    slot.Size = static_cast<u64>(imageSize);

    ::VkCommandBuffer cmd = vkCommandBuffer->GetCommandBuffer();
    const VkImageLayout previousLayout = GetLayout(mip, 0);
    const VkImageLayout readbackLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    if (previousLayout != readbackLayout) {
        TransitionImageLayout(cmd, mImage, mFormat, previousLayout,
                              readbackLayout, mip, 1, 1);
    }

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, 1};
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {width, height, 1};
    vkCmdCopyImageToBuffer(cmd, mImage, readbackLayout,
                           slot.Buffer->GetBuffer(), 1, &region);

    if (previousLayout != readbackLayout &&
        previousLayout != VK_IMAGE_LAYOUT_UNDEFINED) {
        TransitionImageLayout(cmd, mImage, mFormat, readbackLayout,
                              previousLayout, mip, 1, 1);
    }

    return true;
}

b8 VkImage::FetchReadback(std::vector<u8> &outData, u32 frameIndex) const {
    if (!mCore || frameIndex >= mReadbackSlots.size()) {
        return false;
    }
    const ReadbackSlot &slot = mReadbackSlots[frameIndex];
    if (!slot.Buffer || slot.Buffer->GetMappedData() == nullptr ||
        slot.Size == 0) {
        return false;
    }

    vmaInvalidateAllocation(mCore->GetAllocator(), slot.Buffer->GetAllocation(),
                            0, slot.Size);
    outData.resize(static_cast<size_t>(slot.Size));
    std::memcpy(outData.data(), slot.Buffer->GetMappedData(),
                static_cast<size_t>(slot.Size));
    return true;
}

std::shared_ptr<VkImageHeap>
VkImageHeap::Create(std::shared_ptr<VkCore> core, VkDeviceSize size,
                    std::shared_ptr<VkMemoryPool> pool,
                    uint32_t memoryTypeBits) {
    auto heap = std::shared_ptr<VkImageHeap>(new VkImageHeap(
        std::move(core), size, std::move(pool), memoryTypeBits));
    return heap->mAllocation != VK_NULL_HANDLE ? heap : nullptr;
}

VkImageHeap::VkImageHeap(std::shared_ptr<VkCore> core, VkDeviceSize size,
                         std::shared_ptr<VkMemoryPool> pool,
                         uint32_t memoryTypeBits)
    : mCore(std::move(core)), mPool(std::move(pool)) {
    static constexpr VkDeviceSize kPlacementAlignment = 65536; // 64 KB

    // Reserve headroom for allocator padding so that later images are more
    // likely to bind without falling back to dedicated memory.
    VkDeviceSize heapSize = (size + size / 8 + kPlacementAlignment - 1) &
                            ~(kPlacementAlignment - 1);

    VkMemoryRequirements heapReq{
        .size = heapSize,
        .alignment = kPlacementAlignment,
        // Pooled allocations ignore memory type selection and use the type of
        // their pool; dedicated heaps honor the caller's requirements so that
        // images can bind into them.
        .memoryTypeBits = mPool ? 0 : memoryTypeBits,
    };

    VmaAllocationCreateInfo heapInfo{};
    if (mPool) {
        heapInfo.pool = mPool->GetPool();
    } else {
        heapInfo.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    }

    VkResult result = vmaAllocateMemory(mCore->GetAllocator(), &heapReq,
                                        &heapInfo, &mAllocation, nullptr);
    if (result != VK_SUCCESS) {
        LOG_ERROR("Vulkan error: {}", string_VkResult(result));
        mAllocation = VK_NULL_HANDLE;
        return;
    }

    VmaAllocationInfo allocInfoOut{};
    vmaGetAllocationInfo(mCore->GetAllocator(), mAllocation, &allocInfoOut);
    mMemoryType = allocInfoOut.memoryType;
    vmaSetAllocationName(mCore->GetAllocator(), mAllocation, "VkImageHeap");

    mSize = static_cast<u64>(heapSize);
}

VkImageHeap::~VkImageHeap() {
    if (mAllocation != VK_NULL_HANDLE) {
        vmaFreeMemory(mCore->GetAllocator(), mAllocation);
    }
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

    VmaAllocationCreateInfo allocInfo{};
    if (mMemoryPool) {
        assert(!mMemoryPool->IsDynamic() &&
               "VkImage cannot be allocated from a dynamic buffer pool!");
        allocInfo.pool = mMemoryPool->GetPool();
    } else {
        allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    }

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