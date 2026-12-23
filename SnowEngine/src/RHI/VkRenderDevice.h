#pragma once

#include <memory>

#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine::Vulkan {
class VkCore;

/**
 * @brief Vulkan implementation of IRenderDevice backed by VkCore.
 */
class VkRenderDevice : public IRenderDevice {
public:
    /**
     * @brief Creates the Vulkan device and its core objects.
     *
     * @param enableValidation Enables Vulkan validation layers.
     */
    explicit VkRenderDevice(b8 enableValidation = false);
    /** @brief Shuts down the Vulkan device. */
    ~VkRenderDevice() override = default;

    /**
     * @brief Gets the active graphics backend.
     *
     * @return GraphicsBackend Always GraphicsBackend::Vulkan.
     */
    GraphicsBackend GetBackend() const override {
        return GraphicsBackend::Vulkan;
    }
    /**
     * @brief Checks whether the underlying Vulkan device is initialized.
     *
     * @return b8 True if the device is valid.
     */
    b8 IsValid() const override;

    /**
     * @brief Configures the number of frames in flight.
     *
     * @param frameCount The number of frames in flight.
     */
    void SetFrameCount(u32 frameCount) override;
    /**
     * @brief Submits a recorded command buffer for a frame.
     *
     * @param commandBuffer The command buffer to submit.
     * @param frameIndex The frame-in-flight index that was recorded.
     */
    void Submit(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 frameIndex) override;
    /**
     * @brief Blocks until all GPU work has completed.
     */
    void WaitIdle() override;
    /**
     * @brief Enqueues a deferred deletion to run once the frame completes.
     *
     * @param frameIndex The frame-in-flight index that owns the resource.
     * @param fn The deletion callback.
     */
    void EnqueueDeletion(u32 frameIndex, std::function<void()> fn) override;
    /**
     * @brief Executes deferred deletions scheduled for a frame.
     *
     * @param frameIndex The frame-in-flight index to flush.
     */
    void FlushDeletions(u32 frameIndex) override;
    /**
     * @brief Executes all deferred deletions for every frame.
     */
    void FlushAllDeletions() override;

    /**
     * @brief Creates a Vulkan command buffer.
     *
     * @param count The number of frames in flight.
     * @param debugName An optional debug name.
     * @return CommandBuffer* The created command buffer.
     */
    CommandBuffer *CreateCommandBuffer(u32 count,
                                       const std::string &debugName) override;

    /**
     * @brief Creates a host-visible dynamic memory pool.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created pool.
     */
    std::shared_ptr<MemoryPool> CreateDynamicMemoryPool(u64 blockSize) override;
    /**
     * @brief Creates a device-local static memory pool.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created pool.
     */
    std::shared_ptr<MemoryPool> CreateStaticMemoryPool(u64 blockSize) override;
    /**
     * @brief Creates a device-local memory pool tuned for images.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created image pool.
     */
    std::shared_ptr<MemoryPool>
    CreateStaticImageMemoryPool(u64 blockSize) override;
    /**
     * @brief Creates a virtual buffer carved out of a memory pool.
     *
     * @param pool The pool to allocate from.
     * @param capacity The buffer capacity in bytes.
     * @param debugName An optional debug name.
     * @return std::shared_ptr<VirtualBuffer> The created virtual buffer.
     */
    std::shared_ptr<VirtualBuffer>
    CreateVirtualBuffer(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                        const std::string &debugName) override;
    /**
     * @brief Creates an image heap for placed-resource aliasing.
     *
     * @param size The heap size in bytes.
     * @param pool Optional pool to carve from.
     * @param memoryTypeBits Bitmask of allowed memory types.
     * @return std::shared_ptr<ImageHeap> The created heap.
     */
    std::shared_ptr<ImageHeap>
    CreateImageHeap(u64 size, const std::shared_ptr<MemoryPool> &pool,
                    u32 memoryTypeBits) override;

    /**
     * @brief Creates a Vulkan vertex buffer.
     *
     * @param data The vertex data.
     * @param count The number of vertices.
     * @param debugName An optional debug name.
     * @return VertexBuffer* The created buffer.
     */
    VertexBuffer *CreateVertexBuffer(const Vertex *data, u32 count,
                                     const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan index buffer.
     *
     * @param data The index data.
     * @param count The number of indices.
     * @param debugName An optional debug name.
     * @return IndexBuffer* The created buffer.
     */
    IndexBuffer *CreateIndexBuffer(const u32 *data, u32 count,
                                   const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan uniform buffer.
     *
     * @param data Optional initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<UniformBufferImpl> The created buffer.
     */
    std::unique_ptr<UniformBufferImpl>
    CreateUniformBuffer(const void *data, u64 size, MemoryPool *pool,
                        const std::string &debugName) override;
    /**
     * @brief Creates an uninitialized Vulkan storage buffer.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(u32 size, MemoryPool *pool,
                        const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan storage buffer with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    std::unique_ptr<StorageBufferImpl>
    CreateStorageBuffer(const void *data, u32 size, MemoryPool *pool,
                        const std::string &debugName) override;
    /**
     * @brief Creates an uninitialized Vulkan indirect buffer.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(u32 size, MemoryPool *pool,
                         const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan indirect buffer with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    std::unique_ptr<IndirectBufferImpl>
    CreateIndirectBuffer(const void *data, u32 size, MemoryPool *pool,
                         const std::string &debugName) override;

    /**
     * @brief Creates a Vulkan image sampler.
     *
     * @param addressMode The addressing mode.
     * @param filterMode The filtering mode.
     * @param borderColor The border color for ClampToBorder.
     * @param compareOp The depth comparison operation.
     * @return ImageSampler* The created sampler.
     */
    ImageSampler *CreateImageSampler(AddressMode addressMode,
                                     FilterMode filterMode,
                                     BorderColor borderColor,
                                     CompareOp compareOp,
                                     f32 maxAnisotropy = 1.0f) override;
    /**
     * @brief Creates an uninitialized Vulkan image.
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
    Image *CreateImage(u32 width, u32 height, ImageFormat format,
                       ImageLayout layout, u32 layerCount, u32 mipLevels,
                       bool separateViews, u32 sampleCount, ImageUsage usage,
                       const std::shared_ptr<MemoryPool> &memoryPool,
                       const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan image initialized from pixel data.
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
    Image *CreateImage(u32 width, u32 height, ImageFormat format,
                       const void *data, ImageLayout layout, u32 mipLevels,
                       bool separateViews,
                       const std::shared_ptr<MemoryPool> &memoryPool,
                       const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan image without memory bound to it yet.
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
    Image *CreateUnboundImage(u32 width, u32 height, ImageFormat format,
                              ImageLayout layout, u32 layerCount, u32 mipLevels,
                              bool separateViews, u32 sampleCount,
                              ImageUsage usage,
                              const std::string &debugName) override;

    /**
     * @brief Creates a Vulkan shader.
     *
     * @param filePath The shader file path.
     * @param stage The shader stage.
     * @param entryPoint The shader entry point name.
     * @return Shader* The created shader.
     */
    Shader *CreateShader(const std::string &filePath, ShaderStage stage,
                         const std::string &entryPoint) override;
    /**
     * @brief Creates a Vulkan graphics pipeline.
     *
     * @param shaders The shader stages used by the pipeline.
     * @param dynamicInfo The attachment formats.
     * @param settings The fixed-function state.
     * @param extent The initial viewport extent.
     * @param debugName An optional debug name.
     * @return Pipeline* The created pipeline.
     */
    Pipeline *CreateGraphicsPipeline(const std::vector<Asset<Shader>> &shaders,
                                     const PipelineDynamicInfo &dynamicInfo,
                                     const PipelineSettings &settings,
                                     uvec2 extent,
                                     const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan compute pipeline.
     *
     * @param shader The compute shader.
     * @param debugName An optional debug name.
     * @return ComputePipeline* The created pipeline.
     */
    ComputePipeline *
    CreateComputePipeline(const Asset<Shader> &shader,
                          const std::string &debugName) override;
    /**
     * @brief Creates a Vulkan ray tracing pipeline.
     *
     * @param shaders The ray tracing shaders.
     * @param maxRecursionDepth The maximum ray recursion depth.
     * @param debugName An optional debug name.
     * @return RayTracingPipeline* The created pipeline.
     */
    RayTracingPipeline *
    CreateRayTracingPipeline(const std::vector<Asset<Shader>> &shaders,
                             u32 maxRecursionDepth,
                             const std::string &debugName) override;

    /**
     * @brief Creates a Vulkan descriptor set for a graphics pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    DescriptorSet *CreateDescriptorSet(const Pipeline *pipeline, u32 setIndex,
                                       u32 count,
                                       u32 maxVariableDescriptorCount) override;
    /**
     * @brief Creates a Vulkan descriptor set for a compute pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    DescriptorSet *CreateDescriptorSet(const ComputePipeline *pipeline,
                                       u32 setIndex, u32 count,
                                       u32 maxVariableDescriptorCount) override;
    /**
     * @brief Creates a Vulkan descriptor set for a ray tracing pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    DescriptorSet *CreateDescriptorSet(const RayTracingPipeline *pipeline,
                                       u32 setIndex, u32 count,
                                       u32 maxVariableDescriptorCount) override;

    /**
     * @brief Creates a Vulkan bottom-level acceleration structure.
     *
     * @param input The geometry input for the structure.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
    BottomLevelAccelerationStructure *
    CreateBLAS(const BLASInput &input) override;
    /**
     * @brief Creates a Vulkan top-level acceleration structure.
     *
     * @param instanceCount The maximum number of instances.
     * @return TopLevelAccelerationStructure* The created TLAS.
     */
    TopLevelAccelerationStructure *CreateTLAS(u32 instanceCount) override;

    /**
     * @brief Gets the Vulkan core owned by this device.
     *
     * @return const std::shared_ptr<VkCore>& The Vulkan core.
     */
    const std::shared_ptr<VkCore> &GetVkCore() const { return mCore; }

private:
    std::shared_ptr<VkCore> mCore;
};
} // namespace SnowEngine::Vulkan
