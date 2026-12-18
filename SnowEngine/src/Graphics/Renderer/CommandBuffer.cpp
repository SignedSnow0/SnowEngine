#include "CommandBuffer.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
CommandBuffer *CommandBuffer::Create(u32 count, const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateCommandBuffer(
        count, debugName);
}
} // namespace SnowEngine
