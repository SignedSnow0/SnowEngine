#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "VkCore.h"
#include "VkRenderPass.h"
#include "VkShader.h"
#include "VkVertex.hpp"


namespace SnowEngine {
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

        IVertex *VertexType{new SnowEngine::Vertex()};

        ~Settings() { delete VertexType; }
    };

    VkGraphicsPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<VkShader *> &shaders,
                       VkExtent2D extent,
                       std::shared_ptr<VkRenderPass> renderPass,
                       const Settings &settings = Settings());
    ~VkGraphicsPipeline();

    ::VkPipeline Pipeline() const { return mPipeline; }
    VkPipelineLayout Layout() const { return mPipelineLayout; }
    std::shared_ptr<VkRenderPass> RenderPass() const { return mRenderPass; }
    VkDescriptorSetLayout DescriptorSetLayout(uint32_t setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    std::map<uint32_t, VkDescriptorSetLayoutBinding>
    DescriptorSetLayoutBindings(uint32_t setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    std::map<std::string, std::pair<uint32_t, uint32_t>> BindingMap() const {
        return mBindingMap;
    }
    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
    PushConstantRanges() const {
        return mPushConstantRanges;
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
} // namespace SnowEngine