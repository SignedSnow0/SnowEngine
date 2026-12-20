#pragma once

#include <memory>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class DescriptorSet;
class Shader;
class CommandBuffer;

/**
 * @brief Backend-agnostic graphics pipeline.
 */
class Pipeline {
public:
    /**
     * @brief Creates a graphics pipeline for the active backend.
     *
     * @param shaders The shader stages used by the pipeline.
     * @param dynamicInfo The attachment formats used by the pipeline.
     * @param settings The fixed-function pipeline state.
     * @param debugName An optional debug name.
     * @return Pipeline* The created pipeline.
     */
    static Pipeline *
    CreateDynamic(const std::vector<Asset<Shader>> &shaders,
                  const PipelineDynamicInfo &dynamicInfo,
                  const PipelineSettings &settings = PipelineSettings(),
                  const std::string &debugName = "");
    /** @brief Releases the pipeline. */
    virtual ~Pipeline() = default;

    /**
     * @brief Binds the pipeline for rendering.
     *
     * @param commandBuffer The command buffer to record into.
     * @param extent The viewport extent.
     * @param offset The viewport offset.
     */
    virtual void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const = 0;

    /**
     * @brief Binds a descriptor set to the pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void
    BindDescriptorSet(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::shared_ptr<DescriptorSet> &descriptorSet,
                      u32 frameIndex) const = 0;
    /**
     * @brief Pushes a push constant value to the pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    virtual b8 HasDescriptorSet(u32 setIndex) const = 0;

protected:
    /** @brief Constructor for derived pipeline implementations. */
    Pipeline() = default;
};

/**
 * @brief Backend-agnostic compute pipeline.
 */
class ComputePipeline {
public:
    /**
     * @brief Creates a compute pipeline for the active backend.
     *
     * @param shader The compute shader.
     * @param debugName An optional debug name.
     * @return ComputePipeline* The created pipeline.
     */
    static ComputePipeline *Create(const Asset<Shader> &shader,
                                   const std::string &debugName = "");
    /** @brief Releases the compute pipeline. */
    virtual ~ComputePipeline() = default;

    /**
     * @brief Binds the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     */
    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    /**
     * @brief Binds a descriptor set to the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     */
    virtual void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const = 0;
    /**
     * @brief Pushes a push constant value to the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    virtual b8 HasDescriptorSet(u32 setIndex) const = 0;

    /**
     * @brief Records a compute dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param groupCount The number of thread groups along each axis.
     */
    virtual void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          uvec3 groupCount) const = 0;
    /**
     * @brief Records a compute dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param groupCount The number of thread groups along X and Y (Z = 1).
     */
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  uvec2 groupCount) const {
        Dispatch(commandBuffer, uvec3(groupCount, 1));
    }
    /**
     * @brief Records a compute dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param groupCount The number of thread groups along X (Y = Z = 1).
     */
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  u32 groupCount) const {
        Dispatch(commandBuffer, uvec3(groupCount, 1, 1));
    }

protected:
    /** @brief Constructor for derived compute pipeline implementations. */
    ComputePipeline() = default;
};

/**
 * @brief Backend-agnostic ray tracing pipeline.
 */
class RayTracingPipeline {
public:
    /**
     * @brief Creates a ray tracing pipeline for the active backend.
     *
     * @param shaders The ray tracing shaders.
     * @param maxRecursionDepth The maximum ray recursion depth.
     * @param debugName An optional debug name.
     * @return RayTracingPipeline* The created pipeline.
     */
    static RayTracingPipeline *Create(const std::vector<Asset<Shader>> &shaders,
                                      u32 maxRecursionDepth = 1,
                                      const std::string &debugName = "");
    /** @brief Releases the ray tracing pipeline. */
    virtual ~RayTracingPipeline() = default;

    /**
     * @brief Binds the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     */
    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    /**
     * @brief Binds a descriptor set to the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     */
    virtual void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const = 0;
    /**
     * @brief Pushes a push constant value to the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    virtual b8 HasDescriptorSet(u32 setIndex) const = 0;

    /**
     * @brief Records a ray tracing dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param width The dispatch width in pixels.
     * @param height The dispatch height in pixels.
     * @param depth The dispatch depth.
     */
    virtual void TraceRays(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           u32 width, u32 height, u32 depth) const = 0;

protected:
    /** @brief Constructor for derived ray tracing pipeline implementations. */
    RayTracingPipeline() = default;
};
} // namespace SnowEngine
