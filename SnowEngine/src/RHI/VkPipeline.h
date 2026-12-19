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

/**
 * @brief Dynamic rendering attachment formats used when creating a Vulkan
 * graphics pipeline.
 */
struct DynamicRenderingInfo {
    std::vector<VkFormat> ColorFormats{};        ///< Color attachment formats.
    VkFormat DepthFormat{VK_FORMAT_UNDEFINED};   ///< Depth attachment format.
    VkFormat StencilFormat{VK_FORMAT_UNDEFINED}; ///< Stencil attachment format.
};

/**
 * @brief Vulkan implementation of the graphics Pipeline.
 */
class VkPipeline : public Pipeline {
public:
    /**
     * @brief Creates a Vulkan graphics pipeline from shaders and settings.
     *
     * @param vkCore The Vulkan core.
     * @param shaders The shader stages used by the pipeline.
     * @param extent The initial viewport extent.
     * @param formats The dynamic rendering attachment formats.
     * @param settings The fixed-function pipeline state.
     * @param debugName An optional debug name.
     */
    VkPipeline(std::shared_ptr<VkCore> vkCore,
               const std::vector<const VkShader *> &shaders, VkExtent2D extent,
               const DynamicRenderingInfo &formats,
               const PipelineSettings &settings = PipelineSettings(),
               const std::string &debugName = "");
    /** @brief Destroys the Vulkan graphics pipeline. */
    ~VkPipeline();

    /**
     * @brief Binds the pipeline and sets the viewport.
     *
     * @param commandBuffer The command buffer to record into.
     * @param extent The viewport extent.
     * @param offset The viewport offset.
     */
    void Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
              const uvec2 &extent, const uvec2 &offset) const override;

    /**
     * @brief Binds a descriptor set to the pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     * @param frameIndex The frame-in-flight index.
     */
    void BindDescriptorSet(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           const std::shared_ptr<DescriptorSet> &descriptorSet,
                           u32 frameIndex) const override;
    /**
     * @brief Pushes a push constant value to the pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override;

    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    b8 HasDescriptorSet(u32 setIndex) const override {
        return mDescriptorSetLayoutBindings.contains(setIndex);
    }

    /**
     * @brief Gets the Vulkan pipeline handle.
     *
     * @return ::VkPipeline The pipeline handle.
     */
    inline ::VkPipeline GetPipeline() const { return mPipeline; }
    /**
     * @brief Gets the Vulkan pipeline layout.
     *
     * @return VkPipelineLayout The pipeline layout handle.
     */
    inline VkPipelineLayout GetLayout() const { return mPipelineLayout; }
    /**
     * @brief Gets the descriptor set layout for a set index.
     *
     * @param setIndex The descriptor set index.
     * @return VkDescriptorSetLayout The descriptor set layout.
     */
    inline VkDescriptorSetLayout GetDescriptorSetLayout(u32 setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    /**
     * @brief Checks whether a descriptor set uses variable indexing.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set is variably indexed.
     */
    b8 IsVariableIndexing(u32 setIndex) const;
    /**
     * @brief Gets the maximum variable descriptor count for a set.
     *
     * @param setIndex The descriptor set index.
     * @return u32 The maximum variable descriptor count.
     */
    u32 GetMaxVariableDescriptorCount(u32 setIndex) const;
    /**
     * @brief Checks whether a descriptor set uses update-after-bind.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if update-after-bind is used.
     */
    b8 HasUpdateAfterBind(u32 setIndex) const;
    /**
     * @brief Gets the descriptor set layout bindings for a set.
     *
     * @param setIndex The descriptor set index.
     * @return const std::map<u32, VkDescriptorSetLayoutBinding>& The bindings
     * keyed by binding index.
     */
    inline const std::map<u32, VkDescriptorSetLayoutBinding> &
    GetDescriptorSetLayoutBindings(u32 setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    /**
     * @brief Gets the descriptor binding flags for a set.
     *
     * @param setIndex The descriptor set index.
     * @return const std::map<u32, VkDescriptorBindingFlags>& The flags keyed by
     * binding index.
     */
    inline const std::map<u32, VkDescriptorBindingFlags> &
    GetDescriptorSetBindingFlags(u32 setIndex) const {
        return mDescriptorSetBindingFlags.at(setIndex);
    }
    /**
     * @brief Gets the map of binding names to set and binding indices.
     *
     * @return const std::map<std::string, std::pair<u32, u32>>& The binding
     * map.
     */
    inline const std::map<std::string, std::pair<u32, u32>> &
    GetBindingMap() const {
        return mBindingMap;
    }

protected:
    /**
     * @brief Constructs a pipeline shell bound to a Vulkan core.
     *
     * @param vkCore The Vulkan core.
     */
    explicit VkPipeline(std::shared_ptr<VkCore> vkCore)
        : mVkCore(std::move(vkCore)) {}
    /**
     * @brief Constructs a pipeline with pre-reflected descriptor bindings.
     *
     * @param vkCore The Vulkan core.
     * @param descriptorSetLayoutBindings Descriptor bindings per set.
     * @param descriptorSetBindingFlags Binding flags per set.
     * @param bindingMap Resource names mapped to set and binding indices.
     */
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

    /**
     * @brief Creates the Vulkan descriptor set layouts.
     */
    void CreateDescriptorSetLayouts();
    /**
     * @brief Creates the Vulkan pipeline layout.
     */
    void CreatePipelineLayout();
    /**
     * @brief Merges descriptor bindings from all shader stages.
     *
     * @param shaders The pipeline shaders.
     */
    void MergeDescriptorSetLayoutBindings(
        const std::vector<const VkShader *> &shaders);
    /**
     * @brief Merges binding name maps from all shader stages.
     *
     * @param shaders The pipeline shaders.
     */
    void MergeBindingMaps(const std::vector<const VkShader *> &shaders);
    /**
     * @brief Merges push constant ranges from all shader stages.
     *
     * @param shaders The pipeline shaders.
     */
    void MergePushConstantRanges(const std::vector<const VkShader *> &shaders);

    std::shared_ptr<VkCore> mVkCore; ///< Owning Vulkan core.

    ::VkPipeline mPipeline;           ///< Vulkan pipeline handle.
    VkPipelineLayout mPipelineLayout; ///< Pipeline layout handle.

    std::vector<VkDescriptorSetLayout>
        mDescriptorSetLayouts; ///< Descriptor set layouts by set index.
    /// Descriptor bindings per set, keyed by binding index.
    std::map<u32, std::map<u32, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    /// Descriptor binding flags per set, keyed by binding index.
    std::map<u32, std::map<u32, VkDescriptorBindingFlags>>
        mDescriptorSetBindingFlags;
    /// Resource names mapped to (set index, binding index).
    std::map<std::string, std::pair<u32, u32>> mBindingMap;

    /// Push constant name to stage flags and Vulkan range.
    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
        mPushConstantRanges;

private:
    void CreateGraphicsPipeline(const std::vector<const VkShader *> &shaders,
                                VkExtent2D extent,
                                const DynamicRenderingInfo &formats,
                                const PipelineSettings &settings);
};

/**
 * @brief Vulkan implementation of ComputePipeline.
 */
class VkComputePipeline : public ComputePipeline, public VkPipeline {
public:
    /**
     * @brief Creates a Vulkan compute pipeline.
     *
     * @param vkCore The Vulkan core.
     * @param shader The compute shader.
     * @param debugName An optional debug name.
     */
    VkComputePipeline(std::shared_ptr<VkCore> vkCore, const VkShader *shader,
                      const std::string &debugName = "");

    /**
     * @brief Binds the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     */
    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    /**
     * @brief Binds a descriptor set to the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     */
    void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const override;
    /**
     * @brief Records a compute dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param groupCount The number of thread groups along each axis.
     */
    void Dispatch(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  uvec3 groupCount) const override;
    /**
     * @brief Pushes a push constant value to the compute pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override {
        VkPipeline::PushConstant(commandBuffer, name, data, size);
    };
    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    b8 HasDescriptorSet(u32 setIndex) const override {
        return VkPipeline::HasDescriptorSet(setIndex);
    }

private:
    void CreateComputePipeline(const VkShader *shader);
};

/**
 * @brief Vulkan implementation of RayTracingPipeline.
 */
class VkRayTracingPipeline : public RayTracingPipeline, public VkPipeline {
public:
    /**
     * @brief Creates a Vulkan ray tracing pipeline and shader binding table.
     *
     * @param vkCore The Vulkan core.
     * @param shaders The ray tracing shaders.
     * @param maxRecursionDepth The maximum ray recursion depth.
     * @param debugName An optional debug name.
     */
    VkRayTracingPipeline(std::shared_ptr<VkCore> vkCore,
                         const std::vector<const VkShader *> &shaders,
                         u32 maxRecursionDepth = 1,
                         const std::string &debugName = "");
    /** @brief Destroys the ray tracing pipeline and shader binding table. */
    ~VkRayTracingPipeline();

    /**
     * @brief Binds the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     */
    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    /**
     * @brief Binds a descriptor set to the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param descriptorSet The descriptor set to bind.
     */
    void BindDescriptorSet(
        const std::shared_ptr<CommandBuffer> &commandBuffer,
        const std::shared_ptr<DescriptorSet> &descriptorSet) const override;
    /**
     * @brief Pushes a push constant value to the ray tracing pipeline.
     *
     * @param commandBuffer The command buffer to record into.
     * @param name The push constant name.
     * @param data Pointer to the data to push.
     * @param size The size of the data in bytes.
     */
    void PushConstant(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const std::string &name, const void *data,
                      u32 size) const override {
        VkPipeline::PushConstant(commandBuffer, name, data, size);
    }
    /**
     * @brief Checks whether the pipeline declares a descriptor set at an index.
     *
     * @param setIndex The descriptor set index.
     * @return b8 True if the set exists.
     */
    b8 HasDescriptorSet(u32 setIndex) const override {
        return VkPipeline::HasDescriptorSet(setIndex);
    }

    /**
     * @brief Records a ray tracing dispatch.
     *
     * @param commandBuffer The command buffer to record into.
     * @param width The dispatch width in pixels.
     * @param height The dispatch height in pixels.
     * @param depth The dispatch depth.
     */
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
