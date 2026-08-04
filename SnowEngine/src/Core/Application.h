#pragma once

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkGraphicsPipeline.h"
#include "RHI/VkGui.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkShader.h"
#include "RHI/VkSurface.h"
#include "Window.h"

#include <glm/glm.hpp>

#include "Graphics/Graphics.h"
#include "Graphics/Texture.h"

namespace SnowEngine {
struct Camera {
    glm::mat4 Model;
    glm::mat4 View;
    glm::mat4 Projection;
};

class Application {
public:
    Application(bool enableGui = false);
    ~Application();

    void Run();

private:
    void DrawScene(float dt);
    void DrawGui(float dt);

    Window *mWindow;
    VkShader *mVertexShader;
    VkShader *mFragmentShader;
    VkGraphicsPipeline *mGraphicsPipeline;

    VkDescriptorSet *mDescriptorSet;
    VkUniformBuffer<Camera> *mUniformBuffer;

    VkVertexBuffer *mVertexBuffer;
    VkIndexBuffer *mIndexBuffer;

    Camera mCamera;

    Texture *mTexture;
    bool mEnableGui;
};
} // namespace SnowEngine