#include "RHI/VkRenderDevice.h"

#include "Core/Logger.h"
#include "RHI/VkAccelerationStructure.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkImage.h"
#include "RHI/VkMemoryPool.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkShader.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
namespace {
VkImageUsageFlags DeriveImageUsageFlags(ImageLayout layout, ImageUsage usage) {
    if (usage == ImageUsage::None) {
        if (layout == ImageLayout::ColorAttachment) {
            return VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT;
        } else if (layout == ImageLayout::DepthStencilAttachment) {
            return VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT;
        } else {
            return VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
                   VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        }
    }

    VkImageUsageFlags vkUsage{};
    if (HasImageUsage(usage, ImageUsage::Sampled)) {
        vkUsage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::Storage)) {
        vkUsage |= VK_IMAGE_USAGE_STORAGE_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::ColorAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::DepthStencilAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::InputAttachment)) {
        vkUsage |= VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::TransferSrc)) {
        vkUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    if (HasImageUsage(usage, ImageUsage::TransferDst)) {
        vkUsage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    return vkUsage;
}
} // namespace

VkRenderDevice::VkRenderDevice(b8 enableValidation)
    : mCore(std::make_shared<VkCore>(enableValidation)) {}

b8 VkRenderDevice::IsValid() const { return mCore && mCore->IsValid(); }

void VkRenderDevice::SetFrameCount(u32 frameCount) {
    if (mCore) {
        mCore->SetFrameCount(frameCount);
    }
}

void VkRenderDevice::Submit(const std::shared_ptr<CommandBuffer> &commandBuffer,
                            u32 frameIndex) {
    if (!mCore || !commandBuffer) {
        return;
    }
    auto vkCmd = std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    if (!vkCmd) {
        LOG_ERROR("VkRenderDevice::Submit: command buffer is not Vulkan.");
        return;
    }
    mCore->Submit(vkCmd->GetCommandBuffer(frameIndex),
                  vkCmd->GetFence(frameIndex));
}

void VkRenderDevice::WaitIdle() {
    if (mCore) {
        mCore->WaitIdle();
    }
}

void VkRenderDevice::EnqueueDeletion(u32 frameIndex, std::function<void()> fn) {
    if (mCore) {
        mCore->EnqueueDeletion(frameIndex, std::move(fn));
    } else if (fn) {
        fn();
    }
}

void VkRenderDevice::FlushDeletions(u32 frameIndex) {
    if (mCore) {
        mCore->FlushDeletions(frameIndex);
    }
}

void VkRenderDevice::FlushAllDeletions() {
    if (mCore) {
        mCore->FlushAllDeletions();
    }
}

CommandBuffer *
VkRenderDevice::CreateCommandBuffer(u32 count, const std::string &debugName) {
    return new VkCommandBuffer(mCore, mCore->GetGraphicsQueue().Index, count,
                               debugName);
}

std::shared_ptr<MemoryPool>
VkRenderDevice::CreateDynamicMemoryPool(u64 blockSize) {
    return VkMemoryPool::CreateDynamic(mCore,
                                       static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<MemoryPool>
VkRenderDevice::CreateStaticMemoryPool(u64 blockSize) {
    return VkMemoryPool::CreateStatic(mCore,
                                      static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<MemoryPool>
VkRenderDevice::CreateStaticImageMemoryPool(u64 blockSize) {
    return VkMemoryPool::CreateStaticImage(
        mCore, static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<VirtualBuffer>
VkRenderDevice::CreateVirtualBuffer(const std::shared_ptr<MemoryPool> &pool,
                                    u64 capacity,
                                    const std::string &debugName) {
    auto vkPool = std::dynamic_pointer_cast<VkMemoryPool>(pool);
    if (!vkPool) {
        LOG_ERROR("VkRenderDevice::CreateVirtualBuffer requires a valid "
                  "memory pool.");
        return nullptr;
    }

    VkBufferUsageFlags usageFlags =
        vkPool->IsDynamic()
            ? (VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
               VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
               VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
            : (VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
               VK_BUFFER_USAGE_TRANSFER_DST_BIT |
               VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
               VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);

    return std::make_shared<VkVirtualBuffer>(
        mCore, std::move(vkPool), static_cast<VkDeviceSize>(capacity),
        usageFlags, debugName);
}

std::shared_ptr<ImageHeap>
VkRenderDevice::CreateImageHeap(u64 size,
                                const std::shared_ptr<MemoryPool> &pool,
                                u32 memoryTypeBits) {
    auto vkPool = std::dynamic_pointer_cast<VkMemoryPool>(pool);
    return VkImageHeap::Create(mCore, static_cast<VkDeviceSize>(size),
                               std::move(vkPool), memoryTypeBits);
}

VertexBuffer *VkRenderDevice::CreateVertexBuffer(const Vertex *data, u32 count,
                                                 const std::string &debugName) {
    return new VkVertexBuffer(mCore, data, count, debugName);
}

IndexBuffer *VkRenderDevice::CreateIndexBuffer(const u32 *data, u32 count,
                                               const std::string &debugName) {
    return new VkIndexBuffer(mCore, data, count, debugName);
}

std::unique_ptr<UniformBufferImpl>
VkRenderDevice::CreateUniformBuffer(const void *data, u64 size,
                                    MemoryPool *pool,
                                    const std::string &debugName) {
    if (data == nullptr) {
        return std::make_unique<VkUniformBuffer>(
            mCore, static_cast<u32>(size), pool, debugName);
    }
    return std::make_unique<VkUniformBuffer>(
        mCore, data, static_cast<u32>(size), pool, debugName);
}

std::unique_ptr<StorageBufferImpl>
VkRenderDevice::CreateStorageBuffer(u32 size, MemoryPool *pool,
                                    const std::string &debugName) {
    return std::make_unique<VkStorageBuffer>(mCore, size, pool, debugName);
}

std::unique_ptr<StorageBufferImpl>
VkRenderDevice::CreateStorageBuffer(const void *data, u32 size,
                                    MemoryPool *pool,
                                    const std::string &debugName) {
    return std::make_unique<VkStorageBuffer>(mCore, data, size, pool,
                                             debugName);
}

std::unique_ptr<IndirectBufferImpl>
VkRenderDevice::CreateIndirectBuffer(u32 size, MemoryPool *pool,
                                     const std::string &debugName) {
    return std::make_unique<VkIndirectBuffer>(mCore, size, pool, debugName);
}

std::unique_ptr<IndirectBufferImpl>
VkRenderDevice::CreateIndirectBuffer(const void *data, u32 size,
                                     MemoryPool *pool,
                                     const std::string &debugName) {
    return std::make_unique<VkIndirectBuffer>(mCore, data, size, pool,
                                              debugName);
}

ImageSampler *VkRenderDevice::CreateImageSampler(AddressMode addressMode,
                                                 FilterMode filterMode,
                                                 BorderColor borderColor,
                                                 CompareOp compareOp,
                                                 f32 maxAnisotropy) {
    return new VkImageSampler(mCore, addressMode, filterMode, borderColor,
                              compareOp, maxAnisotropy);
}

Image *VkRenderDevice::CreateImage(
    u32 width, u32 height, ImageFormat format, ImageLayout layout,
    u32 layerCount, u32 mipLevels, bool separateViews, u32 sampleCount,
    ImageUsage usage, const std::shared_ptr<MemoryPool> &memoryPool,
    const std::string &debugName) {
    return new VkImage(
        mCore, width, height, ConvertImageFormat(format),
        DeriveImageUsageFlags(layout, usage), ConvertImageLayout(layout),
        layerCount, mipLevels, separateViews, sampleCount,
        std::dynamic_pointer_cast<VkMemoryPool>(memoryPool), debugName);
}

Image *VkRenderDevice::CreateImage(
    u32 width, u32 height, ImageFormat format, const void *data,
    ImageLayout layout, u32 mipLevels, bool separateViews,
    const std::shared_ptr<MemoryPool> &memoryPool,
    const std::string &debugName) {
    return new VkImage(mCore, width, height, ConvertImageFormat(format),
                       ConvertImageLayout(layout), data, 1, mipLevels,
                       separateViews,
                       std::dynamic_pointer_cast<VkMemoryPool>(memoryPool),
                       debugName);
}

Image *VkRenderDevice::CreateUnboundImage(
    u32 width, u32 height, ImageFormat format, ImageLayout layout,
    u32 layerCount, u32 mipLevels, bool separateViews, u32 sampleCount,
    ImageUsage usage, const std::string &debugName) {
    return new VkImage(mCore, width, height, ConvertImageFormat(format),
                       DeriveImageUsageFlags(layout, usage),
                       ConvertImageLayout(layout), layerCount, mipLevels,
                       separateViews, sampleCount, debugName);
}

Shader *VkRenderDevice::CreateShader(const std::string &filePath,
                                     ShaderStage stage,
                                     const std::string &entryPoint) {
    return VkShader::Create(mCore, filePath, GetShaderStage(stage), entryPoint);
}

Pipeline *VkRenderDevice::CreateGraphicsPipeline(
    const std::vector<Asset<Shader>> &shaders,
    const PipelineDynamicInfo &dynamicInfo, const PipelineSettings &settings,
    uvec2 extent, const std::string &debugName) {
    std::vector<const VkShader *> vkShaders;
    vkShaders.reserve(shaders.size());
    for (const auto &shader : shaders) {
        vkShaders.push_back(static_cast<const VkShader *>(shader.Get()));
    }

    DynamicRenderingInfo formats;
    formats.ColorFormats.reserve(dynamicInfo.ColorAttachmentFormats.size());
    for (const auto &format : dynamicInfo.ColorAttachmentFormats) {
        formats.ColorFormats.push_back(ConvertImageFormat(format));
    }
    formats.DepthFormat = ConvertImageFormat(dynamicInfo.DepthAttachmentFormat);
    formats.StencilFormat =
        ConvertImageFormat(dynamicInfo.StencilAttachmentFormat);

    return new VkPipeline(mCore, vkShaders, VkExtent2D{extent.x, extent.y},
                          formats, settings, debugName);
}

ComputePipeline *
VkRenderDevice::CreateComputePipeline(const Asset<Shader> &shader,
                                      const std::string &debugName) {
    const auto *vkShader = static_cast<const VkShader *>(shader.Get());
    return new VkComputePipeline(mCore, vkShader, debugName);
}

RayTracingPipeline *VkRenderDevice::CreateRayTracingPipeline(
    const std::vector<Asset<Shader>> &shaders, u32 maxRecursionDepth,
    const std::string &debugName) {
    std::vector<const VkShader *> vkShaders;
    vkShaders.reserve(shaders.size());
    for (const auto &shader : shaders) {
        vkShaders.push_back(static_cast<const VkShader *>(shader.Get()));
    }
    return new VkRayTracingPipeline(mCore, vkShaders, maxRecursionDepth,
                                    debugName);
}

DescriptorSet *
VkRenderDevice::CreateDescriptorSet(const Pipeline *pipeline, u32 setIndex,
                                    u32 count, u32 maxVariableDescriptorCount) {
    return new VkDescriptorSet(mCore, dynamic_cast<const VkPipeline *>(pipeline),
                               setIndex, count, maxVariableDescriptorCount);
}

DescriptorSet *
VkRenderDevice::CreateDescriptorSet(const ComputePipeline *pipeline,
                                    u32 setIndex, u32 count,
                                    u32 maxVariableDescriptorCount) {
    return new VkDescriptorSet(mCore, dynamic_cast<const VkPipeline *>(pipeline),
                               setIndex, count, maxVariableDescriptorCount);
}

DescriptorSet *
VkRenderDevice::CreateDescriptorSet(const RayTracingPipeline *pipeline,
                                    u32 setIndex, u32 count,
                                    u32 maxVariableDescriptorCount) {
    return new VkDescriptorSet(mCore, dynamic_cast<const VkPipeline *>(pipeline),
                               setIndex, count, maxVariableDescriptorCount);
}

BottomLevelAccelerationStructure *
VkRenderDevice::CreateBLAS(const BLASInput &input) {
    return new VkBottomLevelAccelerationStructure(mCore, input);
}

TopLevelAccelerationStructure *VkRenderDevice::CreateTLAS(u32 instanceCount) {
    return new VkTopLevelAccelerationStructure(mCore, instanceCount);
}
} // namespace SnowEngine::Vulkan
