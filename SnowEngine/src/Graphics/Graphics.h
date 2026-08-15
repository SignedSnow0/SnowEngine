#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "Core/ILayer.h"

namespace SnowEngine {
namespace Vulkan {
class VkRenderPass;
class VkFramebuffer;
class VkRenderPass;
class FramebufferResizedEvent;
class VkDescriptorSet;
template <typename T> class VkUniformBuffer;
class VkGraphicsPipeline;
} // namespace Vulkan

struct Camera {
    glm::mat4 View;
    glm::mat4 Projection;
};

class Graphics : public ILayer {
public:
    Graphics(
        const std::shared_ptr<Vulkan::VkRenderPass> &renderPass,
        const std::vector<std::shared_ptr<Vulkan::VkFramebuffer>> &framebuffers,
        Vulkan::FramebufferResizedEvent *framebufferResizedEvent);

    const std::shared_ptr<Vulkan::VkRenderPass> &GetRenderPass() const {
        return mRenderPass;
    }
    const Camera &GetCameraData() const { return mCameraData; }
    void SetCameraData(const Camera &cameraData) { mCameraData = cameraData; }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    void OnResize(const std::vector<std::shared_ptr<Vulkan::VkFramebuffer>>
                      &framebuffers);

    std::shared_ptr<Vulkan::VkRenderPass> mRenderPass;
    std::vector<std::shared_ptr<Vulkan::VkFramebuffer>> mFramebuffers;

    Vulkan::FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mResizedSubscriptionId;

    std::shared_ptr<Vulkan::VkDescriptorSet> mGlobalDescriptorSet{nullptr};
    std::unique_ptr<Vulkan::VkUniformBuffer<Camera>> mCameraUniformBuffer;
    std::unique_ptr<Vulkan::VkUniformBuffer<glm::vec3>>
        mCameraFragUniformBuffer;

    struct SkySettings {
        glm::mat4 InverseViewProjection;
        glm::vec3 SunDirection;
        float Time;
    } mSkySettings;

    std::shared_ptr<Vulkan::VkGraphicsPipeline> mSkyPipeline;
    std::shared_ptr<Vulkan::VkDescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<Vulkan::VkUniformBuffer<SkySettings>> mSkyUniformBuffer;

    Camera mCameraData;
};
} // namespace SnowEngine