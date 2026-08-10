#pragma once

#include <map>
#include <string>

#include "Core/Application.h"
#include "RHI/VkGraphicsPipeline.h"
#include "Texture.h"

namespace SnowEngine {
class Material {
public:
    Material(const std::shared_ptr<VkGraphicsPipeline> &pipeline,
             uint32_t setIndex);

    const std::shared_ptr<VkGraphicsPipeline> &Pipeline() const {
        return mPipeline;
    }

    void Bind(VkCommandBuffer *commandBuffer) const;

    void SetTexture(const std::string &binding, Texture *texture);

    template <typename T>
    void SetUniformBuffer(const std::string &binding,
                          VkUniformBuffer<T> *buffer) {
        for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount();
             i++) {
            mDescriptorSet->BindUniformBuffer(binding, buffer, i);
        }
    }

private:
    std::shared_ptr<VkGraphicsPipeline> mPipeline;
    std::unique_ptr<VkDescriptorSet> mDescriptorSet;
};
} // namespace SnowEngine