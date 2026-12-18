#include "VkDescriptorSet.h"

#include "RHI/VkAccelerationStructure.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"
#include "RHI/VkImage.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkDescriptorSet::VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                                 const VkPipeline *pipeline, u32 setIndex,
                                 u32 count, u32 maxVariableDescriptorCount)
    : mVkCore(vkCore), mPipeline(pipeline), mSetIndex(setIndex),
      mIsVariableDescriptorCount(pipeline->IsVariableIndexing(setIndex)),
      mMaxVariableDescriptorCount(maxVariableDescriptorCount) {
    CreateDescriptorPool(count);
    CreateDescriptorSets(count);
    CreateBindingMap();
}

VkDescriptorSet::~VkDescriptorSet() {
    vkDestroyDescriptorPool(mVkCore->GetDevice(), mDescriptorPool, nullptr);
}

void VkDescriptorSet::BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                                  ImageLayout layout,
                                  std::optional<u32> mipLevel) const {
    BindTexture(binding, 0, texture, frameIndex, layout, mipLevel);
}

void VkDescriptorSet::BindTexture(u32 binding, u32 arrayElement,
                                  Texture *texture, u32 frameIndex,
                                  ImageLayout layout,
                                  std::optional<u32> mipLevel) const {
    const auto *vkImage = dynamic_cast<const VkImage *>(texture->GetImage());
    const auto *sampler =
        dynamic_cast<const VkImageSampler *>(texture->GetSampler());

    if (!vkImage || !sampler) {
        LOG_ERROR("Texture is not backed by Vulkan image/sampler objects");
        return;
    }

    VkDescriptorImageInfo imageInfo{
        .sampler = sampler->GetSampler(),
        .imageView = mipLevel.has_value()
                         ? vkImage->GetMipImageView(mipLevel.value())
                         : vkImage->GetImageView(),
        .imageLayout = layout == ImageLayout::Undefined
                           ? vkImage->GetLayout()
                           : ConvertImageLayout(layout),
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = arrayElement,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &imageInfo,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindTexture(const std::string &binding, u32 arrayElement,
                                  Texture *texture, u32 frameIndex,
                                  ImageLayout layout,
                                  std::optional<u32> mipLevel) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for texture: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindTexture(bindingIndex, arrayElement, texture, frameIndex, layout,
                mipLevel);
}

b8 VkDescriptorSet::HasBinding(const std::string &binding) const {
    return mBindingMap.find(binding) != mBindingMap.end();
}

void VkDescriptorSet::BindTexture(const std::string &binding, Texture *texture,
                                  u32 frameIndex, ImageLayout layout,
                                  std::optional<u32> mipLevel) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for texture: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindTexture(bindingIndex, texture, frameIndex, layout, mipLevel);
}

void VkDescriptorSet::BindImage(u32 binding, Image *image, u32 frameIndex,
                                ImageLayout layout,
                                std::optional<u32> mipLevel) const {
    BindImage(binding, 0, image, frameIndex, layout, mipLevel);
}

void VkDescriptorSet::BindImage(u32 binding, u32 arrayElement, Image *image,
                                u32 frameIndex, ImageLayout layout,
                                std::optional<u32> mipLevel) const {
    const auto *vkImage = dynamic_cast<const VkImage *>(image);
    if (!vkImage) {
        LOG_ERROR("Image is not backed by a Vulkan image object");
        return;
    }

    VkDescriptorImageInfo imageInfo{
        .sampler = VK_NULL_HANDLE,
        .imageView = mipLevel.has_value()
                         ? vkImage->GetMipImageView(mipLevel.value())
                         : vkImage->GetImageView(),
        .imageLayout = layout == ImageLayout::Undefined
                           ? vkImage->GetLayout()
                           : ConvertImageLayout(layout),
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = arrayElement,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        .pImageInfo = &imageInfo,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindImage(const std::string &binding, u32 arrayElement,
                                Image *image, u32 frameIndex,
                                ImageLayout layout,
                                std::optional<u32> mipLevel) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for image: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindImage(bindingIndex, arrayElement, image, frameIndex, layout, mipLevel);
}

void VkDescriptorSet::BindImage(const std::string &binding, Image *image,
                                u32 frameIndex, ImageLayout layout,
                                std::optional<u32> mipLevel) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for image: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindImage(bindingIndex, image, frameIndex, layout, mipLevel);
}

void VkDescriptorSet::BindAccelerationStructure(
    u32 binding, const TopLevelAccelerationStructure *accelerationStructure,
    u32 frameIndex) const {
    BindAccelerationStructure(binding, 0, accelerationStructure, frameIndex);
}

void VkDescriptorSet::BindAccelerationStructure(
    const std::string &binding,
    const TopLevelAccelerationStructure *accelerationStructure,
    u32 frameIndex) const {
    BindAccelerationStructure(binding, 0, accelerationStructure, frameIndex);
}

void VkDescriptorSet::BindAccelerationStructure(
    const std::string &binding, u32 arrayElement,
    const TopLevelAccelerationStructure *accelerationStructure,
    u32 frameIndex) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for acceleration structure: {}",
                    binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindAccelerationStructure(bindingIndex, arrayElement, accelerationStructure,
                              frameIndex);
}

void VkDescriptorSet::BindAccelerationStructure(
    u32 binding, u32 arrayElement,
    const TopLevelAccelerationStructure *accelerationStructure,
    u32 frameIndex) const {
    VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
    if (!accelerationStructure) {
        LOG_ERROR("Cannot bind a null acceleration structure");
        return;
    }

    const auto *vkTopLevelAccelerationStructure =
        dynamic_cast<const VkTopLevelAccelerationStructure *>(
            accelerationStructure);
    if (!vkTopLevelAccelerationStructure) {
        LOG_ERROR("Acceleration structure is not a Vulkan acceleration "
                  "structure");
        return;
    }
    handle = vkTopLevelAccelerationStructure->GetAccelerationStructure();

    VkWriteDescriptorSetAccelerationStructureKHR accelerationStructureInfo{
        .sType =
            VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &handle,
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &accelerationStructureInfo,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = arrayElement,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindUniformBuffer(const std::string &binding,
                                        const UniformBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for uniform: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindUniformBuffer(bindingIndex, buffer, frameIndex, offset, range);
}

void VkDescriptorSet::BindUniformBuffer(u32 binding,
                                        const UniformBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    const auto *vkBuffer = static_cast<const VkUniformBuffer *>(buffer);

    VkDescriptorBufferInfo bufferInfo{
        .buffer = vkBuffer->GetBuffer(),
        .offset = offset,
        .range = range,
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pBufferInfo = &bufferInfo,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindStorageBuffer(const std::string &binding,
                                        const StorageBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for storage buffer: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindStorageBuffer(bindingIndex, buffer, frameIndex, offset, range);
}

void VkDescriptorSet::BindStorageBuffer(u32 binding,
                                        const StorageBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    BindStorageBuffer(binding, 0, buffer, frameIndex, offset, range);
}

void VkDescriptorSet::BindStorageBuffer(const std::string &binding,
                                        u32 descriptorIndex,
                                        const StorageBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for storage buffer: {}", binding);
        return;
    }

    u32 bindingIndex = it->second;
    BindStorageBuffer(bindingIndex, descriptorIndex, buffer, frameIndex, offset,
                      range);
}

void VkDescriptorSet::BindStorageBuffer(u32 binding, u32 descriptorIndex,
                                        const StorageBufferImpl *buffer,
                                        u32 frameIndex, VkDeviceSize offset,
                                        VkDeviceSize range) const {
    const auto *vkBuffer = static_cast<const VkStorageBuffer *>(buffer);

    VkDescriptorBufferInfo bufferInfo{
        .buffer = vkBuffer->GetBuffer(),
        .offset = offset,
        .range = range,
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = descriptorIndex,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pBufferInfo = &bufferInfo,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindIndirectBuffer(const std::string &binding,
                                         const IndirectBufferImpl *buffer,
                                         u32 frameIndex, VkDeviceSize offset,
                                         VkDeviceSize range) const {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for indirect buffer: {}", binding);
        return;
    }

    BindIndirectBuffer(it->second, buffer, frameIndex, offset, range);
}

void VkDescriptorSet::BindIndirectBuffer(u32 binding,
                                         const IndirectBufferImpl *buffer,
                                         u32 frameIndex, VkDeviceSize offset,
                                         VkDeviceSize range) const {
    const auto *vkBuffer = static_cast<const VkIndirectBuffer *>(buffer);

    VkDescriptorBufferInfo bufferInfo{
        .buffer = vkBuffer->GetBuffer(),
        .offset = offset,
        .range = range,
    };

    VkWriteDescriptorSet descriptorWrite{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = GetDescriptorSet(frameIndex),
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pBufferInfo = &bufferInfo,
    };

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::CreateDescriptorPool(u32 count) {
    const auto descriptorSetLayout =
        mPipeline->GetDescriptorSetLayout(mSetIndex);
    const auto descriptorSetLayoutBindings =
        mPipeline->GetDescriptorSetLayoutBindings(mSetIndex);

    std::vector<VkDescriptorPoolSize> poolSizes;
    poolSizes.reserve(descriptorSetLayoutBindings.size());
    for (const auto &[binding, layoutBinding] : descriptorSetLayoutBindings) {
        u32 descriptorCount = layoutBinding.descriptorCount;
        if (mIsVariableDescriptorCount && mMaxVariableDescriptorCount > 0 &&
            binding == descriptorSetLayoutBindings.rbegin()->first) {
            descriptorCount =
                std::min(descriptorCount, mMaxVariableDescriptorCount);
        }

        VkDescriptorPoolSize poolSize{
            .type = layoutBinding.descriptorType,
            .descriptorCount = descriptorCount * count,
        };

        poolSizes.push_back(poolSize);
    }

    VkDescriptorPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = count,
        .poolSizeCount = static_cast<u32>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };

    if (mPipeline->HasUpdateAfterBind(mSetIndex)) {
        poolInfo.flags |= VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    }

    VK_CHECK(vkCreateDescriptorPool(mVkCore->GetDevice(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkDescriptorSet::CreateDescriptorSets(u32 count) {
    std::vector<::VkDescriptorSetLayout> layouts(count);
    for (u32 i = 0; i < count; i++) {
        layouts[i] = mPipeline->GetDescriptorSetLayout(mSetIndex);
    }

    u32 variableDescriptorCount = mMaxVariableDescriptorCount;
    if (mIsVariableDescriptorCount) {
        const u32 maxAllowed =
            mPipeline->GetMaxVariableDescriptorCount(mSetIndex);
        if (variableDescriptorCount == 0) {
            variableDescriptorCount = maxAllowed;
        } else if (maxAllowed > 0 && variableDescriptorCount > maxAllowed) {
            LOG_WARNING("Requested variable descriptor count {} exceeds "
                        "layout limit {}; clamping.",
                        variableDescriptorCount, maxAllowed);
            variableDescriptorCount = maxAllowed;
        }
    }

    std::vector<u32> descriptorCounts(count, variableDescriptorCount);

    VkDescriptorSetVariableDescriptorCountAllocateInfo variableInfo{
        .sType =
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO,
        .descriptorSetCount = count,
        .pDescriptorCounts = descriptorCounts.data(),
    };

    VkDescriptorSetAllocateInfo allocInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .pNext = mIsVariableDescriptorCount ? &variableInfo : nullptr,
        .descriptorPool = mDescriptorPool,
        .descriptorSetCount = count,
        .pSetLayouts = layouts.data(),
    };

    mDescriptorSets.resize(count);
    VK_CHECK(vkAllocateDescriptorSets(mVkCore->GetDevice(), &allocInfo,
                                      mDescriptorSets.data()));
}

void VkDescriptorSet::CreateBindingMap() {
    const auto descriptorSetLayoutBindings =
        mPipeline->GetDescriptorSetLayoutBindings(mSetIndex);

    for (const auto &[binding, layoutBinding] : descriptorSetLayoutBindings) {
        for (const auto &[name, bindingInfo] : mPipeline->GetBindingMap()) {
            if (bindingInfo.first == mSetIndex &&
                bindingInfo.second == binding) {
                mBindingMap[name] = binding;
                break;
            }
        }
    }
}
} // namespace SnowEngine::Vulkan