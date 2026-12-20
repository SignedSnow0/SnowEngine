#include "Graphics/Renderer/AccelerationStructure.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
BottomLevelAccelerationStructure *
BottomLevelAccelerationStructure::Create(const BLASInput &input) {
    return Application::Get()->GetRenderDevice()->CreateBLAS(input);
}

TopLevelAccelerationStructure *
TopLevelAccelerationStructure::Create(u32 instanceCount) {
    return Application::Get()->GetRenderDevice()->CreateTLAS(instanceCount);
}
} // namespace SnowEngine
