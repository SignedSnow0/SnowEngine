#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Pipeline.h"
#include "Graphics/RenderPass.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkShader.h"
#include "RHI/VkVertex.hpp"

namespace SnowEngine::Vulkan {
class VkDescriptorSet;

class VkGraphicsPipeline : public Pipeline {
public:
    VkGraphicsPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<const VkShader *> &shaders,
                       VkExtent2D extent, const VkRenderPass *renderPass,
                       const Settings &settings = Settings());
    ~VkGraphicsPipeline();

    void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
              const uvec2 &extent, const uvec2 &offset) const override;
    void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const override;
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override;

    inline ::VkPipeline GetPipeline() const { return mPipeline; }
    inline VkPipelineLayout GetLayout() const { return mPipelineLayout; }
    inline VkDescriptorSetLayout
    GetDescriptorSetLayout(uint32_t setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    inline const std::map<uint32_t, VkDescriptorSetLayoutBinding> &
    GetDescriptorSetLayoutBindings(uint32_t setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    inline const std::map<std::string, std::pair<uint32_t, uint32_t>> &
    GetBindingMap() const {
        return mBindingMap;
    }
    inline const std::map<std::string,
                          std::pair<VkShaderStageFlags, VkPushConstantRange>> &
    GetPushConstantRanges() const {
        return mPushConstantRanges;
    }

private:
    void CreatePipelineLayout();
    void CreateGraphicsPipeline(const std::vector<const VkShader *> &shaders,
                                VkExtent2D extent,
                                const VkRenderPass *renderPass,
                                const Settings &settings);

    void MergeDescriptorSetLayoutBindings(
        const std::vector<const VkShader *> &shaders);
    void MergeBindingMaps(const std::vector<const VkShader *> &shaders);
    void MergePushConstantRanges(const std::vector<const VkShader *> &shaders);
    void CreateDescriptorSetLayouts();

    std::shared_ptr<VkCore> mVkCore;

    VkPipelineLayout mPipelineLayout;
    VkPipeline mPipeline;

    std::vector<VkDescriptorSetLayout> mDescriptorSetLayouts;
    std::map<uint32_t, std::map<uint32_t, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<std::string, std::pair<uint32_t, uint32_t>> mBindingMap;
    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
        mPushConstantRanges;
};
} // namespace SnowEngine::Vulkan