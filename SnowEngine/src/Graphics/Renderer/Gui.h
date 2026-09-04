#pragma once

#include <memory>
#include <string>

#include <imgui.h>

#include "Core/Types.h"
#include "Core/Window.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Surface.h"

#include <ImGuizmo.h>

namespace SnowEngine {
class Gui {
public:
    static Gui *Create(std::shared_ptr<Window> window,
                       std::shared_ptr<Surface> surface,
                       std::shared_ptr<RenderPass> renderPass);
    virtual ~Gui() = default;

    virtual void
    Begin(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;

    virtual ImTextureID SetSceneImage(const std::shared_ptr<Image> &image) = 0;
    virtual void DeregisterSceneImage(ImTextureID textureId) = 0;

    virtual ImFont *LoadFont(const std::string &fontPath, b8 isDefault = false,
                             f32 size = 16.0f) = 0;

    virtual void LoadIconFont(const std::string &fontPath,
                              const ImWchar *glyphRanges, f32 size = 16.0f) = 0;

protected:
    Gui() = default;
};
} // namespace SnowEngine