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

    inline VkAccelerationStructureKHR GetAccelerationStructure() const {
        return mAccelerationStructure;
    }

    void UpdateInstances(const AccelerationStructureInstance *instances,
                         u32 count) override;

private:
    VkAccelerationStructureBuildSizesInfoKHR CreateAccelerationStructure(
        const VkAccelerationStructureBuildGeometryInfoKHR &buildInfo,
        u32 instanceCount);
    void BuildAccelerationStructure(
        const VkAccelerationStructureBuildSizesInfoKHR &sizeInfo,
        VkAccelerationStructureBuildGeometryInfoKHR buildInfo,
        u32 instanceCount);

    std::shared_ptr<VkCore> mCore;
    VkAccelerationStructureKHR mAccelerationStructure{VK_NULL_HANDLE};

    std::unique_ptr<VkBuffer> mTlasBuffer;
    std::unique_ptr<VkBuffer> mInstanceBuffer;
    u32 mInstanceCount{0};

    VkAccelerationStructureGeometryKHR mGeometry{};
    VkAccelerationStructureBuildGeometryInfoKHR mBuildInfo{};
    VkAccelerationStructureBuildSizesInfoKHR mSizeInfo{};
};
} // namespace SnowEngine::Vulkan