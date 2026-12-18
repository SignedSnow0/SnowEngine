#pragma once

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/AccelerationStructure.h"
#include "RHI/VkBuffers.h"

namespace SnowEngine::Vulkan {
class VkBottomLevelAccelerationStructure
    : public BottomLevelAccelerationStructure {
public:
    VkBottomLevelAccelerationStructure(std::shared_ptr<VkCore> core,
                                       const BLASInput &input);
    ~VkBottomLevelAccelerationStructure() override;
    VkBottomLevelAccelerationStructure(
        const VkBottomLevelAccelerationStructure &) = delete;
    VkBottomLevelAccelerationStructure &
    operator=(const VkBottomLevelAccelerationStructure &) = delete;

    inline VkAccelerationStructureKHR GetAccelerationStructure() const {
        return mAccelerationStructure;
    }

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

class VkTopLevelAccelerationStructure : public TopLevelAccelerationStructure {
public:
    VkTopLevelAccelerationStructure(std::shared_ptr<VkCore> core,
                                    u32 instanceCount);
    ~VkTopLevelAccelerationStructure() override;
    VkTopLevelAccelerationStructure(
        const VkTopLevelAccelerationStructure &) = delete;
    VkTopLevelAccelerationStructure &
    operator=(const VkTopLevelAccelerationStructure &) = delete;

    inline VkAccelerationStructureKHR GetAccelerationStructure() const {
        return mAccelerationStructure;
    }

    void UpdateInstances(const AccelerationStructureInstance *instances,
                         u32 count) override;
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