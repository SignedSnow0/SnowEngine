#include "Editor.h"

#include <functional>

#include <EntryPoint.h>

#include "Colors.h"
#include "Icons.h"

SnowEngine::Application *SnowEngine::CreateApplication() {
    return new SnowEditor::Editor();
}

namespace SnowEditor {
void Editor::OnInit() {
    SnowEditor::GuiLayer *guiLayer =
        std::make_unique<SnowEditor::GuiLayer>(RenderPass(), Framebuffers(),
                                               &Surface()->FramebufferResized())
            .release();
    AddLayer(guiLayer);

    std::vector<SnowEngine::VkShader *> shaders;
    shaders.push_back(new SnowEngine::VkShader(
        SnowEngine::Application::Get()->GraphicsCore(),
        "SnowEngine/assets/shaders/default.vert", VK_SHADER_STAGE_VERTEX_BIT));
    shaders.push_back(
        new SnowEngine::VkShader(SnowEngine::Application::Get()->GraphicsCore(),
                                 "SnowEngine/assets/shaders/default.frag",
                                 VK_SHADER_STAGE_FRAGMENT_BIT));

    SnowEngine::Graphics *graphicsLayer = new SnowEngine::Graphics(
        guiLayer->RenderPass(), shaders, guiLayer->Framebuffers(),
        &guiLayer->ViewportResized());

    AddGraphicsLayer(graphicsLayer);

    delete shaders[0];
    delete shaders[1];
}

void Editor::OnShutdown() {}

GuiLayer::GuiLayer(
    std::shared_ptr<SnowEngine::VkRenderPass> renderPass,
    const std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>> &framebuffers,
    SnowEngine::FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void GuiLayer::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&GuiLayer::OnResize, this, std::placeholders::_1));

    CreateSceneResources(1920, 1080);
    CreateGuiResources();

    mGui->LoadFont(
        "SnowEditor/assets/fonts/Be_Vietnam_Pro/BeVietnamPro-Regular.ttf", true,
        16.0f);

    static const ImWchar glyphRanges[] = {ICON_MIN_CI, ICON_MAX_CI, 0};

    mGui->LoadIconFont("SnowEditor/assets/fonts/codicon/codicon.ttf",
                       glyphRanges, 16.0f);

    SetColorTheme();
}

void GuiLayer::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);

    for (ImTextureID textureId : mSceneTextureIds) {
        mGui->DeregisterSceneFramebuffer(textureId);
    }
}

void GuiLayer::OnUpdate(float dt) {}

void GuiLayer::OnRender() {
    std::shared_ptr<SnowEngine::VkCommandBuffer> commandBuffer =
        SnowEngine::Application::Get()->CommandBuffer();

    commandBuffer->BeginRenderPass(
        mRenderPass.get(),
        mFramebuffers[commandBuffer->CurrentCommandBufferIndex()].get(),
        {{0.1f, 0.1f, 0.1f, 1.0f}});

    mGui->Begin(commandBuffer);

    DrawTitleBar();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

    if (ImGui::Begin("Viewport")) {
        ImVec2 viewportSize = ImGui::GetContentRegionAvail();
        ImVec2 frambufferSize =
            ImVec2(static_cast<float>(mSceneFramebuffers[0]->Extent().width),
                   static_cast<float>(mSceneFramebuffers[0]->Extent().height));

        if (viewportSize.x != frambufferSize.x ||
            viewportSize.y != frambufferSize.y) {
            ResizeViewport(viewportSize);

            mEditorCamera.Width = viewportSize.x;
            mEditorCamera.Height = viewportSize.y;
        }

        if (ImGui::IsWindowFocused()) {
            mEditorCamera.Update();
        }

        SnowEngine::Application::Get()->GraphicsLayer()->SetCameraData(
            {mEditorCamera.ViewMatrix(), mEditorCamera.ProjectionMatrix()});

        ImGui::Image(
            mSceneTextureIds[commandBuffer->CurrentCommandBufferIndex()],
            viewportSize);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);

    mScenePanel.Render();
    mAssetsPanel.Render();

    mGui->End(commandBuffer);
    commandBuffer->EndRenderPass();
}

void GuiLayer::CreateGuiResources() {
    uint32_t imageCount =
        SnowEngine::Application::Get()->Surface()->ImageCount();
    std::shared_ptr<SnowEngine::VkCore> core =
        SnowEngine::Application::Get()->GraphicsCore();

    mGui = std::make_unique<SnowEngine::VkGui>(
        core, SnowEngine::Application::Get()->GetWindow(), mRenderPass);

    mSceneTextureIds.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneTextureIds[i] = mGui->SetSceneFramebuffer(mSceneFramebuffers[i]);
    }
}

void GuiLayer::SetColorTheme() {
    ImGuiStyle &style = ImGui::GetStyle();
    ImVec4 *colors = style.Colors;

    style.FrameRounding = 4.0f;
    style.GrabRounding = 2.0f;

    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 4.0f;

    style.TabRounding = 0.0f;

    style.ColorButtonPosition = ImGuiDir_Left;

    style.DockingSeparatorSize = 1.0f;

    colors[ImGuiCol_Text] = Colors::Text;
    colors[ImGuiCol_TextDisabled] = Colors::TextDisabled;
    colors[ImGuiCol_PopupBg] = Colors::Background1; // TODO: 240 alpha
    colors[ImGuiCol_Border] = Colors::Foreground4;
    colors[ImGuiCol_FrameBg] = Colors::Background3;
    colors[ImGuiCol_FrameBgHovered] = Colors::Background4;
    colors[ImGuiCol_FrameBgActive] = Colors::Background5;
    colors[ImGuiCol_TitleBg] = Colors::Background1;
    colors[ImGuiCol_TitleBgActive] = Colors::Background3;
    colors[ImGuiCol_TitleBgCollapsed] = Colors::Background1;
    colors[ImGuiCol_ScrollbarBg] = Colors::Transparent;
    colors[ImGuiCol_ScrollbarGrab] = Colors::Background3;
    colors[ImGuiCol_ScrollbarGrabHovered] = Colors::Background4;
    colors[ImGuiCol_ScrollbarGrabActive] = Colors::Background5;
    colors[ImGuiCol_CheckMark] = Colors::Foreground4;
    colors[ImGuiCol_CheckboxSelectedBg] = Colors::Background3;
    colors[ImGuiCol_SliderGrab] = Colors::Background5;
    colors[ImGuiCol_SliderGrabActive] = Colors::Background4;
    colors[ImGuiCol_Button] = Colors::Background3;
    colors[ImGuiCol_ButtonHovered] = Colors::Background4;
    colors[ImGuiCol_ButtonActive] = Colors::Background5;
    colors[ImGuiCol_Header] = Colors::Background2;
    colors[ImGuiCol_HeaderHovered] = Colors::Background3;
    colors[ImGuiCol_HeaderActive] = Colors::Background4;
    colors[ImGuiCol_ResizeGrip] = Colors::Transparent;
    colors[ImGuiCol_ResizeGripHovered] = Colors::Transparent;
    colors[ImGuiCol_ResizeGripActive] = Colors::Transparent;
    colors[ImGuiCol_InputTextCursor] = Colors::Text;
    colors[ImGuiCol_TabHovered] = Colors::Background4;
    colors[ImGuiCol_Tab] = Colors::Background2;
    colors[ImGuiCol_TabSelected] = Colors::Background3;
    colors[ImGuiCol_TabSelectedOverline] = Colors::Background4;
}

void GuiLayer::CreateSceneResources(uint32_t width, uint32_t height) {
    uint32_t imageCount =
        SnowEngine::Application::Get()->Surface()->ImageCount();
    std::shared_ptr<SnowEngine::VkCore> core =
        SnowEngine::Application::Get()->GraphicsCore();

    std::vector<std::unique_ptr<SnowEngine::VkImage>> mSceneImages(imageCount);
    std::vector<std::unique_ptr<SnowEngine::VkImage>> mSceneDepthImages(
        imageCount);
    mSceneFramebuffers.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneImages[i] = std::make_unique<SnowEngine::VkImage>(
            core, width, height, VK_FORMAT_R8G8B8A8_SRGB,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        mSceneDepthImages[i] = std::make_unique<SnowEngine::VkImage>(
            core, width, height, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    if (!mSceneRenderPass) {
        mSceneRenderPass = std::make_shared<SnowEngine::VkRenderPass>(
            core, mSceneImages[0].get(), mSceneDepthImages[0].get());
    }

    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneFramebuffers[i] = std::make_shared<SnowEngine::VkFramebuffer>(
            core, mSceneRenderPass, std::move(mSceneImages[i]),
            std::move(mSceneDepthImages[i]));
    }
}

void GuiLayer::OnResize(
    const std::vector<std::shared_ptr<SnowEngine::VkFramebuffer>>
        &framebuffers) {
    mFramebuffers = framebuffers;
}

void GuiLayer::ResizeViewport(const ImVec2 &size) {
    std::shared_ptr<SnowEngine::VkCore> core =
        SnowEngine::Application::Get()->GraphicsCore();
    core->WaitIdle();

    CreateSceneResources(static_cast<uint32_t>(size.x),
                         static_cast<uint32_t>(size.y));

    mViewportResizedEvent(mSceneFramebuffers);

    for (uint32_t i = 0; i < mSceneFramebuffers.size(); i++) {
        mSceneTextureIds[i] = mGui->SetSceneFramebuffer(mSceneFramebuffers[i]);
    }
}

void GuiLayer::DrawTitleBar() {
    float titlebarHeight = 32.0f;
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
                                                ->Title();
                        title += " | " + mProject->Name();
                        SnowEngine::Application::Get()->GetWindow()->SetTitle(
                            title);
                    }
                }

                if (ImGui::Selectable("Load Project")) {
                    std::string projectPath;
                    if (SnowEngine::OpenFolderDialog(projectPath)) {
                        mProject = std::make_unique<Project>(
                            Project::Load(projectPath));
                        SnowEngine::Application::Get()->SetActiveScene(
                            mProject->ActiveScene());

                        std::string projectName =
                            std::filesystem::path(projectPath)
                                .filename()
                                .string();

                        std::string title = SnowEngine::Application::Get()
                                                ->GetWindow()
                                                ->Title();
                        title += " | " + projectName;
                        SnowEngine::Application::Get()->GetWindow()->SetTitle(
                            title);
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

            const std::string text = window->Title();
            ImVec2 textSize = ImGui::CalcTextSize(text.c_str());

            float offsetX = (availSize.x - textSize.x) * 0.5f;
            float offsetY = (availSize.y - textSize.y) * 0.5f;

            ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPos().x + offsetX,
                                       ImGui::GetCursorPos().y + offsetY));

            ImGui::Text("%s", text.c_str());
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            ImGui::IsWindowHovered()) {
            ImVec2 mousePos = ImGui::GetMousePos();
            ImVec2 windowPos(static_cast<float>(window->PosX()),
                             static_cast<float>(window->PosY()));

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
                static_cast<int32_t>(mousePos.x - mTitleBarDragOffset.x),
                static_cast<int32_t>(mousePos.y - mTitleBarDragOffset.y));
        }

        // Control buttons
        {
            float buttonWidth = 40.0f;
            float buttonHeight = ImGui::GetWindowHeight();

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