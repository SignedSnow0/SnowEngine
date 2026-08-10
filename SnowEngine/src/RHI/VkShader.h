#pragma once
#include "VkCore.h"

#include <map>
#include <string>

namespace SnowEngine {
class VkShader {
public:
    VkShader(std::shared_ptr<VkCore> vkCore, const std::string &filePath,
             VkShaderStageFlagBits stage,
             const std::string &entryPoint = "main");
    ~VkShader();

    VkShaderModule ShaderModule() const { return mShaderModule; }
    VkPipelineShaderStageCreateInfo PipelineShaderStageCreateInfo() const;
    std::map<uint32_t, std::map<uint32_t, VkDescriptorSetLayoutBinding>>
    DescriptorSetLayoutBindings() const {
        return mDescriptorSetLayoutBindings;
    }
    std::map<std::string, std::pair<uint32_t, uint32_t>> BindingMap() const {
        return mBindingMap;
    }
    std::map<std::string, VkPushConstantRange> PushConstantRanges() const {
        return mPushConstantRanges;
    }
    VkShaderStageFlagBits Stage() const { return mStage; }

private:
    std::vector<uint32_t> CompileShader(const std::string &filePath,
                                        VkShaderStageFlagBits stage);
    void CreateShaderModule(const std::vector<uint32_t> &bytecode);
    void
    CreateDescriptorSetLayoutBindings(const std::vector<uint32_t> &bytecode);

    std::shared_ptr<VkCore> mVkCore;

    VkShaderStageFlagBits mStage;
    std::string mEntryPoint;
    VkShaderModule mShaderModule;

    std::map<uint32_t, std::map<uint32_t, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<std::string, std::pair<uint32_t, uint32_t>> mBindingMap;
    std::map<std::string, VkPushConstantRange> mPushConstantRanges;
};
} // namespace SnowEngine