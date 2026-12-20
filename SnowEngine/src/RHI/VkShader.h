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

/**
 * @brief Vulkan implementation of Shader holding the shader module and
 * reflected descriptor and push constant bindings.
 */
class VkShader : public Shader {
public:
    static constexpr u32 MaxBindlessDescriptorCount = 16384;

    /**
     * @brief Loads or compiles a shader and creates its Vulkan module.
     *
     * @param vkCore The Vulkan core.
     * @param filePath The shader source file path.
     * @param stage The Vulkan shader stage.
     * @param entryPoint The entry point function name.
     * @return VkShader* The created shader.
     */
    static VkShader *Create(std::shared_ptr<VkCore> vkCore,
                            const std::string &filePath,
                            VkShaderStageFlagBits stage,
                            const std::string &entryPoint = "main");
    /** @brief Destroys the Vulkan shader module. */
    ~VkShader();

    /**
     * @brief Gets the manifest describing the compiled shader.
     *
     * @return const ShaderManifest& The shader manifest.
     */
    inline const ShaderManifest &GetShaderManifest() const override {
        return mShaderManifest;
    }

    /**
     * @brief Gets the Vulkan shader module.
     *
     * @return VkShaderModule The shader module handle.
     */
    inline VkShaderModule GetShaderModule() const { return mShaderModule; }
    /**
     * @brief Builds the pipeline shader stage creation info for this shader.
     *
     * @return VkPipelineShaderStageCreateInfo The stage creation info.
     */
    VkPipelineShaderStageCreateInfo GetPipelineShaderStageCreateInfo() const;
    /**
     * @brief Gets the descriptor set layout bindings reflected from the
     * shader.
     *
     * @return const std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>&
     * The bindings keyed by set and binding index.
     */
    inline const std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>> &
    GetDescriptorSetLayoutBindings() const {
        return mDescriptorSetLayoutBindings;
    }
    /**
     * @brief Gets descriptor binding flags reflected from the shader.
     *
     * @return const std::map<u32, std::map<u32, VkDescriptorBindingFlags>>&
     * The binding flags keyed by set and binding index.
     */
    inline const std::map<u32, std::map<u32, VkDescriptorBindingFlags>> &
    GetDescriptorSetBindingFlags() const {
        return mDescriptorBindingFlags;
    }
    /**
     * @brief Gets the map of resource names to descriptor set and binding.
     *
     * @return const std::map<std::string, std::pair<u32, u32>>& The binding
     * map.
     */
    inline const std::map<std::string, std::pair<u32, u32>> &
    GetBindingMap() const {
        return mBindingMap;
    }
    /**
     * @brief Gets the push constant ranges reflected from the shader.
     *
     * @return const std::map<std::string, VkPushConstantRange>& The push
     * constant ranges keyed by name.
     */
    inline const std::map<std::string, VkPushConstantRange> &
    GetPushConstantRanges() const {
        return mPushConstantRanges;
    }
    /**
     * @brief Gets the Vulkan shader stage.
     *
     * @return VkShaderStageFlagBits The shader stage.
     */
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
