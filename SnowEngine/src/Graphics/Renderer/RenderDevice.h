#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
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

/**
 * @brief Graphics backend implementation behind the render device interface.
 */
enum class GraphicsBackend : u8 {
    Vulkan = 0, ///< Vulkan backend.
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
    /**
     * @brief Creates a render device for the requested backend.
     *
     * @param backend The graphics backend to instantiate.
     * @param enableValidation Enables backend validation layers.
     * @return std::shared_ptr<IRenderDevice> The created device, or nullptr
     * on failure.
     */
    static std::shared_ptr<IRenderDevice>
    Create(GraphicsBackend backend = GraphicsBackend::Vulkan,
           b8 enableValidation = false);

    /** @brief Destroys the render device. */
    virtual ~IRenderDevice() = default;

    /**
     * @brief Gets the backend this device implements.
     *
     * @return GraphicsBackend The active backend.
     */
    virtual GraphicsBackend GetBackend() const = 0;
    /**
     * @brief Checks whether the device is initialized and usable.
     *
     * @return b8 True if the device is valid.
     */
    virtual b8 IsValid() const = 0;

    /**
     * @brief Sets the number of frames in flight.
     *
     * @param frameCount The frame count.
     */
    virtual void SetFrameCount(u32 frameCount) = 0;
    /**
     * @brief Submits a recorded command buffer for a frame.
     *
     * @param commandBuffer The command buffer to submit.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void Submit(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        u32 frameIndex) = 0;
    /**
     * @brief Blocks until the GPU becomes idle.
     */
    virtual void WaitIdle() = 0;
    /**
     * @brief Enqueues a deferred deletion to run once the frame completes.
     *
     * @param frameIndex The frame-in-flight index that owns the resource.
     * @param fn The deletion callback.
     */
    virtual void EnqueueDeletion(u32 frameIndex, std::function<void()> fn) = 0;
    /**
     * @brief Executes all deferred deletions scheduled for a frame.
     *
     * @param frameIndex The frame-in-flight index to flush.
     */
    virtual void FlushDeletions(u32 frameIndex) = 0;
    /**
     * @brief Executes all deferred deletions for every frame.
     */
    virtual void FlushAllDeletions() = 0;

    /**
     * @brief Creates a command buffer.
     *
     * @param count The number of frames in flight.
     * @param debugName An optional debug name.
     * @return CommandBuffer* The created command buffer.
     */
    virtual CommandBuffer *
    CreateCommandBuffer(u32 count, const std::string &debugName) = 0;

    /**
     * @brief Creates a dynamic (host-visible) memory pool.
     *
     * @param blockSize The size of each block in bytes.
     * @return std::shared_ptr<MemoryPool> The created pool.
     */
    virtual std::shared_ptr<MemoryPool>
    CreateDynamicMemoryPool(u64 blockSize) = 0;
    /**
     * @brief Creates a static (device-local) memory pool.
     *
     * @param blockSize The size of each block in bytes.
     * @return std::shared_ptr<MemoryPool> The created pool.
     */
    virtual std::shared_ptr<MemoryPool>
    CreateStaticMemoryPool(u64 blockSize) = 0;
    /**
     * @brief Creates a static image memory pool.
     *
     * @param blockSize The size of each block in bytes.
     * @return std::shared_ptr<MemoryPool> The created pool.
     */
    virtual std::shared_ptr<MemoryPool>
    CreateStaticImageMemoryPool(u64 blockSize) = 0;
    /**
     * @brief Creates a virtual buffer carved out of a memory pool.
     *
     * @param pool The pool to allocate from.
     * @param capacity The buffer capacity in bytes.
     * @param debugName An optional debug name.
     * @return std::shared_ptr<VirtualBuffer> The created buffer.
     */
    virtual std::shared_ptr<VirtualBuffer>
    CreateVirtualBuffer(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                        const std::string &debugName) = 0;
    /**
     * @brief Creates an image heap.
     *
     * @param size The heap size in bytes.
     * @param pool Optional pool to carve from.
     * @param memoryTypeBits Bitmask of allowed memory types.
     * @return std::shared_ptr<ImageHeap> The created heap.
     */
    virtual std::shared_ptr<ImageHeap>
    CreateImageHeap(u64 size, const std::shared_ptr<MemoryPool> &pool,
                    u32 memoryTypeBits) = 0;

    /**
     * @brief Creates a vertex buffer.
     *
     * @param data The vertex data.
     * @param count The number of vertices.
     * @param debugName An optional debug name.
     * @return VertexBuffer* The created buffer.
     */
    virtual VertexBuffer *CreateVertexBuffer(const Vertex *data, u32 count,
                                             const std::string &debugName) = 0;
    /**
     * @brief Creates an index buffer.
     *
     * @param data The index data.
     * @param count The number of indices.
     * @param debugName An optional debug name.
     * @return IndexBuffer* The created buffer.
     */
    virtual IndexBuffer *CreateIndexBuffer(const u32 *data, u32 count,
                                           const std::string &debugName) = 0;
    /**
     * @brief Creates a uniform buffer.
     *
     * @param data Optional initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<UniformBufferImpl> The created buffer.
     */
    virtual std::unique_ptr<UniformBufferImpl>
    CreateUniformBuffer(const void *data, u64 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    /**
     * @brief Creates an uninitialized storage buffer.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    virtual std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(u32 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    /**
     * @brief Creates a storage buffer with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    virtual std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(const void *data, u32 size, MemoryPool *pool,
                        const std::string &debugName) = 0;
    /**
     * @brief Creates an uninitialized indirect buffer.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    virtual std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(u32 size, MemoryPool *pool,
                         const std::string &debugName) = 0;
    /**
     * @brief Creates an indirect buffer with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    virtual std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(const void *data, u32 size, MemoryPool *pool,
                         const std::string &debugName) = 0;

    /**
     * @brief Creates an image sampler.
     *
     * @param addressMode The addressing mode.
     * @param filterMode The filtering mode.
     * @param borderColor The border color for ClampToBorder.
     * @param compareOp The depth comparison operation.
     * @return ImageSampler* The created sampler.
     */
    virtual ImageSampler *CreateImageSampler(AddressMode addressMode,
                                             FilterMode filterMode,
                                             BorderColor borderColor,
                                             CompareOp compareOp,
                                             f32 maxAnisotropy = 1.0f) = 0;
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
     * @param memoryPool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
    virtual Image *CreateImage(u32 width, u32 height, ImageFormat format,
                               ImageLayout layout, u32 layerCount,
                               u32 mipLevels, bool separateViews,
                               u32 sampleCount, ImageUsage usage,
                               const std::shared_ptr<MemoryPool> &memoryPool,
                               const std::string &debugName) = 0;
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
     * @param memoryPool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return Image* The created image.
     */
    virtual Image *CreateImage(u32 width, u32 height, ImageFormat format,
                               const void *data, ImageLayout layout,
                               u32 mipLevels, bool separateViews,
                               const std::shared_ptr<MemoryPool> &memoryPool,
                               const std::string &debugName) = 0;
    /**
     * @brief Creates an image without memory bound to it.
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
     * @return Image* The created unbound image.
     */
    virtual Image *CreateUnboundImage(u32 width, u32 height, ImageFormat format,
                                      ImageLayout layout, u32 layerCount,
                                      u32 mipLevels, bool separateViews,
                                      u32 sampleCount, ImageUsage usage,
                                      const std::string &debugName) = 0;

    /**
     * @brief Creates a shader from a shader file.
     *
     * @param filePath The shader file path.
     * @param stage The shader stage.
     * @param entryPoint The shader entry point name.
     * @return Shader* The created shader.
     */
    virtual Shader *CreateShader(const std::string &filePath, ShaderStage stage,
                                 const std::string &entryPoint) = 0;
    /**
     * @brief Creates a graphics pipeline.
     *
     * @param shaders The shader stages.
     * @param dynamicInfo The attachment formats.
     * @param settings The fixed-function state.
     * @param extent The initial viewport extent.
     * @param debugName An optional debug name.
     * @return Pipeline* The created pipeline.
     */
    virtual Pipeline *
    CreateGraphicsPipeline(const std::vector<Asset<Shader>> &shaders,
                           const PipelineDynamicInfo &dynamicInfo,
                           const PipelineSettings &settings, uvec2 extent,
                           const std::string &debugName) = 0;
    /**
     * @brief Creates a compute pipeline.
     *
     * @param shader The compute shader.
     * @param debugName An optional debug name.
     * @return ComputePipeline* The created pipeline.
     */
    virtual ComputePipeline *
    CreateComputePipeline(const Asset<Shader> &shader,
                          const std::string &debugName) = 0;
    /**
     * @brief Creates a ray tracing pipeline.
     *
     * @param shaders The ray tracing shaders.
     * @param maxRecursionDepth The maximum ray recursion depth.
     * @param debugName An optional debug name.
     * @return RayTracingPipeline* The created pipeline.
     */
    virtual RayTracingPipeline *
    CreateRayTracingPipeline(const std::vector<Asset<Shader>> &shaders,
                             u32 maxRecursionDepth,
                             const std::string &debugName) = 0;

    /**
     * @brief Creates a descriptor set for a graphics pipeline.
     *
     * @param pipeline The pipeline the set belongs to.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    virtual DescriptorSet *
    CreateDescriptorSet(const Pipeline *pipeline, u32 setIndex, u32 count,
                        u32 maxVariableDescriptorCount) = 0;
    /**
     * @brief Creates a descriptor set for a compute pipeline.
     *
     * @param pipeline The pipeline the set belongs to.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    virtual DescriptorSet *
    CreateDescriptorSet(const ComputePipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) = 0;
    /**
     * @brief Creates a descriptor set for a ray tracing pipeline.
     *
     * @param pipeline The pipeline the set belongs to.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    virtual DescriptorSet *
    CreateDescriptorSet(const RayTracingPipeline *pipeline, u32 setIndex,
                        u32 count, u32 maxVariableDescriptorCount) = 0;

    /**
     * @brief Creates a bottom-level acceleration structure.
     *
     * @param input The geometry input for the structure.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
    virtual BottomLevelAccelerationStructure *
    CreateBLAS(const BLASInput &input) = 0;
    /**
     * @brief Creates a top-level acceleration structure.
     *
     * @param instanceCount The maximum number of instances.
     * @return TopLevelAccelerationStructure* The created TLAS.
     */
    virtual TopLevelAccelerationStructure *CreateTLAS(u32 instanceCount) = 0;

protected:
    /** @brief Constructor for rendered device implementations. */
    IRenderDevice() = default;
};
} // namespace SnowEngine
