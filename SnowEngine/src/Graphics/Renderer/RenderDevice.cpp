#include "Graphics/Renderer/RenderDevice.h"

#include "Core/Logger.h"
#include "RHI/VkRenderDevice.h"

namespace SnowEngine {
std::shared_ptr<IRenderDevice> IRenderDevice::Create(GraphicsBackend backend,
                                                     b8 enableValidation) {
    switch (backend) {
    case GraphicsBackend::Vulkan:
        return std::make_shared<Vulkan::VkRenderDevice>(enableValidation);
    }

    LOG_ERROR("Unsupported graphics backend requested.");
    return nullptr;
}
} // namespace SnowEngine
