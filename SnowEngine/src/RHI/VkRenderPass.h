#pragma once

#include "VkCore.h"

namespace SnowEngine {
class VkRenderPass {
public:
    VkRenderPass(VkCore *vkCore);
    ~VkRenderPass();

    ::VkRenderPass RenderPass() const { return mRenderPass; }

private:
    void CreateRenderPass();

    VkCore *mVkCore;
    ::VkRenderPass mRenderPass;
};
} // namespace SnowEngine