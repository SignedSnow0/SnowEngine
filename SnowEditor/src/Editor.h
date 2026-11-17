#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <SnowEngine.h>

#include <ImGuizmo.h>

#include "AssetsPanel.h"
#include "EditorCamera.hpp"
#include "InspectorPanel.h"
#include "PerformancePanel.h"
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
        settings.WindowFullscreen = true;

        settings.WindowColorSpace = SnowEngine::ColorSpace::Linear;

        settings.UseDepth = false;

        return settings;
    }

    const std::shared_ptr<EditorCamera> &GetEditorCamera() const {
        return mEditorCamera;
    }

private:
    std::shared_ptr<EditorCamera> mEditorCamera;
};

class GuiLayer : public SnowEngine::ILayer {
public:
    GuiLayer(std::vector<std::shared_ptr<SnowEngine::Image>> colorImages,
             SnowEngine::FramebufferResizedEvent *framebufferResizedEvent,
             SnowEngine::SceneResizedEvent *sceneResizedEvent);

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(f32 dt) override;
    virtual void OnRender(f32 dt) override;

    const std::shared_ptr<EditorCamera> &GetEditorCamera() const {
        return mEditorCamera;
    }

    /** Loads the project at @param path and makes it the active scene. */
    void LoadProjectFrom(const std::filesystem::path &path);

private:
    void DrawBorder(ImGuiViewport *viewport);

    void OnResize(const SnowEngine::Surface *surface);

    void DrawTitleBar();

    std::unique_ptr<SnowEngine::Gui> mGui;
    std::vector<std::shared_ptr<SnowEngine::Image>> mColorImages;
    SnowEngine::FramebufferResizedEvent *mFramebufferResizedEvent;
    u32 mSubscriptionId;

    std::vector<ImTextureID> mSceneTextureIds;

    SnowEngine::SceneResizedEvent *mViewportResizedEvent;
    b8 mDraggingTitleBar{false};
    ImVec2 mTitleBarDragOffset{0.0f, 0.0f};

    ScenePanel mScenePanel;
    InspectorPanel mInspectorPanel;
    AssetsPanel mAssetsPanel;
    SettingsPanel mSettingsPanel;
    PerformancePanel mPerformancePanel;

    std::unique_ptr<Project> mProject;

    std::shared_ptr<EditorCamera> mEditorCamera;

    std::optional<ImGuizmo::OPERATION> mOperation;
};
} // namespace SnowEditor