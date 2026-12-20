#pragma once

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/AccelerationStructure.h"
#include "RHI/VkBuffers.h"

namespace SnowEngine::Vulkan {
/**
 * @brief Vulkan implementation of BottomLevelAccelerationStructure.
 */
class VkBottomLevelAccelerationStructure
    : public BottomLevelAccelerationStructure {
public:
    /**
     * @brief Builds a bottom-level acceleration structure from geometry.
     *
     * @param core The Vulkan core.
     * @param input The geometry input description.
     */
    VkBottomLevelAccelerationStructure(std::shared_ptr<VkCore> core,
                                       const BLASInput &input);
    /** @brief Releases the bottom-level acceleration structure. */
    ~VkBottomLevelAccelerationStructure() override;
    /** @brief Copying is disabled; the structure owns GPU resources. */
    VkBottomLevelAccelerationStructure(
        const VkBottomLevelAccelerationStructure &) = delete;
    /** @brief Copy assignment is disabled. */
    VkBottomLevelAccelerationStructure &
    operator=(const VkBottomLevelAccelerationStructure &) = delete;

    /**
     * @brief Gets the Vulkan acceleration structure handle.
     *
     * @return VkAccelerationStructureKHR The acceleration structure handle.
     */
    inline VkAccelerationStructureKHR GetAccelerationStructure() const {
        return mAccelerationStructure;
    }

    /**
     * @brief Gets the GPU device address of the acceleration structure.
     *
     * @return VkDeviceAddress The device address.
     */
    inline VkDeviceAddress GetDeviceAddress() const { return mDeviceAddress; }

private:
    VkAccelerationStructureBuildSizesInfoKHR CreateAccelerationStructure(
        const VkAccelerationStructureBuildGeometryInfoKHR &buildInfo,
        u32 primitiveCount);
    void BuildAccelerationStructure(
        const VkAccelerationStructureBuildSizesInfoKHR &sizeInfo,
        VkAccelerationStructureBuildGeometryInfoKHR buildInfo,
        u32 primitiveCount);

    std::shared_ptr<VkCore> mCore;

    VkAccelerationStructureKHR mAccelerationStructure{VK_NULL_HANDLE};
    VkDeviceAddress mDeviceAddress{0};
    std::unique_ptr<VkBuffer> mBlasBuffer;
};

/**
 * @brief Vulkan implementation of TopLevelAccelerationStructure.
 */
class VkTopLevelAccelerationStructure : public TopLevelAccelerationStructure {
public:
    /**
     * @brief Creates a top-level acceleration structure for instances.
     *
     * @param core The Vulkan core.
     * @param instanceCount The maximum number of instances.
     */
    VkTopLevelAccelerationStructure(std::shared_ptr<VkCore> core,
                                    u32 instanceCount);
    /** @brief Releases the top-level acceleration structure. */
    ~VkTopLevelAccelerationStructure() override;
    /** @brief Copying is disabled; the structure owns GPU resources. */
    VkTopLevelAccelerationStructure(const VkTopLevelAccelerationStructure &) =
        delete;
    /** @brief Copy assignment is disabled. */
    VkTopLevelAccelerationStructure &
    operator=(const VkTopLevelAccelerationStructure &) = delete;

    /**
     * @brief Gets the Vulkan acceleration structure handle.
     *
     * @return VkAccelerationStructureKHR The acceleration structure handle.
     */
    inline VkAccelerationStructureKHR GetAccelerationStructure() const {
        return mAccelerationStructure;
    }

    /**
     * @brief Rebuilds the structure with a new instance array immediately.
     *
     * @param instances The instance array.
     * @param count The number of instances.
     */
    void UpdateInstances(const AccelerationStructureInstance *instances,
                         u32 count) override;
    /**
     * @brief Records an inline build/refit into a command buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param instances The instance array.
     * @param count The number of instances.
     * @param frameIndex The frame-in-flight index.
     */
    void
    RecordUpdateInstances(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          const AccelerationStructureInstance *instances,
                          u32 count, u32 frameIndex) override;

private:
    VkAccelerationStructureBuildSizesInfoKHR CreateAccelerationStructure(
        const VkAccelerationStructureBuildGeometryInfoKHR &buildInfo,
        u32 instanceCount);
    void BuildAccelerationStructure(
        const VkAccelerationStructureBuildSizesInfoKHR &sizeInfo,
        VkAccelerationStructureBuildGeometryInfoKHR buildInfo,
        u32 instanceCount);

    void EnsureInstanceBuffer(u32 frameIndex);
    u32 WriteInstances(const AccelerationStructureInstance *instances,
                       u32 count, u32 frameIndex);
    void RecordBuildCommands(::VkCommandBuffer commandBuffer, u32 instanceCount,
                             u32 frameIndex);

    std::shared_ptr<VkCore> mCore;
    VkAccelerationStructureKHR mAccelerationStructure{VK_NULL_HANDLE};

    std::unique_ptr<VkBuffer> mTlasBuffer;
    std::vector<std::unique_ptr<VkBuffer>> mInstanceBuffers;
    std::unique_ptr<VkBuffer> mScratchBuffer;
    u32 mInstanceCount{0};
    u32 mLastBuiltCount{0};
    b8 mBuiltOnce{false};

    VkAccelerationStructureGeometryKHR mGeometry{};
    VkAccelerationStructureBuildGeometryInfoKHR mBuildInfo{};
    VkAccelerationStructureBuildSizesInfoKHR mSizeInfo{};
};
} // namespace SnowEngine::Vulkan
