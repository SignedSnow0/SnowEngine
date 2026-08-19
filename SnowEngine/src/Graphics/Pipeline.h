#pragma once

#include <memory>

#include <glm/glm.hpp>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/CommandBuffer.h"
#include "Graphics/Shader.h"
#include "RHI/VkVertex.hpp"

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

    IVertex *VertexType{new SnowEngine::Vulkan::Vertex()};

    ~Settings() { delete VertexType; }
};

class Pipeline {
public:
    static Pipeline *Create(const std::vector<Asset<Shader>> &shaders,
                            const RenderPass *renderPass,
                            const Settings &settings = Settings());
    virtual ~Pipeline() = default;

    virtual void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const = 0;

    virtual void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const = 0;
    virtual void
    PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                 const std::string &name, const void *data, u32 size) const = 0;

protected:
    Pipeline() = default;
};
} // namespace SnowEngine