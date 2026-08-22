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

class VkPipeline : public Pipeline {
public:
    VkPipeline(std::shared_ptr<VkCore> vkCore,
               const std::vector<const VkShader *> &shaders, VkExtent2D extent,
               const VkRenderPass *renderPass,
               const Settings &settings = Settings());
    ~VkPipeline();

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
    inline VkDescriptorSetLayout GetDescriptorSetLayout(u32 setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    inline const std::map<u32, VkDescriptorSetLayoutBinding> &
    GetDescriptorSetLayoutBindings(u32 setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    inline const std::map<std::string, std::pair<u32, u32>> &
    GetBindingMap() const {
        return mBindingMap;
    }

    inline const std::map<std::string,
                          std::pair<VkShaderStageFlags, VkPushConstantRange>> &
    GetPushConstantRanges() const {
        return mPushConstantRanges;
    }

protected:
    VkPipeline(std::shared_ptr<VkCore> vkCore,
               std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
                   descriptorSetLayoutBindings,
               std::map<std::string, std::pair<u32, u32>> bindingMap)
        : mVkCore(vkCore),
          mDescriptorSetLayoutBindings(descriptorSetLayoutBindings),
          mBindingMap(bindingMap), mPushConstantRanges() {}

    void CreateDescriptorSetLayouts();
    void CreatePipelineLayout();

    std::shared_ptr<VkCore> mVkCore;

    ::VkPipeline mPipeline;
    VkPipelineLayout mPipelineLayout;

    std::vector<VkDescriptorSetLayout> mDescriptorSetLayouts;
    std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<std::string, std::pair<u32, u32>> mBindingMap;
    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
        mPushConstantRanges;

private:
    void CreateGraphicsPipeline(const std::vector<const VkShader *> &shaders,
                                VkExtent2D extent,
                                const VkRenderPass *renderPass,
                                const Settings &settings);

    void MergeDescriptorSetLayoutBindings(
        const std::vector<const VkShader *> &shaders);
    void MergeBindingMaps(const std::vector<const VkShader *> &shaders);
    void MergePushConstantRanges(const std::vector<const VkShader *> &shaders);
};

class VkComputePipeline : public ComputePipeline, public VkPipeline {
public:
    VkComputePipeline(std::shared_ptr<VkCore> vkCore, const VkShader *shader);

    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const override;
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  uvec3 groupCount) const override;
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override {
        VkPipeline::PushConstant(commandBuffer, name, data, size);
    };

private:
    void CreateComputePipeline(const VkShader *shader);
};
} // namespace SnowEngine::Vulkan