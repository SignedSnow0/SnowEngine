#pragma once

#include "VkCore.h"
#include "VkRenderPass.h"
#include "VkShader.h"
#include <vector>

namespace SnowEngine {
class VkGraphicsPipeline {
public:
    VkGraphicsPipeline(const std::vector<VkShader *> &shaders, VkCore *vkCore,
                       VkExtent2D extent, VkRenderPass *renderPass);
    ~VkGraphicsPipeline();

    ::VkPipeline Pipeline() const { return mPipeline; }

private:
    void CreatePipelineLayout();
    void CreateGraphicsPipeline(const std::vector<VkShader *> &shaders);

    VkCore *mVkCore;
    VkRenderPass *mRenderPass;

    VkPipelineLayout mPipelineLayout;
    VkPipeline mPipeline;
    VkExtent2D mExtent;
};
} // namespace SnowEngine