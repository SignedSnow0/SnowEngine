#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkShader.h"
#include "RHI/VkVertex.hpp"

namespace SnowEngine::Vulkan {
class VkDescriptorSet;

class VkGraphicsPipeline {
public:
    enum class CullMode { None, Front, Back };
    enum class FrontFace { Clockwise, CounterClockwise };
    enum class DepthTest {
        None,
        Less,
        LessEqual,
        Greater,
        GreaterEqual,
        Equal
    };
    enum class DepthWrite { None, Write };

    struct Settings {
        CullMode CullMode{CullMode::Back};
        FrontFace FrontFace{FrontFace::CounterClockwise};
        DepthTest DepthTest{DepthTest::LessEqual};
        DepthWrite DepthWrite{DepthWrite::Write};

        IVertex *VertexType{new SnowEngine::Vulkan::Vertex()};

        ~Settings() { delete VertexType; }
    };

    VkGraphicsPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<VkShader *> &shaders,
                       VkExtent2D extent,
                       std::shared_ptr<VkRenderPass> renderPass,
                       const Settings &settings = Settings());
    ~VkGraphicsPipeline();

    inline ::VkPipeline GetPipeline() const { return mPipeline; }
    inline VkPipelineLayout GetLayout() const { return mPipelineLayout; }
    inline VkDescriptorSetLayout
    GetDescriptorSetLayout(uint32_t setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    inline std::shared_ptr<VkRenderPass> GetRenderPass() const {
        return mRenderPass;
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

    void Bind(const std::shared_ptr<VkCommandBuffer> &commandBuffer,
              VkExtent2D extent, VkExtent2D offset) const;
    void BindDescriptorSet(
        const std::shared_ptr<VkCommandBuffer> &commandBuffer,
        const std::shared_ptr<VkDescriptorSet> &descriptorSet) const;
    template <typename T>
    void PushConstant(const std::shared_ptr<VkCommandBuffer> &commandBuffer,
                      const std::string &name, const T &data) const {
        std::map<std::string,
                 std::pair<VkShaderStageFlags, VkPushConstantRange>>
            pushConstantRanges = mPushConstantRanges;

        auto it = pushConstantRanges.find(name);
        if (it == pushConstantRanges.end()) {
            LOG_WARNING("Push constant not found: {}", name);
            return;
        }
        auto &[stageFlags, range] = it->second;

        if (sizeof(T) != range.size) {
            LOG_WARNING(
                "Push constant size does not match defined range for: {}. "
                "Defined size: {}, Pushed size: {}",
                name, range.size, sizeof(T));
        }

        vkCmdPushConstants(commandBuffer->GetCommandBuffer(), mPipelineLayout,
                           stageFlags, range.offset, sizeof(T), &data);
    }

private:
    void CreatePipelineLayout();
    void CreateGraphicsPipeline(const std::vector<VkShader *> &shaders,
                                VkExtent2D extent, const Settings &settings);

    void
    MergeDescriptorSetLayoutBindings(const std::vector<VkShader *> &shaders);
    void MergeBindingMaps(const std::vector<VkShader *> &shaders);
    void MergePushConstantRanges(const std::vector<VkShader *> &shaders);
    void CreateDescriptorSetLayouts();

    std::shared_ptr<VkCore> mVkCore;
    std::shared_ptr<VkRenderPass> mRenderPass;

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