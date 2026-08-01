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

    VkVertexBuffer *mVertexBuffer;
    VkIndexBuffer *mIndexBuffer;

    void CreateSceneTargets(VkExtent2D extent);
    void CreateSceneImages(VkExtent2D extent);
    void CreateSceneFramebuffers();
    void DestroySceneTargets();
    void ResizeSceneTargets(VkExtent2D extent);
};
} // namespace SnowEngine