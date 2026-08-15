#pragma once

#include <map>
#include <string>

#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkShader {
public:
    VkShader(std::shared_ptr<VkCore> vkCore, const std::string &filePath,
             VkShaderStageFlagBits stage,
             const std::string &entryPoint = "main");
    ~VkShader();

    inline VkShaderModule GetShaderModule() const { return mShaderModule; }
    VkPipelineShaderStageCreateInfo GetPipelineShaderStageCreateInfo() const;
    inline const std::map<uint32_t,
                          std::map<uint32_t, VkDescriptorSetLayoutBinding>> &
    GetDescriptorSetLayoutBindings() const {
        return mDescriptorSetLayoutBindings;
    }
    inline const std::map<std::string, std::pair<uint32_t, uint32_t>> &
    GetBindingMap() const {
        return mBindingMap;
    }
    inline const std::map<std::string, VkPushConstantRange> &
    GetPushConstantRanges() const {
        return mPushConstantRanges;
    }
    inline VkShaderStageFlagBits GetStage() const { return mStage; }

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
} // namespace SnowEngine::Vulkan