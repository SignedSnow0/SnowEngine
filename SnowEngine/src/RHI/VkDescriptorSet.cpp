#include "VkDescriptorSet.hpp"

#include "RHI/VkGraphicsPipeline.hpp"

namespace SnowEngine::Vulkan {
VkImageSampler::VkImageSampler(std::shared_ptr<VkCore> vkCore)
    : mVkCore(vkCore) {
    CreateSampler();
}

VkImageSampler::~VkImageSampler() {
    vkDestroySampler(mVkCore->GetDevice(), mSampler, nullptr);
}

void VkImageSampler::CreateSampler() {
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    VK_CHECK(vkCreateSampler(mVkCore->GetDevice(), &samplerInfo, nullptr,
                             &mSampler));
}

VkDescriptorSet::VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                                 VkGraphicsPipeline *pipeline,
                                 uint32_t setIndex, uint32_t count)
    : mVkCore(vkCore), mPipeline(pipeline), mSetIndex(setIndex) {
    CreateDescriptorPool(count);
    CreateDescriptorSets(count);
    CreateBindingMap();
}

VkDescriptorSet::~VkDescriptorSet() {
    vkDestroyDescriptorPool(mVkCore->GetDevice(), mDescriptorPool, nullptr);
}

void VkDescriptorSet::BindImage(uint32_t binding, VkImage *image,
                                VkImageSampler *sampler, uint32_t index) {
    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = image->GetLayout();
    imageInfo.imageView = image->GetImageView();
    imageInfo.sampler = sampler->GetSampler();

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[index];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(mVkCore->GetDevice(), 1, &descriptorWrite, 0,
                           nullptr);
}

void VkDescriptorSet::BindImage(const std::string &binding, VkImage *image,
                                VkImageSampler *sampler, uint32_t index) {
    auto it = mBindingMap.find(binding);
    if (it == mBindingMap.end()) {
        LOG_WARNING("Binding not found for image: {}", binding);
        return;
    }

    uint32_t bindingIndex = it->second;
    BindImage(bindingIndex, image, sampler, index);
}

void VkDescriptorSet::CreateDescriptorPool(uint32_t count) {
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
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = count;

    VK_CHECK(vkCreateDescriptorPool(mVkCore->GetDevice(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkDescriptorSet::CreateDescriptorSets(uint32_t count) {
    std::vector<::VkDescriptorSetLayout> layouts(count);
    for (uint32_t i = 0; i < count; ++i) {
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