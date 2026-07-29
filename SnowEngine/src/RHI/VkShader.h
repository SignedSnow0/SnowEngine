#pragma once
#include "VkCore.h"

#include <string>

namespace SnowEngine {
class VkShader {
public:
    VkShader(const std::string &filePath, VkCore *vkCore,
             VkShaderStageFlagBits stage,
             const std::string &entryPoint = "main");
    ~VkShader();

    VkShaderModule ShaderModule() const { return mShaderModule; }
    VkPipelineShaderStageCreateInfo PipelineShaderStageCreateInfo() const;

private:
    std::vector<uint32_t> CompileShader(const std::string &filePath,
                                        VkShaderStageFlagBits stage);
    void CreateShaderModule(const std::vector<uint32_t> &bytecode);

    VkCore *mVkCore;

    VkShaderStageFlagBits mStage;
    std::string mEntryPoint;
    VkShaderModule mShaderModule;
};
} // namespace SnowEngine