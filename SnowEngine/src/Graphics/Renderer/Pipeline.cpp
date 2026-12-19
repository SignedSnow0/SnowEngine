#include "Pipeline.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
Pipeline *Pipeline::CreateDynamic(const std::vector<Asset<Shader>> &shaders,
                                  const PipelineDynamicInfo &dynamicInfo,
                                  const PipelineSettings &settings,
                                  const std::string &debugName) {
    const auto &app = Application::Get();
    return app->GetRenderDevice()->CreateGraphicsPipeline(
        shaders, dynamicInfo, settings, app->GetViewportExtent(), debugName);
}

ComputePipeline *ComputePipeline::Create(const Asset<Shader> &shader,
                                         const std::string &debugName) {
    const auto &app = Application::Get();
    return app->GetRenderDevice()->CreateComputePipeline(shader, debugName);
}

RayTracingPipeline *
RayTracingPipeline::Create(const std::vector<Asset<Shader>> &shaders,
                           u32 maxRecursionDepth,
                           const std::string &debugName) {
    const auto &app = Application::Get();
    return app->GetRenderDevice()->CreateRayTracingPipeline(
        shaders, maxRecursionDepth, debugName);
}
} // namespace SnowEngine
