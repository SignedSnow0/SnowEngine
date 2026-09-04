#pragma once

#include <memory>

#include <glm/glm.hpp>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
class RenderPass;
class DescriptorSet;

enum class CullMode { None, Front, Back };
enum class FrontFace { Clockwise, CounterClockwise };
enum class DepthTest { None, Less, LessEqual, Greater, GreaterEqual, Equal };
enum class DepthWrite { None, Write };

struct Settings {
    CullMode CullMode{CullMode::Back};
    FrontFace FrontFace{FrontFace::CounterClockwise};
    DepthTest DepthTest{DepthTest::LessEqual};
    DepthWrite DepthWrite{DepthWrite::Write};

    VertexDescription VertexDescription{
        {VertexAttributeType::Float3, VertexAttributeType::Float3,
         VertexAttributeType::Float3, VertexAttributeType::Float2}};
};

class Pipeline {
public:
    static Pipeline *Create(const std::vector<Asset<Shader>> &shaders,
                            const RenderPass *renderPass,
                            const Settings &settings = Settings());
    virtual ~Pipeline() = default;

    virtual void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const = 0;

    virtual void
    DrawMeshTasks(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  uvec3 groupCount) const = 0;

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
    static ComputePipeline *Create(const Asset<Shader> &shader);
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
} // namespace SnowEngine