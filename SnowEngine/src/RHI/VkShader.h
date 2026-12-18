#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <filesystem>
#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/ShaderManifest.h"

namespace SnowEngine::Vulkan {
class VkCore;

class VkShader : public Shader {
public:
    static constexpr u32 MaxBindlessDescriptorCount = 16384;

    static VkShader *Create(std::shared_ptr<VkCore> vkCore,
                            const std::string &filePath,
                            VkShaderStageFlagBits stage,
                            const std::string &entryPoint = "main");
    ~VkShader();

    inline const ShaderManifest &GetShaderManifest() const override {
        return mShaderManifest;
    }

    inline VkShaderModule GetShaderModule() const { return mShaderModule; }
    VkPipelineShaderStageCreateInfo GetPipelineShaderStageCreateInfo() const;
    inline const std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>> &
    GetDescriptorSetLayoutBindings() const {
        return mDescriptorSetLayoutBindings;
    }
    inline const std::map<u32, std::map<u32, VkDescriptorBindingFlags>> &
    GetDescriptorSetBindingFlags() const {
        return mDescriptorBindingFlags;
    }
    inline const std::map<std::string, std::pair<u32, u32>> &
    GetBindingMap() const {
        return mBindingMap;
    }
    inline const std::map<std::string, VkPushConstantRange> &
    GetPushConstantRanges() const {
        return mPushConstantRanges;
    }
    inline VkShaderStageFlagBits GetStage() const { return mStage; }

private:
    static std::vector<u32> CompileShader(const std::string &filePath,
                                          const std::string &sourceCode,
                                          VkShaderStageFlagBits stage,
                                          const std::string &entryPoint,
                                          b8 optimize);

    void CreateShaderModule(const std::vector<u32> &bytecode);
    void CreateDescriptorSetLayoutBindings();

    std::shared_ptr<VkCore> mVkCore;

    VkShaderStageFlagBits mStage;
    std::string mEntryPoint;
    VkShaderModule mShaderModule{VK_NULL_HANDLE};

    std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<u32, std::map<u32, VkDescriptorBindingFlags>>
        mDescriptorBindingFlags;
    std::map<std::string, std::pair<u32, u32>> mBindingMap;
    std::map<std::string, VkPushConstantRange> mPushConstantRanges;

    ShaderManifest mShaderManifest;
};
} // namespace SnowEngine::Vulkan