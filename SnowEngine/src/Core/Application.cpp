#include "Application.h"

#include <chrono>

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "Core/Logger.h"

namespace SnowEngine {
static const std::vector<Vertex> vertices = {
    {{-0.5f, -0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.5f, -0.5f, 0.5f}, {0.0f, 1.0f, 1.0f}, {1.0f, 1.0f}},
    {{0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
    {{-0.5f, 0.5f, 0.5f}, {1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    {{-0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
    {{0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 1.0f}, {0.0f, 1.0f}},
    {{0.5f, 0.5f, -0.5f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},
    {{-0.5f, 0.5f, -0.5f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f}}};

static const std::vector<uint32_t> indices = {
    2, 1, 0, 0, 3, 2, 6, 5, 1, 1, 2, 6, 7, 4, 5, 5, 6, 7,
    3, 0, 4, 4, 7, 3, 6, 2, 3, 3, 7, 6, 1, 5, 4, 4, 0, 1};

Application::Application(bool enableGui) : mEnableGui(enableGui) {
    Logger::Init("SnowEngine.log");
    Window::Init();
    mWindow = new Window("SnowEngine", 1280, 720, true);

    Graphics::Init(mWindow, enableGui);

    mVertexShader =
        new VkShader("SnowEngine/assets/shaders/default.vert",
                     Graphics::Get()->Vulkan(), VK_SHADER_STAGE_VERTEX_BIT);
    mFragmentShader =
        new VkShader("SnowEngine/assets/shaders/default.frag",
                     Graphics::Get()->Vulkan(), VK_SHADER_STAGE_FRAGMENT_BIT);

    mGraphicsPipeline = new VkGraphicsPipeline(
        {mVertexShader, mFragmentShader}, Graphics::Get()->Vulkan(),
        Graphics::Get()->Surface()->Extent(),
        Graphics::Get()->SceneRenderPass());

    mVertexBuffer =
        new VkVertexBuffer(Graphics::Get()->Vulkan(), vertices.data(),
                           static_cast<uint32_t>(vertices.size()));

    mIndexBuffer = new VkIndexBuffer(Graphics::Get()->Vulkan(), indices.data(),
                                     static_cast<uint32_t>(indices.size()));

    mCamera.Model = glm::mat4(1.0f);
    mCamera.View =
        glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f),
                    glm::vec3(0.0f, 1.0f, 0.0f));
    mCamera.Projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(1920) / static_cast<float>(1080), 0.1f, 10.0f);

    mUniformBuffer =
        new VkUniformBuffer<Camera>(Graphics::Get()->Vulkan(), &mCamera);

    mDescriptorSet =
        new VkDescriptorSet(Graphics::Get()->Vulkan(), mGraphicsPipeline, 0,
                            Graphics::Get()->Surface()->ImageCount());
    mTexture = new Texture(Graphics::Get()->Vulkan(),
                           "SnowEngine/assets/images/obama.png");

    for (uint32_t i = 0; i < Graphics::Get()->Surface()->ImageCount(); ++i) {
        mDescriptorSet->BindUniformBuffer("Camera", mUniformBuffer, i);
    }
}

Application::~Application() {
    Graphics::Get()->Vulkan()->WaitIdle();

    delete mTexture;

    delete mDescriptorSet;
    delete mUniformBuffer;

    delete mIndexBuffer;
    delete mVertexBuffer;

    delete mGraphicsPipeline;
    delete mFragmentShader;
    delete mVertexShader;

    delete mWindow;

    Graphics::Shutdown();
    Window::Shutdown();
    Logger::Shutdown();
}

void Application::Run() {
    std::chrono::high_resolution_clock::time_point lastTime =
        std::chrono::high_resolution_clock::now();

    while (!mWindow->ShouldClose()) {
        Window::PollEvents();

        std::chrono::high_resolution_clock::time_point currentTime =
            std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> dt = currentTime - lastTime;
        lastTime = currentTime;

        uint32_t width = mWindow->Width();
        uint32_t height = mWindow->Height();
        if (width == 0 || height == 0) {
            continue;
        }

        Graphics *graphics = Graphics::Get();
        graphics->Begin();

        DrawScene(dt.count());

        if (mEnableGui) {
            DrawGui(dt.count());
        }

        graphics->End();
    }
}

void Application::DrawScene(float dt) {
    Graphics *graphics = Graphics::Get();
    graphics->BeginScene();

    VkExtent2D sceneExtent = graphics->SceneExtent();

    mCamera.Model = glm::rotate(mCamera.Model, glm::radians(90.0f) * dt,
                                glm::vec3(0.0f, 1.0f, 0.0f));
    mCamera.Projection =
        glm::perspective(glm::radians(45.0f),
                         static_cast<float>(sceneExtent.width) /
                             static_cast<float>(sceneExtent.height),
                         0.1f, 10.0f);
    mCamera.Projection[1][1] *= -1;
    mCamera.View =
        glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f),
                    glm::vec3(0.0f, 1.0f, 0.0f));
    mUniformBuffer->Update(&mCamera);

    graphics->CommandBuffer()->BindPipeline(mGraphicsPipeline, sceneExtent,
                                            {0, 0});

    mTexture->Bind(graphics->CommandBuffer(), mDescriptorSet, "albedo");

    graphics->CommandBuffer()->BindDescriptorSet(mGraphicsPipeline,
                                                 mDescriptorSet);

    graphics->CommandBuffer()->DrawIndexed(mVertexBuffer, mIndexBuffer);

    graphics->EndScene();
}

void Application::DrawGui(float dt) {
    Graphics *graphics = Graphics::Get();
    graphics->BeginGui();

    if (ImGui::Begin("Scene")) {
        ImGui::Text("Hello, SnowEngine!");
    }
    ImGui::End();

    graphics->EndGui();
}
} // namespace SnowEngine