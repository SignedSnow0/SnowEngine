#include "DescriptorSet.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
DescriptorSet *DescriptorSet::Create(const Pipeline *pipeline, u32 setIndex,
                                     u32 count,
                                     u32 maxVariableDescriptorCount) {
    return Application::Get()->GetRenderDevice()->CreateDescriptorSet(
        pipeline, setIndex, count, maxVariableDescriptorCount);
}

DescriptorSet *DescriptorSet::Create(const ComputePipeline *pipeline,
                                     u32 setIndex, u32 count,
                                     u32 maxVariableDescriptorCount) {
    return Application::Get()->GetRenderDevice()->CreateDescriptorSet(
        pipeline, setIndex, count, maxVariableDescriptorCount);
}

DescriptorSet *DescriptorSet::Create(const RayTracingPipeline *pipeline,
                                     u32 setIndex, u32 count,
                                     u32 maxVariableDescriptorCount) {
    return Application::Get()->GetRenderDevice()->CreateDescriptorSet(
        pipeline, setIndex, count, maxVariableDescriptorCount);
}
} // namespace SnowEngine
