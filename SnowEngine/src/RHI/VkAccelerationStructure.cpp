#include "VkAccelerationStructure.h"

#include <algorithm>
#include <vector>

#include "Core/Logger.h"
#include "Graphics/Renderer/Vertex.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
static VkDeviceSize
GetMinScratchOffsetAlignment(const std::shared_ptr<VkCore> &core) {
    VkPhysicalDeviceAccelerationStructurePropertiesKHR asProperties{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR,
    };

    VkPhysicalDeviceProperties2 deviceProperties{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        .pNext = &asProperties,
    };

    vkGetPhysicalDeviceProperties2(core->GetPhysicalDevice(),
                                   &deviceProperties);

    return asProperties.minAccelerationStructureScratchOffsetAlignment;
}

static void
InsertAccelerationStructureBuildBarrier(::VkCommandBuffer commandBuffer) {
    VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask =
            VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        .srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
        .dstStageMask =
            VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR |
            VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR |
            VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT_KHR |
            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT_KHR |
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT_KHR |
            VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT |
            VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT,
        .dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR |
                         VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
    };

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &barrier,
    };

    vkCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
}

VkBottomLevelAccelerationStructure::VkBottomLevelAccelerationStructure(
    std::shared_ptr<VkCore> core, const BLASInput &input)
    : mCore(core) {
    VkDeviceAddress vertexAddress = input.VertexDeviceAddress;
    const VkBuffer *vertexBuffer = nullptr;
    if (vertexAddress == 0) {
        if (input.VertexBuffer) {
            vertexBuffer =
                static_cast<const VkVertexBuffer *>(input.VertexBuffer);
        } else if (input.VertexStorageBuffer) {
            vertexBuffer = static_cast<const VkStorageBuffer *>(
                input.VertexStorageBuffer);
        }
        if (vertexBuffer) {
            vertexAddress = vertexBuffer->GetDeviceAddress();
        }
    }

    if (vertexAddress == 0) {
        LOG_ERROR("BLAS input requires a vertex buffer, vertex storage buffer, "
                  "or non-zero vertex device address");
        return;
    }

    u32 vertexCount = input.VertexCount;
    if (vertexCount == 0) {
        if (input.VertexBuffer && vertexBuffer) {
            vertexCount = static_cast<const VkVertexBuffer *>(vertexBuffer)
                              ->GetCount();
        } else {
            LOG_ERROR("BLAS input requires a vertex count when using a storage "
                      "buffer or device address");
            return;
        }
    }

    u32 vertexStride = input.VertexStride != 0
                           ? input.VertexStride
                           : GetVertexAttributeTypeSize(input.VertexFormat);

    VkDeviceAddress indexAddress = input.IndexDeviceAddress;
    const VkBuffer *indexBuffer = nullptr;
    if (indexAddress == 0) {
        if (input.IndexBuffer) {
            indexBuffer =
                static_cast<const VkIndexBuffer *>(input.IndexBuffer);
        } else if (input.IndexStorageBuffer) {
            indexBuffer =
                static_cast<const VkStorageBuffer *>(input.IndexStorageBuffer);
        }
        if (indexBuffer) {
            indexAddress = indexBuffer->GetDeviceAddress();
        }
    }

    const b8 hasIndices = indexAddress != 0;
    u32 indexCount = input.IndexCount;
    if (hasIndices && indexCount == 0) {
        if (input.IndexBuffer && indexBuffer) {
            indexCount =
                static_cast<const VkIndexBuffer *>(indexBuffer)->GetCount();
        } else {
            LOG_ERROR("BLAS input requires an index count when using a storage "
                      "buffer or device address");
            return;
        }
    }

    VkAccelerationStructureGeometryTrianglesDataKHR triangles{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
        .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
        .vertexData = {.deviceAddress = vertexAddress},
        .vertexStride = vertexStride,
        .maxVertex = std::max(vertexCount, 1u) - 1,
    };

    if (hasIndices) {
        triangles.indexType = VK_INDEX_TYPE_UINT32;
        triangles.indexData = {.deviceAddress = indexAddress};
    } else {
        triangles.indexType = VK_INDEX_TYPE_NONE_KHR;
    }

    VkAccelerationStructureGeometryKHR geometry{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
        .geometry = {.triangles = triangles},
        .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
    };

    VkAccelerationStructureBuildGeometryInfoKHR buildInfo{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                 VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_DATA_ACCESS_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &geometry,
    };

    u32 primitiveCount = hasIndices ? indexCount / 3 : vertexCount / 3;

    VkAccelerationStructureBuildSizesInfoKHR sizeInfo =
        CreateAccelerationStructure(buildInfo, primitiveCount);
    BuildAccelerationStructure(sizeInfo, buildInfo, primitiveCount);
}

VkBottomLevelAccelerationStructure::~VkBottomLevelAccelerationStructure() {
    vkDestroyAccelerationStructureKHR(mCore->GetDevice(),
                                      mAccelerationStructure, nullptr);
}

VkAccelerationStructureBuildSizesInfoKHR
VkBottomLevelAccelerationStructure::CreateAccelerationStructure(
    const VkAccelerationStructureBuildGeometryInfoKHR &buildInfo,
    u32 primitiveCount) {
    VkAccelerationStructureBuildSizesInfoKHR sizeInfo{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR,
    };

    vkGetAccelerationStructureBuildSizesKHR(
        mCore->GetDevice(), VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &buildInfo, &primitiveCount, &sizeInfo);

    mBlasBuffer = std::make_unique<VkBuffer>(
        mCore, sizeInfo.accelerationStructureSize,
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        0, 0, 0, nullptr, "VkBottomLevelAccelerationStructure_blas");

    VkAccelerationStructureCreateInfoKHR createInfo{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
        .buffer = mBlasBuffer->GetBuffer(),
        .size = sizeInfo.accelerationStructureSize,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
    };

    VK_CHECK(vkCreateAccelerationStructureKHR(
        mCore->GetDevice(), &createInfo, nullptr, &mAccelerationStructure));

    VkAccelerationStructureDeviceAddressInfoKHR addressInfo{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
        .accelerationStructure = mAccelerationStructure,
    };

    mDeviceAddress = vkGetAccelerationStructureDeviceAddressKHR(
        mCore->GetDevice(), &addressInfo);

    return sizeInfo;
}

void VkBottomLevelAccelerationStructure::BuildAccelerationStructure(
    const VkAccelerationStructureBuildSizesInfoKHR &sizeInfo,
    VkAccelerationStructureBuildGeometryInfoKHR buildInfo, u32 primitiveCount) {
    VkBuffer scratchBuffer(mCore, sizeInfo.buildScratchSize,
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                               VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                           0, 0, GetMinScratchOffsetAlignment(mCore), nullptr,
                           "VkBottomLevelAccelerationStructure_scratch");

    buildInfo.dstAccelerationStructure = mAccelerationStructure;
    buildInfo.scratchData.deviceAddress = scratchBuffer.GetDeviceAddress();

    mCore->SubmitInstantCommand([&](::VkCommandBuffer commandBuffer) {
        VkAccelerationStructureBuildRangeInfoKHR buildRangeInfo{
            .primitiveCount = primitiveCount,
            .primitiveOffset = 0,
            .firstVertex = 0,
            .transformOffset = 0,
        };

        const VkAccelerationStructureBuildRangeInfoKHR *pBuildRangeInfos =
            &buildRangeInfo;

        VkMemoryBarrier2 inputBarrier{
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask =
                VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
            .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                             VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR,
        };

        VkDependencyInfo inputDependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1,
            .pMemoryBarriers = &inputBarrier,
        };

        vkCmdPipelineBarrier2(commandBuffer, &inputDependency);

        vkCmdBuildAccelerationStructuresKHR(commandBuffer, 1, &buildInfo,
                                            &pBuildRangeInfos);

        InsertAccelerationStructureBuildBarrier(commandBuffer);
    });
}

VkTopLevelAccelerationStructure::VkTopLevelAccelerationStructure(
    std::shared_ptr<VkCore> core, u32 instanceCount)
    : mCore(core), mInstanceCount(std::max(1u, instanceCount)) {
    EnsureInstanceBuffer(0);

    VkAccelerationStructureGeometryInstancesDataKHR instancesData{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
        .arrayOfPointers = VK_FALSE,
        .data =
            {
                .deviceAddress = mInstanceBuffers[0]->GetDeviceAddress(),
            },
    };

    mGeometry = VkAccelerationStructureGeometryKHR{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry = {.instances = instancesData},
        .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
    };

    mBuildInfo = VkAccelerationStructureBuildGeometryInfoKHR{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                 VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &mGeometry,
    };

    mSizeInfo = CreateAccelerationStructure(mBuildInfo, mInstanceCount);

    const VkDeviceSize scratchSize =
        std::max<VkDeviceSize>(1, std::max(mSizeInfo.buildScratchSize,
                                           mSizeInfo.updateScratchSize));
    mScratchBuffer = std::make_unique<VkBuffer>(
        mCore, scratchSize,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        0, 0, GetMinScratchOffsetAlignment(mCore), nullptr,
        "VkTopLevelAccelerationStructure_scratch");
}

VkTopLevelAccelerationStructure::~VkTopLevelAccelerationStructure() {
    vkDestroyAccelerationStructureKHR(mCore->GetDevice(),
                                      mAccelerationStructure, nullptr);
}

void VkTopLevelAccelerationStructure::EnsureInstanceBuffer(u32 frameIndex) {
    if (mInstanceBuffers.size() <= frameIndex) {
        mInstanceBuffers.resize(frameIndex + 1);
    }
    if (!mInstanceBuffers[frameIndex]) {
        mInstanceBuffers[frameIndex] = std::make_unique<VkBuffer>(
            mCore, sizeof(VkAccelerationStructureInstanceKHR) * mInstanceCount,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
                VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            16, nullptr,
            "VkTopLevelAccelerationStructure_instanceBuffer_" +
                std::to_string(frameIndex));
    }
}

u32 VkTopLevelAccelerationStructure::WriteInstances(
    const AccelerationStructureInstance *instances, u32 count, u32 frameIndex) {
    if (count > mInstanceCount) {
        LOG_WARNING("Instance count exceeds reserved TLAS capacity");
    }

    EnsureInstanceBuffer(frameIndex);
    VkBuffer *instanceBuffer = mInstanceBuffers[frameIndex].get();
    if (!instanceBuffer || !instanceBuffer->GetMappedData()) {
        LOG_ERROR("TLAS instance buffer is not mapped");
        return 0;
    }

    u32 clampedCount = std::min(count, mInstanceCount);

    std::vector<VkAccelerationStructureInstanceKHR> vkInstances(clampedCount);
    for (u32 index = 0; index < clampedCount; ++index) {
        const AccelerationStructureInstance &instance = instances[index];

        VkAccelerationStructureInstanceKHR &vkInstance = vkInstances[index];

        const auto *vkBlas =
            static_cast<const VkBottomLevelAccelerationStructure *>(
                instance.Blas);
        vkInstance.accelerationStructureReference =
            vkBlas ? vkBlas->GetDeviceAddress() : 0;

        vkInstance.instanceCustomIndex = instance.InstanceCustomIndex;
        vkInstance.mask = instance.Mask;
        vkInstance.instanceShaderBindingTableRecordOffset =
            instance.InstanceShaderBindingTableRecordOffset;
        vkInstance.flags = instance.Flags;

        const mat4 &transform = instance.Transform;
        for (u32 row = 0; row < 3; ++row) {
            for (u32 column = 0; column < 4; ++column) {
                vkInstance.transform.matrix[row][column] =
                    transform[column][row];
            }
        }
    }

    if (clampedCount > 0) {
        memcpy(instanceBuffer->GetMappedData(), vkInstances.data(),
               sizeof(VkAccelerationStructureInstanceKHR) * clampedCount);
    }
    return clampedCount;
}

void VkTopLevelAccelerationStructure::RecordBuildCommands(
    ::VkCommandBuffer commandBuffer, u32 instanceCount, u32 frameIndex) {
    VkAccelerationStructureGeometryKHR geometry = mGeometry;
    geometry.geometry.instances.data.deviceAddress =
        mInstanceBuffers[frameIndex]->GetDeviceAddress();

    VkAccelerationStructureBuildGeometryInfoKHR buildInfo = mBuildInfo;
    const b8 canUpdate = mBuiltOnce && instanceCount == mLastBuiltCount;
    buildInfo.mode = canUpdate
                         ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR
                         : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    buildInfo.srcAccelerationStructure =
        canUpdate ? mAccelerationStructure : VK_NULL_HANDLE;
    buildInfo.dstAccelerationStructure = mAccelerationStructure;
    buildInfo.pGeometries = &geometry;
    buildInfo.scratchData.deviceAddress = mScratchBuffer->GetDeviceAddress();

    VkAccelerationStructureBuildRangeInfoKHR buildRangeInfo{
        .primitiveCount = instanceCount,
        .primitiveOffset = 0,
        .firstVertex = 0,
        .transformOffset = 0,
    };
    const VkAccelerationStructureBuildRangeInfoKHR *pBuildRangeInfos =
        &buildRangeInfo;

    // Ensure prior RT/shader reads of the TLAS complete before in-place refit
    // and host writes to the instance buffer are visible to the AS builder.
    VkMemoryBarrier2 inputBarrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_HOST_BIT |
                        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR |
                        VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        .srcAccessMask = VK_ACCESS_2_HOST_WRITE_BIT |
                         VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR |
                         VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
        .dstStageMask =
            VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                         VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR |
                         VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
    };

    VkDependencyInfo inputDependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &inputBarrier,
    };

    vkCmdPipelineBarrier2(commandBuffer, &inputDependency);
    vkCmdBuildAccelerationStructuresKHR(commandBuffer, 1, &buildInfo,
                                        &pBuildRangeInfos);
    InsertAccelerationStructureBuildBarrier(commandBuffer);

    mBuiltOnce = true;
    mLastBuiltCount = instanceCount;
}

void VkTopLevelAccelerationStructure::UpdateInstances(
    const AccelerationStructureInstance *instances, u32 count) {
    const u32 clampedCount = WriteInstances(instances, count, 0);
    if (clampedCount == 0) {
        return;
    }

    mCore->SubmitInstantCommand([&](::VkCommandBuffer commandBuffer) {
        RecordBuildCommands(commandBuffer, clampedCount, 0);
    });
}

void VkTopLevelAccelerationStructure::RecordUpdateInstances(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const AccelerationStructureInstance *instances, u32 count, u32 frameIndex) {
    auto vkCmd = std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    if (!vkCmd) {
        UpdateInstances(instances, count);
        return;
    }

    const u32 clampedCount = WriteInstances(instances, count, frameIndex);
    if (clampedCount == 0) {
        return;
    }

    RecordBuildCommands(vkCmd->GetCommandBuffer(), clampedCount, frameIndex);
}

VkAccelerationStructureBuildSizesInfoKHR
VkTopLevelAccelerationStructure::CreateAccelerationStructure(
    const VkAccelerationStructureBuildGeometryInfoKHR &buildInfo,
    u32 primitiveCount) {
    VkAccelerationStructureBuildSizesInfoKHR sizeInfo{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR,
    };

    vkGetAccelerationStructureBuildSizesKHR(
        mCore->GetDevice(), VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &buildInfo, &primitiveCount, &sizeInfo);

    mTlasBuffer = std::make_unique<VkBuffer>(
        mCore, sizeInfo.accelerationStructureSize,
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        0, 0, 0, nullptr, "VkTopLevelAccelerationStructure_tlas");

    VkAccelerationStructureCreateInfoKHR createInfo{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
        .buffer = mTlasBuffer->GetBuffer(),
        .size = sizeInfo.accelerationStructureSize,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
    };

    VK_CHECK(vkCreateAccelerationStructureKHR(
        mCore->GetDevice(), &createInfo, nullptr, &mAccelerationStructure));

    return sizeInfo;
}

void VkTopLevelAccelerationStructure::BuildAccelerationStructure(
    const VkAccelerationStructureBuildSizesInfoKHR &sizeInfo,
    VkAccelerationStructureBuildGeometryInfoKHR buildInfo, u32 instanceCount) {
    (void)sizeInfo;
    const b8 canUpdate = mBuiltOnce && instanceCount == mLastBuiltCount;
    buildInfo.mode = canUpdate
                         ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR
                         : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    buildInfo.srcAccelerationStructure =
        canUpdate ? mAccelerationStructure : VK_NULL_HANDLE;
    buildInfo.dstAccelerationStructure = mAccelerationStructure;
    buildInfo.pGeometries = &mGeometry;
    buildInfo.scratchData.deviceAddress = mScratchBuffer->GetDeviceAddress();

    mCore->SubmitInstantCommand([&](::VkCommandBuffer commandBuffer) {
        VkAccelerationStructureBuildRangeInfoKHR buildRangeInfo{
            .primitiveCount = instanceCount,
            .primitiveOffset = 0,
            .firstVertex = 0,
            .transformOffset = 0,
        };

        const VkAccelerationStructureBuildRangeInfoKHR *pBuildRangeInfos =
            &buildRangeInfo;

        VkMemoryBarrier2 inputBarrier{
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
            .srcAccessMask = VK_ACCESS_2_HOST_WRITE_BIT,
            .dstStageMask =
                VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
            .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                             VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR,
        };

        VkDependencyInfo inputDependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1,
            .pMemoryBarriers = &inputBarrier,
        };

        vkCmdPipelineBarrier2(commandBuffer, &inputDependency);

        vkCmdBuildAccelerationStructuresKHR(commandBuffer, 1, &buildInfo,
                                            &pBuildRangeInfos);

        InsertAccelerationStructureBuildBarrier(commandBuffer);
    });

    mBuiltOnce = true;
    mLastBuiltCount = instanceCount;
}
} // namespace SnowEngine::Vulkan