#pragma once

#include <map>
#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "VkBuffers.h"
#include "VkCore.h"
#include "VkGraphicsPipeline.h"

namespace SnowEngine {
class VkGraphicsPipeline;

class VkImageSampler {
public:
    VkImageSampler(std::shared_ptr<VkCore> vkCore);
    ~VkImageSampler();

    VkSampler Sampler() const { return mSampler; }

private:
    void CreateSampler();

    std::shared_ptr<VkCore> mVkCore;
    VkSampler mSampler;
};

class VkDescriptorSet {
public:
    VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                    VkGraphicsPipeline *pipeline, uint32_t setIndex,
                    uint32_t count);
    ~VkDescriptorSet();

    ::VkDescriptorSet DescriptorSet(uint32_t index) const {
        return mDescriptorSets[index];
    }
    uint32_t SetIndex() const { return mSetIndex; }
    VkGraphicsPipeline *Pipeline() const { return mPipeline; }

    template <typename T>
    void BindUniformBuffer(uint32_t binding, VkUniformBuffer<T> *buffer,
                           uint32_t frameIndex, VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = buffer->Buffer();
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

        vkUpdateDescriptorSets(mVkCore->Device(), 1, &descriptorWrite, 0,
                               nullptr);
    }

    template <typename T>
    void BindUniformBuffer(const std::string &binding,
                           VkUniformBuffer<T> *buffer, uint32_t frameIndex,
                           VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) {
        auto it = mBindingMap.find(binding);
        if (it == mBindingMap.end()) {
            LOG_WARNING("Binding not found for uniform: {}", binding);
            return;
        }

        uint32_t bindingIndex = it->second;
        BindUniformBuffer(bindingIndex, buffer, frameIndex, offset, range);
    }

    void BindImage(uint32_t binding, VkImage *image, VkImageSampler *sampler,
                   uint32_t frameIndex);
    void BindImage(const std::string &binding, VkImage *image,
                   VkImageSampler *sampler, uint32_t frameIndex);

private:
    void CreateDescriptorPool(uint32_t count);
    void CreateDescriptorSets(uint32_t count);
    void CreateBindingMap();

    std::shared_ptr<VkCore> mVkCore;
    VkGraphicsPipeline *mPipeline;

    uint32_t mSetIndex;
    std::map<std::string, uint32_t> mBindingMap;
    std::vector<::VkDescriptorSet> mDescriptorSets;
    VkDescriptorPool mDescriptorPool;
};
} // namespace SnowEngine