#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <SnowEngine.h>

#include "AssetsPanel.h"
#include "Project.h"
#include "ScenePanel.h"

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
    GuiLayer(std::shared_ptr<SnowEngine::VkRenderPass> renderPass,
             const std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>>
                 &framebuffers,
             SnowEngine::FramebufferResizedEvent *framebufferResizedEvent);

    std::shared_ptr<SnowEngine::VkRenderPass> RenderPass() const {
        return mSceneRenderPass;
    }
    std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>>
    Framebuffers() const {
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

    void OnResize(const std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>>
                      &framebuffers);

    void ResizeViewport(const ImVec2 &size);
    void DrawTitleBar();

    std::unique_ptr<SnowEngine::VkGui> mGui;
    std::shared_ptr<SnowEngine::VkRenderPass> mRenderPass;
    std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>> mFramebuffers;
    SnowEngine::FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mSubscriptionId;

    std::shared_ptr<SnowEngine::VkRenderPass> mSceneRenderPass;
    std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>> mSceneFramebuffers;

    std::unique_ptr<SnowEngine::VkGraphicsPipeline> mScenePipeline;

    std::vector<ImTextureID> mSceneTextureIds;

    SnowEngine::FramebufferResizedEvent mViewportResizedEvent;
    bool mDraggingTitleBar{false};
    ImVec2 mTitleBarDragOffset{0.0f, 0.0f};

    ScenePanel mScenePanel;
    AssetsPanel mAssetsPanel;

    std::unique_ptr<Project> mProject;

    struct EditorCamera {
        glm::vec3 Target = glm::vec3(0.0f);
        float Distance = 5.0f;
        float Yaw = -90.0f;
        float Pitch = 0.0f;

        float OrbitSensitivity = 0.3f;
        float PanSensitivity = 0.005f;
        float ZoomSensitivity = 0.1f;

        float Fov = 45.0f;
        float Width = 800.0f;
        float Height = 600.0f;

        glm::vec3 Position() const {
            glm::vec3 pos;
            float radYaw = glm::radians(Yaw);
            float radPitch = glm::radians(Pitch);

            pos.x = Target.x + Distance * cos(radPitch) * cos(radYaw);
            pos.y = Target.y + Distance * sin(radPitch);
            pos.z = Target.z + Distance * cos(radPitch) * sin(radYaw);

            return pos;
        }

        glm::mat4 ViewMatrix() const {
            return glm::lookAt(Position(), Target, glm::vec3(0.0f, 1.0f, 0.0f));
        }
        glm::mat4 ProjectionMatrix() const {
            glm::mat4 proj = glm::perspective(glm::radians(Fov), Width / Height,
                                              0.1f, 100.0f);
            proj[1][1] *= -1;

            return proj;
        }

        void Update() {
            std::shared_ptr<SnowEngine::Window> window =
                SnowEngine::Application::Get()->GetWindow();

            if (window->IsKeyPressed(GLFW_KEY_LEFT_CONTROL) &&
                window->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)) {
                float deltaY = window->MouseDeltaY();
                Distance += deltaY * ZoomSensitivity;
                if (Distance < 0.1f)
                    Distance = 0.1f;
            } else if (window->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)) {
                float deltaX = window->MouseDeltaX();
                float deltaY = window->MouseDeltaY();

                if (window->IsKeyPressed(GLFW_KEY_LEFT_SHIFT) ||
                    window->IsKeyPressed(GLFW_KEY_RIGHT_SHIFT)) {
                    glm::vec3 right = glm::normalize(
                        glm::cross(glm::normalize(Target - Position()),
                                   glm::vec3(0.0f, 1.0f, 0.0f)));
                    glm::vec3 up =
                        glm::normalize(glm::cross(right, Target - Position()));

                    Target -= right * deltaX * PanSensitivity * Distance;
                    Target -= up * deltaY * PanSensitivity * Distance;
                } else {
                    Yaw += deltaX * OrbitSensitivity;
                    Pitch += deltaY * OrbitSensitivity;

                    if (Pitch > 89.0f)
                        Pitch = 89.0f;
                    if (Pitch < -89.0f)
                        Pitch = -89.0f;
                }
            }

            if (window->MouseScrollY() != 0.0f) {
                Distance -= window->MouseScrollY() * ZoomSensitivity;
                if (Distance < 0.1f)
                    Distance = 0.1f;
            }
        }
    } mEditorCamera;
};
} // namespace SnowEditor