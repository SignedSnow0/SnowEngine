#pragma once

#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class RenderPass;
class DescriptorSet;
class Shader;
class CommandBuffer;

class Pipeline {
public:
    static Pipeline *
    Create(const std::vector<Asset<Shader>> &shaders,
           const RenderPass *renderPass,
           const PipelineSettings &settings = PipelineSettings(),
           const std::string &debugName = "");
    static Pipeline *
    CreateDynamic(const std::vector<Asset<Shader>> &shaders,
                  const PipelineDynamicInfo &dynamicInfo,
                  const PipelineSettings &settings = PipelineSettings(),
                  const std::string &debugName = "");
    virtual ~Pipeline() = default;

    virtual void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const = 0;

    virtual void
    BindDescriptorSet(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::shared_ptr<DescriptorSet> &descriptorSet,
                      u32 frameIndex) const = 0;
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

protected:
    Pipeline() = default;
};

class ComputePipeline {
public:
    static ComputePipeline *Create(const Asset<Shader> &shader,
                                   const std::string &debugName = "");
    virtual ~ComputePipeline() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const = 0;
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

    virtual void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          uvec3 groupCount) const = 0;
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  uvec2 groupCount) const {
        Dispatch(commandBuffer, uvec3(groupCount, 1));
    }
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  u32 groupCount) const {
        Dispatch(commandBuffer, uvec3(groupCount, 1, 1));
    }

protected:
    ComputePipeline() = default;
};

class RayTracingPipeline {
public:
    static RayTracingPipeline *Create(const std::vector<Asset<Shader>> &shaders,
                                      u32 maxRecursionDepth = 1,
                                      const std::string &debugName = "");
    virtual ~RayTracingPipeline() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const = 0;
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

    virtual void TraceRays(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           u32 width, u32 height, u32 depth) const = 0;

protected:
    RayTracingPipeline() = default;
};
} // namespace SnowEngine