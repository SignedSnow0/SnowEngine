#pragma once

#include <memory>
#include <string>

#include <imgui.h>

#include "Core/Window.h"
#include "Graphics/CommandBuffer.h"
#include "Graphics/Framebuffer.h"
#include "Graphics/RenderPass.h"

namespace SnowEngine {
class Gui {
public:
    static Gui *Create(std::shared_ptr<Window> window,
                       std::shared_ptr<RenderPass> renderPass);
    virtual ~Gui() = default;

    virtual void
    Begin(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;

    virtual ImTextureID
    SetSceneFramebuffer(const std::shared_ptr<Framebuffer> &framebuffer) = 0;
    virtual void DeregisterSceneFramebuffer(ImTextureID textureId) = 0;

    virtual ImFont *LoadFont(const std::string &fontPath,
                             bool isDefault = false, float size = 16.0f) = 0;

    virtual void LoadIconFont(const std::string &fontPath,
                              const ImWchar *glyphRanges,
                              float size = 16.0f) = 0;

protected:
    Gui() = default;
};
} // namespace SnowEngine