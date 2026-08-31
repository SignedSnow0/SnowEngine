#include "VkDescriptorSet.hpp"

#include "RHI/VkImage.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkSamplerAddressMode ConvertAddressMode(AddressMode addressMode) {
    switch (addressMode) {
    case AddressMode::Repeat:
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case AddressMode::MirroredRepeat:
        return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case AddressMode::ClampToEdge:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case AddressMode::ClampToBorder:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    default:
        LOG_ERROR("Unsupported address mode!");
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

VkFilter ConvertFilterMode(FilterMode filterMode) {
    switch (filterMode) {
    case FilterMode::Nearest:
        return VK_FILTER_NEAREST;
    case FilterMode::Linear:
        return VK_FILTER_LINEAR;
    default:
        LOG_ERROR("Unsupported filter mode!");
        return VK_FILTER_LINEAR;
    }
}

VkBorderColor ConvertBorderColor(BorderColor borderColor) {
    switch (borderColor) {
    case BorderColor::TransparentBlack:
        return VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    case BorderColor::OpaqueBlack:
        return VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    case BorderColor::OpaqueWhite:
        return VK_BORDER_COLOR_INT_OPAQUE_WHITE;
    default:
        LOG_ERROR("Unsupported border color!");
        return VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    }
}

VkCompareOp ConvertCompareOp(CompareOp compareOp) {
    switch (compareOp) {
    case CompareOp::Never:
        return VK_COMPARE_OP_NEVER;
    case CompareOp::Less:
        return VK_COMPARE_OP_LESS;
    case CompareOp::Equal:
        return VK_COMPARE_OP_EQUAL;
    case CompareOp::LessOrEqual:
        return VK_COMPARE_OP_LESS_OR_EQUAL;
    case CompareOp::Greater:
        return VK_COMPARE_OP_GREATER;
    case CompareOp::NotEqual:
        return VK_COMPARE_OP_NOT_EQUAL;
    case CompareOp::GreaterOrEqual:
        return VK_COMPARE_OP_GREATER_OR_EQUAL;
    case CompareOp::Always:
        return VK_COMPARE_OP_ALWAYS;
    default:
        LOG_ERROR("Unsupported compare operation!");
        return VK_COMPARE_OP_ALWAYS;
    }
}

VkImageSampler::VkImageSampler(std::shared_ptr<VkCore> vkCore,
                               AddressMode addressMode, FilterMode filterMode,
                               BorderColor borderColor, CompareOp compareOp)
    : mVkCore(vkCore) {
    CreateSampler(ConvertAddressMode(addressMode),
                  ConvertFilterMode(filterMode),
                  ConvertBorderColor(borderColor), ConvertCompareOp(compareOp));
}

VkImageSampler::~VkImageSampler() {
    vkDestroySampler(mVkCore->GetDevice(), mSampler, nullptr);
}

void VkImageSampler::CreateSampler(VkSamplerAddressMode addressMode,
                                   VkFilter filterMode,
                                   VkBorderColor borderColor,
                                   VkCompareOp compareOp) {
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = filterMode;
    samplerInfo.minFilter = filterMode;
    samplerInfo.addressModeU = addressMode;
    samplerInfo.addressModeV = addressMode;
    samplerInfo.addressModeW = addressMode;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.borderColor = borderColor;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable =
        compareOp == VK_COMPARE_OP_NEVER ? VK_FALSE : VK_TRUE;
    samplerInfo.compareOp = compareOp;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    VK_CHECK(vkCreateSampler(mVkCore->GetDevice(), &samplerInfo, nullptr,
                             &mSampler));
}

VkDescriptorSet::VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                                 const VkPipeline *pipeline, u32 setIndex,
                                 u32 count)
    : mVkCore(vkCore), mPipeline(pipeline), mSetIndex(setIndex) {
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
    const VkImage *vkImage =
        reinterpret_cast<const VkImage *>(texture->GetImage());
    const VkImageSampler *sampler =
        reinterpret_cast<const VkImageSampler *>(texture->GetSampler());

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = layout == ImageLayout::Undefined
                                ? vkImage->GetLayout()
                                : ConvertImageLayout(layout);
    imageInfo.imageView = mipLevel.has_value()
                              ? vkImage->GetMipImageView(mipLevel.value())
                              : vkImage->GetImageView();
    imageInfo.sampler = sampler->GetSampler();

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[frameIndex];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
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
    const VkImage *vkImage = reinterpret_cast<const VkImage *>(image);

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = layout == ImageLayout::Undefined
                                ? vkImage->GetLayout()
                                : ConvertImageLayout(layout);
    imageInfo.imageView = mipLevel.has_value()
                              ? vkImage->GetMipImageView(mipLevel.value())
                              : vkImage->GetImageView();
    imageInfo.sampler = VK_NULL_HANDLE;

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[frameIndex];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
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
    const VkUniformBuffer *vkBuffer =
        reinterpret_cast<const VkUniformBuffer *>(buffer);

    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = vkBuffer->GetBuffer();
    bufferInfo.offset = offset;
    bufferInfo.range = range;

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[frameIndex];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pBufferInfo = &bufferInfo;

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
    const VkStorageBuffer *vkBuffer =
        reinterpret_cast<const VkStorageBuffer *>(buffer);

    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = vkBuffer->GetBuffer();
    bufferInfo.offset = offset;
    bufferInfo.range = range;

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[frameIndex];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pBufferInfo = &bufferInfo;

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::CreateDescriptorPool(u32 count) {
    std::vector<VkDescriptorPoolSize> poolSizes;
    const auto descriptorSetLayout =
        mPipeline->GetDescriptorSetLayout(mSetIndex);
    const auto descriptorSetLayoutBindings =
        mPipeline->GetDescriptorSetLayoutBindings(mSetIndex);

    for (const auto &[binding, layoutBinding] : descriptorSetLayoutBindings) {
        VkDescriptorPoolSize poolSize{};
        poolSize.type = layoutBinding.descriptorType;
        poolSize.descriptorCount = layoutBinding.descriptorCount * count;

        poolSizes.push_back(poolSize);
    }

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<u32>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = count;

    VK_CHECK(vkCreateDescriptorPool(mVkCore->GetDevice(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkDescriptorSet::CreateDescriptorSets(u32 count) {
    std::vector<::VkDescriptorSetLayout> layouts(count);
    for (u32 i = 0; i < count; ++i) {
        layouts[i] = mPipeline->GetDescriptorSetLayout(mSetIndex);
    }

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = mDescriptorPool;
    allocInfo.descriptorSetCount = count;
    allocInfo.pSetLayouts = layouts.data();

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