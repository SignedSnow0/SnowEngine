#include "VkAccelerationStructure.h"

#include <algorithm>
#include <vector>

#include "Core/Logger.h"
#include "Graphics/Renderer/Vertex.h"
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
    const VkBuffer *vertexBuffer = nullptr;
    if (input.VertexBuffer) {
        vertexBuffer =
            reinterpret_cast<const VkVertexBuffer *>(input.VertexBuffer);
    } else if (input.VertexStorageBuffer) {
        vertexBuffer = reinterpret_cast<const VkStorageBuffer *>(
            input.VertexStorageBuffer);
    }

    if (!vertexBuffer) {
        LOG_ERROR(
            "BLAS input requires a vertex buffer or a vertex storage buffer");
        return;
    }

    u32 vertexCount = input.VertexCount;
    if (vertexCount == 0) {
        if (input.VertexBuffer) {
            vertexCount = reinterpret_cast<const VkVertexBuffer *>(vertexBuffer)
                              ->GetCount();
        } else {
            LOG_ERROR("BLAS input requires a vertex count when using a storage "
                      "buffer");
            return;
        }
    }

    u32 vertexStride = input.VertexStride != 0
                           ? input.VertexStride
                           : GetVertexAttributeTypeSize(input.VertexFormat);

    const VkBuffer *indexBuffer = nullptr;
    if (input.IndexBuffer) {
        indexBuffer =
            reinterpret_cast<const VkIndexBuffer *>(input.IndexBuffer);
    } else if (input.IndexStorageBuffer) {
        indexBuffer =
            reinterpret_cast<const VkStorageBuffer *>(input.IndexStorageBuffer);
    }

    u32 indexCount = input.IndexCount;
    if (indexBuffer) {
        if (indexCount == 0) {
            if (input.IndexBuffer) {
                indexCount =
                    reinterpret_cast<const VkIndexBuffer *>(indexBuffer)
                        ->GetCount();
            } else {
                LOG_ERROR("BLAS input requires an index count when using a "
                          "storage buffer");
                return;
            }
        }
    }

    VkAccelerationStructureGeometryTrianglesDataKHR triangles{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
        .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
        .vertexData = {.deviceAddress = vertexBuffer->GetDeviceAddress()},
        .vertexStride = vertexStride,
        .maxVertex = std::max(vertexCount, 1u) - 1,
    };

    if (indexBuffer) {
        triangles.indexType = VK_INDEX_TYPE_UINT32;
        triangles.indexData = {.deviceAddress =
                                   indexBuffer->GetDeviceAddress()};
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

    u32 primitiveCount = indexBuffer ? indexCount / 3 : vertexCount / 3;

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

    mCore->SubmitInstantCommand([&](VkCommandBuffer commandBuffer) {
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
            .dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR,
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
    : mCore(core), mInstanceCount(instanceCount) {
    mInstanceBuffer = std::make_unique<VkBuffer>(
        mCore, sizeof(VkAccelerationStructureInstanceKHR) * instanceCount,
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        16, nullptr, "VkTopLevelAccelerationStructure_instanceBuffer");

    VkAccelerationStructureGeometryInstancesDataKHR instancesData{
        .sType =
            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
        .arrayOfPointers = VK_FALSE,
        .data =
            {
                .deviceAddress = mInstanceBuffer->GetDeviceAddress(),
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
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &mGeometry,
    };

    mSizeInfo = CreateAccelerationStructure(mBuildInfo, instanceCount);
}

VkTopLevelAccelerationStructure::~VkTopLevelAccelerationStructure() {
    vkDestroyAccelerationStructureKHR(mCore->GetDevice(),
                                      mAccelerationStructure, nullptr);
}

void VkTopLevelAccelerationStructure::UpdateInstances(
    const AccelerationStructureInstance *instances, u32 count) {
    if (count > mInstanceCount) {
        LOG_WARNING("Instance count exceeds reserved TLAS capacity");
    }

    if (!mInstanceBuffer->GetMappedData()) {
        LOG_ERROR("TLAS instance buffer is not mapped");
        return;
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

    memcpy(mInstanceBuffer->GetMappedData(), vkInstances.data(),
           sizeof(VkAccelerationStructureInstanceKHR) * clampedCount);

    if (clampedCount == 0) {
        return;
    }

    BuildAccelerationStructure(mSizeInfo, mBuildInfo, clampedCount);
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
    VkBuffer scratchBuffer(mCore, sizeInfo.buildScratchSize,
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                               VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                           0, 0, GetMinScratchOffsetAlignment(mCore), nullptr,
                           "VkTopLevelAccelerationStructure_scratch");

    buildInfo.dstAccelerationStructure = mAccelerationStructure;
    buildInfo.scratchData.deviceAddress = scratchBuffer.GetDeviceAddress();

    mCore->SubmitInstantCommand([&](VkCommandBuffer commandBuffer) {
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
            .dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR,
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
} // namespace SnowEngine::Vulkan