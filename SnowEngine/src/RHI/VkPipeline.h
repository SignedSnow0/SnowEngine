#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Pipeline.h"

namespace SnowEngine::Vulkan {
class VkBuffer;
class VkCore;
class VkDescriptorSet;
class VkShader;

struct DynamicRenderingInfo {
    std::vector<VkFormat> ColorFormats{};
    VkFormat DepthFormat{VK_FORMAT_UNDEFINED};
    VkFormat StencilFormat{VK_FORMAT_UNDEFINED};
};

class VkPipeline : public Pipeline {
public:
    VkPipeline(std::shared_ptr<VkCore> vkCore,
               const std::vector<const VkShader *> &shaders, VkExtent2D extent,
               const DynamicRenderingInfo &formats,
               const PipelineSettings &settings = PipelineSettings(),
               const std::string &debugName = "");
    ~VkPipeline();

    void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
              const uvec2 &extent, const uvec2 &offset) const override;

    void BindDescriptorSet(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           const std::shared_ptr<DescriptorSet> &descriptorSet,
                           u32 frameIndex) const override;
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override;

    b8 HasDescriptorSet(u32 setIndex) const override {
        return mDescriptorSetLayoutBindings.contains(setIndex);
    }

    inline ::VkPipeline GetPipeline() const { return mPipeline; }
    inline VkPipelineLayout GetLayout() const { return mPipelineLayout; }
    inline VkDescriptorSetLayout GetDescriptorSetLayout(u32 setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    b8 IsVariableIndexing(u32 setIndex) const;
    u32 GetMaxVariableDescriptorCount(u32 setIndex) const;
    b8 HasUpdateAfterBind(u32 setIndex) const;
    inline const std::map<u32, VkDescriptorSetLayoutBinding> &
    GetDescriptorSetLayoutBindings(u32 setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    inline const std::map<u32, VkDescriptorBindingFlags> &
    GetDescriptorSetBindingFlags(u32 setIndex) const {
        return mDescriptorSetBindingFlags.at(setIndex);
    }
    inline const std::map<std::string, std::pair<u32, u32>> &
    GetBindingMap() const {
        return mBindingMap;
    }

protected:
    explicit VkPipeline(std::shared_ptr<VkCore> vkCore)
        : mVkCore(std::move(vkCore)) {}
    VkPipeline(std::shared_ptr<VkCore> vkCore,
               std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
                   descriptorSetLayoutBindings,
               std::map<u32, std::map<u32, VkDescriptorBindingFlags>>
                   descriptorSetBindingFlags,
               std::map<std::string, std::pair<u32, u32>> bindingMap)
        : mVkCore(vkCore),
          mDescriptorSetLayoutBindings(std::move(descriptorSetLayoutBindings)),
          mDescriptorSetBindingFlags(std::move(descriptorSetBindingFlags)),
          mBindingMap(std::move(bindingMap)) {}

    void CreateDescriptorSetLayouts();
    void CreatePipelineLayout();
    void MergeDescriptorSetLayoutBindings(
        const std::vector<const VkShader *> &shaders);
    void MergeBindingMaps(const std::vector<const VkShader *> &shaders);
    void MergePushConstantRanges(const std::vector<const VkShader *> &shaders);

    std::shared_ptr<VkCore> mVkCore;

    ::VkPipeline mPipeline;
    VkPipelineLayout mPipelineLayout;

    std::vector<VkDescriptorSetLayout> mDescriptorSetLayouts;
    std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<u32, std::map<u32, VkDescriptorBindingFlags>>
        mDescriptorSetBindingFlags;
    std::map<std::string, std::pair<u32, u32>> mBindingMap;

    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
        mPushConstantRanges;

private:
    void CreateGraphicsPipeline(const std::vector<const VkShader *> &shaders,
                                VkExtent2D extent,
                                const DynamicRenderingInfo &formats,
                                const PipelineSettings &settings);
};

class VkComputePipeline : public ComputePipeline, public VkPipeline {
public:
    VkComputePipeline(std::shared_ptr<VkCore> vkCore, const VkShader *shader,
                      const std::string &debugName = "");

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
    b8 HasDescriptorSet(u32 setIndex) const override {
        return VkPipeline::HasDescriptorSet(setIndex);
    }

private:
    void CreateComputePipeline(const VkShader *shader);
};

class VkRayTracingPipeline : public RayTracingPipeline, public VkPipeline {
public:
    VkRayTracingPipeline(std::shared_ptr<VkCore> vkCore,
                         const std::vector<const VkShader *> &shaders,
                         u32 maxRecursionDepth = 1,
                         const std::string &debugName = "");
    ~VkRayTracingPipeline();

    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const override;
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override {
        VkPipeline::PushConstant(commandBuffer, name, data, size);
    }
    b8 HasDescriptorSet(u32 setIndex) const override {
        return VkPipeline::HasDescriptorSet(setIndex);
    }

    void TraceRays(const std::shared_ptr<CommandBuffer> &commandBuffer,
                   u32 width, u32 height, u32 depth) const override;

private:
    void CreateRayTracingPipeline(const std::vector<const VkShader *> &shaders,
                                  u32 maxRecursionDepth);
    void CreateShaderBindingTable(
        const std::vector<VkRayTracingShaderGroupCreateInfoKHR> &groups,
        u32 raygenGroupCount, u32 missGroupCount, u32 hitGroupCount,
        u32 callableGroupCount);

    std::unique_ptr<VkBuffer> mShaderBindingTableBuffer;

    VkStridedDeviceAddressRegionKHR mRaygenRegion;
    VkStridedDeviceAddressRegionKHR mMissRegion;
    VkStridedDeviceAddressRegionKHR mHitRegion;
    VkStridedDeviceAddressRegionKHR mCallableRegion;
};
} // namespace SnowEngine::Vulkan