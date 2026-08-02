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

namespace SnowEngine {
struct Camera {
    glm::mat4 Model;
    glm::mat4 View;
    glm::mat4 Projection;
};

class Application {
public:
    Application();
    ~Application();

    void Run();

private:
    Window *mWindow;
    VkCore *mVulkan;
    VkSurface *mSurface;
    VkRenderPass *mGuiRenderPass;
    VkRenderPass *mSceneRenderPass;
    VkShader *mVertexShader;
    VkShader *mFragmentShader;
    VkGraphicsPipeline *mGraphicsPipeline;
    VkCommandBuffer *mCommandBuffer;
    VkGui *mGui;
    std::vector<VkImage *> mSceneImages;
    std::vector<VkImage *> mDepthImages;
    std::vector<VkFramebuffer *> mSceneFramebuffers;
    VkExtent2D mSceneExtent;

    VkDescriptorSet *mDescriptorSet;
    VkUniformBuffer<Camera> *mUniformBuffer;

    VkVertexBuffer *mVertexBuffer;
    VkIndexBuffer *mIndexBuffer;

    Camera mCamera;

    void CreateSceneTargets(VkExtent2D extent);
    void CreateSceneImages(VkExtent2D extent);
    void CreateSceneFramebuffers();
    void DestroySceneTargets();
    void ResizeSceneTargets(VkExtent2D extent);
};
} // namespace SnowEngine