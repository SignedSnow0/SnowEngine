#include "Editor.h"

#include <cmath>
#include <cstdlib>
#include <functional>

#include <EntryPoint.h>

#include "Colors.h"
#include "Icons.h"

SnowEngine::Application *SnowEngine::CreateApplication() {
    return new SnowEditor::Editor();
}

namespace SnowEditor {
void DecomposeTransform(const glm::mat4 &m, glm::vec3 &pos, glm::vec3 &eulerDeg,
                        glm::vec3 &scale) {
    pos = glm::vec3(m[3][0], m[3][1], m[3][2]);
    scale.x = glm::length(glm::vec3(m[0][0], m[0][1], m[0][2]));
    scale.y = glm::length(glm::vec3(m[1][0], m[1][1], m[1][2]));
    scale.z = glm::length(glm::vec3(m[2][0], m[2][1], m[2][2]));

    float r00 = m[0][0] / scale.x, r10 = m[1][0] / scale.y,
          r20 = m[2][0] / scale.z;
    float r01 = m[0][1] / scale.x, r11 = m[1][1] / scale.y,
          r21 = m[2][1] / scale.z;
    float r02 = m[0][2] / scale.x, r12 = m[1][2] / scale.y,
          r22 = m[2][2] / scale.z;

    float sy = std::sqrt(r00 * r00 + r10 * r10);
    float x, y, z;
    if (sy > 1e-6f) {
        y = std::atan2(r20, sy);
        x = std::atan2(-r21, r22);
        z = std::atan2(-r10, r00);
    } else {
        y = std::atan2(r20, sy);
        x = std::atan2(r12, r11);
        z = 0.0f;
    }
    eulerDeg = glm::degrees(glm::vec3(x, y, z));
}

void Editor::OnInit() {
    SnowEngine::SceneResizedEvent *sceneResizedEvent =
        new SnowEngine::SceneResizedEvent();

    SnowEditor::GuiLayer *guiLayer = new SnowEditor::GuiLayer(
        GetSurface()->GetColorImages(),
        &GetSurface()->GetFramebufferResizedEvent(), sceneResizedEvent);
    AddLayer(guiLayer);

    SnowEngine::Graphics *graphicsLayer =
        new SnowEngine::Graphics(sceneResizedEvent);
    AddGraphicsLayer(graphicsLayer);

    graphicsLayer->SetCamera(guiLayer->GetEditorCamera());

    mEditorCamera = guiLayer->GetEditorCamera();

    // A project path passed on the command line is opened at startup,
    // e.g. SnowEditor.exe C:\Projects\MyProject.
    if (__argc > 1) {
        std::filesystem::path projectPath(__argv[1]);
        if (std::filesystem::exists(projectPath / ".snow" / "project.yaml")) {
            guiLayer->LoadProjectFrom(projectPath);
        }
    }
}

void Editor::OnShutdown() {}

GuiLayer::GuiLayer(std::vector<std::shared_ptr<SnowEngine::Image>> colorImages,
                   SnowEngine::FramebufferResizedEvent *framebufferResizedEvent,
                   SnowEngine::SceneResizedEvent *sceneResizedEvent)
    : mColorImages(colorImages),
      mFramebufferResizedEvent(framebufferResizedEvent),
      mViewportResizedEvent(sceneResizedEvent) {}

void GuiLayer::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&GuiLayer::OnResize, this, std::placeholders::_1));

    mGui = std::unique_ptr<SnowEngine::Gui>(
        SnowEngine::Gui::Create(SnowEngine::Application::Get()->GetWindow(),
                                SnowEngine::Application::Get()->GetSurface(),
                                SnowEngine::ImageFormat::B8G8R8A8_UNORM));

    mGui->LoadFont(
        "SnowEditor/assets/fonts/Be_Vietnam_Pro/BeVietnamPro-Regular.ttf", true,
        16.0f);

    static const ImWchar glyphRanges[] = {ICON_MIN_CI, ICON_MAX_CI, 0};

    mGui->LoadIconFont("SnowEditor/assets/fonts/codicon/codicon.ttf",
                       glyphRanges, 16.0f);

    ImGuiStyle &style = ImGui::GetStyle();
    style.FrameRounding = 4.0f;
    style.GrabRounding = 2.0f;
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 4.0f;
    style.TabRounding = 0.0f;
    style.ColorButtonPosition = ImGuiDir_Left;
    style.DockingSeparatorSize = 1.0f;

    Colors::SetDarkColorTheme();

    mEditorCamera = std::make_shared<EditorCamera>();
}

void GuiLayer::OnDetach() {
    if (mProject) {
        mProject->Serialize();
    }

    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);

    for (ImTextureID textureId : mSceneTextureIds) {
        mGui->DeregisterSceneImage(textureId);
    }
}

void GuiLayer::LoadProjectFrom(const std::filesystem::path &path) {
    mProject = std::make_unique<Project>(Project::Load(path));

    std::string projectName = path.filename().string();

    std::string title =
        SnowEngine::Application::Get()->GetWindow()->GetTitle();
    title += " | " + projectName;
    SnowEngine::Application::Get()->GetWindow()->SetTitle(title);

    mAssetsPanel.SetRootDirectory(mProject->Path() / "Assets");
}

void GuiLayer::OnUpdate(f32 dt) {}

void GuiLayer::OnRender(f32 dt) {
    u32 imageCount =
        SnowEngine::Application::Get()->GetSurface()->GetImageCount();
    std::shared_ptr<SnowEngine::CommandBuffer> commandBuffer =
        SnowEngine::Application::Get()->GetCommandBuffer();

    auto *image = mColorImages[commandBuffer->GetCurrentFrameIndex()].get();

    image->ChangeLayout(commandBuffer,
                        SnowEngine::ImageLayout::ColorAttachment);

    commandBuffer->BeginRendering({{{image}}}, image->GetExtent());

    mGui->Begin(commandBuffer);

    DrawTitleBar();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

    SnowEngine::Graphics *graphics =
        SnowEngine::Application::Get()->GetGraphicsLayer();
    if (ImGui::Begin("Viewport")) {
        if (ImGui::IsWindowFocused()) {
            std::shared_ptr<SnowEngine::Window> window =
                SnowEngine::Application::Get()->GetWindow();

            if (window->IsKeyPressed(GLFW_KEY_W)) {
                mOperation = ImGuizmo::OPERATION::TRANSLATE;
            } else if (window->IsKeyPressed(GLFW_KEY_E)) {
                mOperation = ImGuizmo::OPERATION::ROTATE;
            } else if (window->IsKeyPressed(GLFW_KEY_R)) {
                mOperation = ImGuizmo::OPERATION::SCALE;
            } else if (window->IsKeyPressed(GLFW_KEY_Q)) {
                mOperation = std::nullopt;
            }
        }

        ImVec2 viewportSize = ImGui::GetContentRegionAvail();
        ImVec2 viewportMinRegion = ImGui::GetCursorScreenPos();
        // Compare truncated integer sizes: the rendergraph works in whole
        // pixels, and comparing raw floats here would rebuild it on
        // sub-pixel fluctuations.
        uvec2 viewportSizeU = uvec2(static_cast<u32>(viewportSize.x),
                                    static_cast<u32>(viewportSize.y));
        uvec2 framebufferSize = graphics->GetFramebufferSize();

        if (viewportSizeU != framebufferSize) {
            mViewportResizedEvent->Invoke(viewportSizeU);

            mSceneTextureIds.resize(imageCount);
            for (u32 i = 0; i < imageCount; i++) {
                mSceneTextureIds[i] =
                    mGui->SetSceneImage(graphics->GetOutputImage(i));
            }

            mEditorCamera->Width = viewportSize.x;
            mEditorCamera->Height = viewportSize.y;
        }

        ImGui::Image(mSceneTextureIds[commandBuffer->GetCurrentFrameIndex()],
                     viewportSize);

        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(viewportMinRegion.x, viewportMinRegion.y,
                          viewportSize.x, viewportSize.y);
        ImGuizmo::Enable(true);

        if (mScenePanel.GetSelectedEntity().has_value() &&
            mOperation.has_value()) {
            SnowEngine::Entity selectedEntity =
                mScenePanel.GetSelectedEntity().value();

            auto &transformComponent =
                selectedEntity.GetComponent<SnowEngine::TransformComponent>();

            mat4 modelMatrix = transformComponent.Model();
            mat4 viewMatrix = mEditorCamera->GetViewMatrix();
            mat4 projectionMatrix = mEditorCamera->GetProjectionMatrix();

            auto mode = ImGuizmo::MODE::WORLD;

            ImGuizmo::Manipulate(
                glm::value_ptr(viewMatrix), glm::value_ptr(projectionMatrix),
                mOperation.value(), mode, glm::value_ptr(modelMatrix));

            if (ImGuizmo::IsUsing()) {
                vec3 translation, rotation, scale;
                DecomposeTransform(modelMatrix, translation, rotation, scale);

                transformComponent.Position = translation;
                transformComponent.Rotation = rotation;
                transformComponent.Scale = scale;

                selectedEntity
                    .NotifyComponentModified<SnowEngine::TransformComponent>();
            }
        }

        if (ImGui::IsWindowFocused() && !ImGuizmo::IsUsing() &&
            !ImGuizmo::IsOver()) {
            mEditorCamera->Update(dt);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);

    mScenePanel.Render();
    mInspectorPanel.Render(mScenePanel.GetSelectedEntity());
    mAssetsPanel.Render();
    mSettingsPanel.Render();
    mPerformancePanel.Render();

    mGui->End(commandBuffer);
    commandBuffer->EndRendering();

    image->ChangeLayout(commandBuffer, SnowEngine::ImageLayout::Present);
}

void GuiLayer::OnResize(const SnowEngine::Surface *surface) {
    SnowEngine::Application::Get()->WaitGpuIdle();

    mColorImages = surface->GetColorImages();
}

void GuiLayer::DrawTitleBar() {
    f32 titlebarHeight = 32.0f;
    std::shared_ptr<SnowEngine::Window> window =
        SnowEngine::Application::Get()->GetWindow();

    ImGuiViewport *viewport = ImGui::GetMainViewport();

    // Header
    {
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, titlebarHeight));

        ImGuiWindowFlags titlebarFlags =
            ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        ImGui::Begin("Header", nullptr, titlebarFlags);

        // Context menu
        {
            ImVec2 textSize = ImGui::CalcTextSize("File");
            if (ImGui::Selectable("File", false,
                                  ImGuiSelectableFlags_DontClosePopups,
                                  textSize)) {
                ImGui::OpenPopup("FilesDropdownMenu");
            }

            if (ImGui::BeginPopup("FilesDropdownMenu")) {

                if (ImGui::Selectable("New Project")) {
                    std::string projectPath;
                    if (SnowEngine::OpenFolderDialog(projectPath)) {
                        std::string projectName =
                            std::filesystem::path(projectPath)
                                .filename()
                                .string();

                        mProject = std::make_unique<Project>(
                            Project::Create(projectPath, projectName));

                        SnowEngine::Application::Get()->SetActiveScene(
                            mProject->AddScene());

                        std::string title = SnowEngine::Application::Get()
                                                ->GetWindow()
                                                ->GetTitle();
                        title += " | " + mProject->Name();
                        SnowEngine::Application::Get()->GetWindow()->SetTitle(
                            title);

                        mAssetsPanel.SetRootDirectory(mProject->Path() /
                                                      "Assets");
                    }
                }

                if (ImGui::Selectable("Load Project")) {
                    std::string projectPath;
                    if (SnowEngine::OpenFolderDialog(projectPath)) {
                        LoadProjectFrom(projectPath);
                    }
                }

                if (ImGui::Selectable("Save Project", false,
                                      mProject
                                          ? ImGuiSelectableFlags_None
                                          : ImGuiSelectableFlags_Disabled)) {
                    mProject->Serialize();
                }

                ImGui::EndPopup();
            }

            ImGui::SameLine();

            textSize = ImGui::CalcTextSize("Asset");
            if (ImGui::Selectable("Asset", false,
                                  ImGuiSelectableFlags_DontClosePopups,
                                  textSize)) {
                ImGui::OpenPopup("AssetsDropdownMenu");
            }

            if (ImGui::BeginPopup("AssetsDropdownMenu")) {
                if (ImGui::Selectable("Import Asset", false,
                                      mProject
                                          ? ImGuiSelectableFlags_None
                                          : ImGuiSelectableFlags_Disabled)) {
                    std::string assetPath;
                    if (SnowEngine::OpenFolderDialog(assetPath)) {
                        mProject->ImportAsset(assetPath);
                    }
                }

                ImGui::EndPopup();
            }

            ImGui::SameLine();
        }

        // Title
        {
            ImVec2 textPos = ImGui::GetCursorScreenPos();
            ImVec2 availSize = ImGui::GetContentRegionAvail();

            const std::string text = window->GetTitle();
            ImVec2 textSize = ImGui::CalcTextSize(text.c_str());

            f32 offsetX = (availSize.x - textSize.x) * 0.5f;
            f32 offsetY = (availSize.y - textSize.y) * 0.5f;

            ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPos().x + offsetX,
                                       ImGui::GetCursorPos().y + offsetY));

            ImGui::Text("%s", text.c_str());
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            ImGui::IsWindowHovered()) {
            ImVec2 mousePos = ImGui::GetMousePos();
            ImVec2 windowPos(static_cast<f32>(window->GetPos().x),
                             static_cast<f32>(window->GetPos().y));

            mDraggingTitleBar = true;
            mTitleBarDragOffset =
                ImVec2(mousePos.x - windowPos.x, mousePos.y - windowPos.y);

            if (window->IsMaximized()) {
                window->SetMaximized(false);
            }
        }

        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            mDraggingTitleBar = false;
        }

        if (mDraggingTitleBar && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            ImVec2 mousePos = ImGui::GetMousePos();
            window->SetPos(
                static_cast<i32>(mousePos.x - mTitleBarDragOffset.x),
                static_cast<i32>(mousePos.y - mTitleBarDragOffset.y));
        }

        // Control buttons
        {
            f32 buttonWidth = 40.0f;
            f32 buttonHeight = ImGui::GetWindowHeight();

            ImGui::SameLine(viewport->Size.x - (buttonWidth * 3));

            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Button,
                                  ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

            ImGui::SetCursorPosY(0.0f);
            if (ImGui::Button(ICON_CI_CHROME_MINIMIZE,
                              ImVec2(buttonWidth, buttonHeight))) {
                window->Minimize();
            }

            ImGui::SameLine();

            ImGui::SetCursorPosY(0.0f);
            if (ImGui::Button(window->IsMaximized() ? ICON_CI_CHROME_RESTORE
                                                    : ICON_CI_CHROME_MAXIMIZE,
                              ImVec2(buttonWidth, buttonHeight))) {
                window->SetMaximized(!window->IsMaximized());
            }

            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::Red);

            ImGui::SetCursorPosY(0.0f);
            if (ImGui::Button(ICON_CI_CHROME_CLOSE,
                              ImVec2(buttonWidth, buttonHeight))) {
                window->SetShouldClose(true);
            }

            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(2);
        }

        ImGui::PopStyleVar(3);

        ImGui::End();
    }

    DrawBorder(viewport);

    // Body
    {
        ImGui::SetNextWindowPos(
            ImVec2(viewport->Pos.x, viewport->Pos.y + titlebarHeight));
        ImGui::SetNextWindowSize(
            ImVec2(viewport->Size.x, viewport->Size.y - titlebarHeight));
        ImGui::SetNextWindowViewport(viewport->ID);

        ImGuiWindowFlags windowFlags =
            ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        ImGui::Begin("BodyWindow", nullptr, windowFlags);

        ImGui::PopStyleVar(3);

        ImGui::DockSpace(ImGui::GetID("BodyDockSpace"), ImVec2(0.0f, 0.0f),
                         ImGuiDockNodeFlags_None);

        ImGui::End();
    }
}

void GuiLayer::DrawBorder(ImGuiViewport *viewport) {
    std::shared_ptr<SnowEngine::Window> window =
        SnowEngine::Application::Get()->GetWindow();
    if (window->IsMaximized()) {
        return;
    }

    ImDrawList *drawList = ImGui::GetForegroundDrawList(viewport);
    ImVec2 min = viewport->Pos;
    ImVec2 max(viewport->Pos.x + viewport->Size.x,
               viewport->Pos.y + viewport->Size.y);

    drawList->AddRect(min, max, ImGui::GetColorU32(Colors::Foreground4), 0.0f,
                      0, 1.0f);
}
} // namespace SnowEditor