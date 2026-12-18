#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/ShaderManifest.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class BottomLevelAccelerationStructure;
class CommandBuffer;
class ComputePipeline;
class DescriptorSet;
class Image;
class ImageHeap;
class ImageSampler;
class IndexBuffer;
class IndirectBufferImpl;
class MemoryPool;
class Pipeline;
class RayTracingPipeline;
class Shader;
class StorageBufferImpl;
class TopLevelAccelerationStructure;
class UniformBufferImpl;
class VertexBuffer;
class VirtualBuffer;
struct BLASInput;
struct PipelineDynamicInfo;
struct PipelineSettings;
struct Vertex;

enum class GraphicsBackend : u8 {
    Vulkan = 0,
};

/**
 * @brief Backend-agnostic GPU device interface.
 *
 * All renderer resources and submissions route through IRenderDevice so that
 * engine subsystems (`Core`, `Graphics`, `Assets`, `Api`) never include or
 * depend on backend-specific RHI types (Vulkan, DX12, Metal).
 */
class IRenderDevice {
public:
    static std::shared_ptr<IRenderDevice>
    Create(GraphicsBackend backend = GraphicsBackend::Vulkan,
           b8 enableValidation = false);

    virtual ~IRenderDevice() = default;

    virtual GraphicsBackend GetBackend() const = 0;
    virtual b8 IsValid() const = 0;

    virtual void SetFrameCount(u32 frameCount) = 0;
    virtual void Submit(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        u32 frameIndex) = 0;
    virtual void WaitIdle() = 0;
    virtual void EnqueueDeletion(u32 frameIndex, std::function<void()> fn) = 0;
    virtual void FlushDeletions(u32 frameIndex) = 0;
    virtual void FlushAllDeletions() = 0;

    virtual CommandBuffer *
    CreateCommandBuffer(u32 count, const std::string &debugName) = 0;

    virtual std::shared_ptr<MemoryPool>
    CreateDynamicMemoryPool(u64 blockSize) = 0;
    virtual std::shared_ptr<MemoryPool>
    CreateStaticMemoryPool(u64 blockSize) = 0;
    virtual std::shared_ptr<MemoryPool>
    CreateStaticImageMemoryPool(u64 blockSize) = 0;
    virtual std::shared_ptr<VirtualBuffer>
    CreateVirtualBuffer(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                        const std::string &debugName) = 0;
    virtual std::shared_ptr<ImageHeap>
    CreateImageHeap(u64 size, const std::shared_ptr<MemoryPool> &pool,
                    u32 memoryTypeBits) = 0;

    virtual VertexBuffer *CreateVertexBuffer(const Vertex *data, u32 count,
                                             const std::string &debugName) = 0;
    virtual IndexBuffer *CreateIndexBuffer(const u32 *data, u32 count,
                                           const std::string &debugName) = 0;
    virtual std::unique_ptr<UniformBufferImpl>
    CreateUniformBuffer(const void *data, u64 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    virtual std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(u32 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    virtual std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(const void *data, u32 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    virtual std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(u32 size, MemoryPool *pool,
                         const std::string &debugName) = 0;
    virtual std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(const void *data, u32 size, MemoryPool *pool,
                         const std::string &debugName) = 0;

    virtual ImageSampler *CreateImageSampler(AddressMode addressMode,
                                             FilterMode filterMode,
                                             BorderColor borderColor,
                                             CompareOp compareOp) = 0;
    virtual Image *CreateImage(u32 width, u32 height, ImageFormat format,
                               ImageLayout layout, u32 layerCount, u32 mipLevels,
                               bool separateViews, u32 sampleCount,
                               ImageUsage usage,
                               const std::shared_ptr<MemoryPool> &memoryPool,
                               const std::string &debugName) = 0;
    virtual Image *CreateImage(u32 width, u32 height, ImageFormat format,
                               const void *data, ImageLayout layout,
                               u32 mipLevels, bool separateViews,
                               const std::shared_ptr<MemoryPool> &memoryPool,
                               const std::string &debugName) = 0;
    virtual Image *CreateUnboundImage(u32 width, u32 height, ImageFormat format,
                                      ImageLayout layout, u32 layerCount,
                                      u32 mipLevels, bool separateViews,
                                      u32 sampleCount, ImageUsage usage,
                                      const std::string &debugName) = 0;

    virtual Shader *CreateShader(const std::string &filePath, ShaderStage stage,
                                 const std::string &entryPoint) = 0;
    virtual Pipeline *
    CreateGraphicsPipeline(const std::vector<Asset<Shader>> &shaders,
                           const PipelineDynamicInfo &dynamicInfo,
                           const PipelineSettings &settings, uvec2 extent,
                           const std::string &debugName) = 0;
    virtual ComputePipeline *
    CreateComputePipeline(const Asset<Shader> &shader,
                          const std::string &debugName) = 0;
    virtual RayTracingPipeline *
    CreateRayTracingPipeline(const std::vector<Asset<Shader>> &shaders,
                             u32 maxRecursionDepth,
                             const std::string &debugName) = 0;

    virtual DescriptorSet *
    CreateDescriptorSet(const Pipeline *pipeline, u32 setIndex, u32 count,
                        u32 maxVariableDescriptorCount) = 0;
    virtual DescriptorSet *
    CreateDescriptorSet(const ComputePipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) = 0;
    virtual DescriptorSet *
    CreateDescriptorSet(const RayTracingPipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) = 0;

    virtual BottomLevelAccelerationStructure *
    CreateBLAS(const BLASInput &input) = 0;
    virtual TopLevelAccelerationStructure *CreateTLAS(u32 instanceCount) = 0;

protected:
    IRenderDevice() = default;
};
} // namespace SnowEngine
