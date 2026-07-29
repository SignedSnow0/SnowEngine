#pragma once

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkGraphicsPipeline.h"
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
    VkRenderPass *mRenderPass;
    VkShader *mVertexShader;
    VkShader *mFragmentShader;
    VkGraphicsPipeline *mGraphicsPipeline;
    VkCommandBuffer *mCommandBuffer;
};
} // namespace SnowEngine