#pragma once

#include <memory>

#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine::Vulkan {
class VkCore;

class VkRenderDevice : public IRenderDevice {
public:
    explicit VkRenderDevice(b8 enableValidation = false);
    ~VkRenderDevice() override = default;

    GraphicsBackend GetBackend() const override {
        return GraphicsBackend::Vulkan;
    }
    b8 IsValid() const override;

    void SetFrameCount(u32 frameCount) override;
    void Submit(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 frameIndex) override;
    void WaitIdle() override;
    void EnqueueDeletion(u32 frameIndex, std::function<void()> fn) override;
    void FlushDeletions(u32 frameIndex) override;
    void FlushAllDeletions() override;

    CommandBuffer *CreateCommandBuffer(u32 count,
                                       const std::string &debugName) override;

    std::shared_ptr<MemoryPool> CreateDynamicMemoryPool(u64 blockSize) override;
    std::shared_ptr<MemoryPool> CreateStaticMemoryPool(u64 blockSize) override;
    std::shared_ptr<MemoryPool>
    CreateStaticImageMemoryPool(u64 blockSize) override;
    std::shared_ptr<VirtualBuffer>
    CreateVirtualBuffer(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                        const std::string &debugName) override;
    std::shared_ptr<ImageHeap>
    CreateImageHeap(u64 size, const std::shared_ptr<MemoryPool> &pool,
                    u32 memoryTypeBits) override;

    VertexBuffer *CreateVertexBuffer(const Vertex *data, u32 count,
                                     const std::string &debugName) override;
    IndexBuffer *CreateIndexBuffer(const u32 *data, u32 count,
                                   const std::string &debugName) override;
    std::unique_ptr<UniformBufferImpl>
    CreateUniformBuffer(const void *data, u64 size, MemoryPool *pool,
                        const std::string &debugName) override;
    std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(u32 size, MemoryPool *pool,
                        const std::string &debugName) override;
    std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(const void *data, u32 size, MemoryPool *pool,
                        const std::string &debugName) override;
    std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(u32 size, MemoryPool *pool,
                         const std::string &debugName) override;
    std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(const void *data, u32 size, MemoryPool *pool,
                         const std::string &debugName) override;

    ImageSampler *CreateImageSampler(AddressMode addressMode,
                                     FilterMode filterMode,
                                     BorderColor borderColor,
                                     CompareOp compareOp) override;
    Image *CreateImage(u32 width, u32 height, ImageFormat format,
                       ImageLayout layout, u32 layerCount, u32 mipLevels,
                       bool separateViews, u32 sampleCount, ImageUsage usage,
                       const std::shared_ptr<MemoryPool> &memoryPool,
                       const std::string &debugName) override;
    Image *CreateImage(u32 width, u32 height, ImageFormat format,
                       const void *data, ImageLayout layout, u32 mipLevels,
                       bool separateViews,
                       const std::shared_ptr<MemoryPool> &memoryPool,
                       const std::string &debugName) override;
    Image *CreateUnboundImage(u32 width, u32 height, ImageFormat format,
                              ImageLayout layout, u32 layerCount, u32 mipLevels,
                              bool separateViews, u32 sampleCount,
                              ImageUsage usage,
                              const std::string &debugName) override;

    Shader *CreateShader(const std::string &filePath, ShaderStage stage,
                         const std::string &entryPoint) override;
    Pipeline *CreateGraphicsPipeline(const std::vector<Asset<Shader>> &shaders,
                                     const PipelineDynamicInfo &dynamicInfo,
                                     const PipelineSettings &settings,
                                     uvec2 extent,
                                     const std::string &debugName) override;
    ComputePipeline *
    CreateComputePipeline(const Asset<Shader> &shader,
                          const std::string &debugName) override;
    RayTracingPipeline *
    CreateRayTracingPipeline(const std::vector<Asset<Shader>> &shaders,
                             u32 maxRecursionDepth,
                             const std::string &debugName) override;

    DescriptorSet *CreateDescriptorSet(const Pipeline *pipeline, u32 setIndex,
                                       u32 count,
                                       u32 maxVariableDescriptorCount) override;
    DescriptorSet *
    CreateDescriptorSet(const ComputePipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) override;
    DescriptorSet *
    CreateDescriptorSet(const RayTracingPipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) override;

    BottomLevelAccelerationStructure *
    CreateBLAS(const BLASInput &input) override;
    TopLevelAccelerationStructure *CreateTLAS(u32 instanceCount) override;

    const std::shared_ptr<VkCore> &GetVkCore() const { return mCore; }

private:
    std::shared_ptr<VkCore> mCore;
};
} // namespace SnowEngine::Vulkan
