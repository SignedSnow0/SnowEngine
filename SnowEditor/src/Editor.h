#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <SnowEngine.h>

#include "AssetsPanel.h"
#include "EditorCamera.hpp"
#include "Project.h"
#include "ScenePanel.h"
#include "SettingsPanel.h"

namespace SnowEditor {
class Editor : public SnowEngine::Application {
public:
    virtual void OnInit() override;
    virtual void OnShutdown() override;

    virtual SnowEngine::ApplicationSettings CreateSettings() override {
        SnowEngine::ApplicationSettings settings =
            SnowEngine::Application::CreateSettings();

        settings.WindowTitle = "SnowEditor";
        settings.WindowDecorated = false;
        settings.WindowWidth = 1920;
        settings.WindowHeight = 1080;

        settings.WindowColorSpace = SnowEngine::ColorSpace::Linear;

        settings.UseDepth = false;

        return settings;
    }
};

class GuiLayer : public SnowEngine::ILayer {
public:
    GuiLayer(std::shared_ptr<SnowEngine::RenderPass> renderPass,
             const std::vector<std::shared_ptr<SnowEngine::Framebuffer>>
                 &framebuffers,
             SnowEngine::FramebufferResizedEvent *framebufferResizedEvent);

    std::shared_ptr<SnowEngine::RenderPass> RenderPass() const {
        return mSceneRenderPass;
    }
    std::vector<std::shared_ptr<SnowEngine::Framebuffer>> Framebuffers() const {
        return mSceneFramebuffers;
    }
    SnowEngine::FramebufferResizedEvent &ViewportResized() {
        return mViewportResizedEvent;
    }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    void CreateSceneResources(uint32_t width, uint32_t height);
    void CreateGuiResources();
    void SetColorTheme();
    void DrawBorder(ImGuiViewport *viewport);

    void OnResize(const std::vector<std::shared_ptr<SnowEngine::Framebuffer>>
                      &framebuffers);

    void ResizeViewport(const ImVec2 &size);
    void DrawTitleBar();

    std::unique_ptr<SnowEngine::Gui> mGui;
    std::shared_ptr<SnowEngine::RenderPass> mRenderPass;
    std::vector<std::shared_ptr<SnowEngine::Framebuffer>> mFramebuffers;
    SnowEngine::FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mSubscriptionId;

    std::shared_ptr<SnowEngine::RenderPass> mSceneRenderPass;
    std::vector<std::shared_ptr<SnowEngine::Framebuffer>> mSceneFramebuffers;

    std::vector<ImTextureID> mSceneTextureIds;

    SnowEngine::FramebufferResizedEvent mViewportResizedEvent;
    bool mDraggingTitleBar{false};
    ImVec2 mTitleBarDragOffset{0.0f, 0.0f};

    ScenePanel mScenePanel;
    AssetsPanel mAssetsPanel;
    SettingsPanel mSettingsPanel;

    std::unique_ptr<Project> mProject;

    EditorCamera mEditorCamera;
};
} // namespace SnowEditor