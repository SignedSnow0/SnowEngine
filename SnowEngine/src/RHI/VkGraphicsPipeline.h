#pragma once

#include <map>
#include <string>
#include <vector>

#include "VkCore.h"
#include "VkRenderPass.h"
#include "VkShader.h"

namespace SnowEngine {
template <typename T> class VkUniformBuffer;

class VkGraphicsPipeline;
class VkImageSampler;

class VkDescriptorSet {
public:
    VkDescriptorSet(VkCore *vkCore, VkGraphicsPipeline *pipeline,
                    uint32_t setIndex, uint32_t count);
    ~VkDescriptorSet();

    ::VkDescriptorSet DescriptorSet(uint32_t index) const {
        return mDescriptorSets[index];
    }

    template <typename T>
    void BindUniformBuffer(uint32_t binding, VkUniformBuffer<T> *buffer,
                           uint32_t index, VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = buffer->Buffer();
        bufferInfo.offset = offset;
        bufferInfo.range = range;

        VkWriteDescriptorSet descriptorWrite{};
        descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrite.dstSet = mDescriptorSets[index];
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
                           VkUniformBuffer<T> *buffer, uint32_t index,
                           VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) {
        auto it = mBindingMap.find(binding);
        if (it == mBindingMap.end()) {
            LOG_WARNING("Binding not found for uniform: {}", binding);
            return;
        }

        uint32_t bindingIndex = it->second;
        BindUniformBuffer(bindingIndex, buffer, index, offset, range);
    }

    void BindImage(uint32_t binding, VkImage *image, VkImageSampler *sampler,
                   uint32_t index);
    void BindImage(const std::string &binding, VkImage *image,
                   VkImageSampler *sampler, uint32_t index);

private:
    void CreateDescriptorPool(uint32_t count);
    void CreateDescriptorSets(uint32_t count);
    void CreateBindingMap();

    VkCore *mVkCore;
    VkGraphicsPipeline *mPipeline;

    uint32_t mSetIndex;
    std::map<std::string, uint32_t> mBindingMap;
    std::vector<::VkDescriptorSet> mDescriptorSets;
    VkDescriptorPool mDescriptorPool;
};

class VkImageSampler {
public:
    VkImageSampler(VkCore *vkCore);
    ~VkImageSampler();

    VkSampler Sampler() const { return mSampler; }

private:
    void CreateSampler();

    VkCore *mVkCore;
    VkSampler mSampler;
};

class VkGraphicsPipeline {
public:
    VkGraphicsPipeline(const std::vector<VkShader *> &shaders, VkCore *vkCore,
                       VkExtent2D extent, VkRenderPass *renderPass);
    ~VkGraphicsPipeline();

    ::VkPipeline Pipeline() const { return mPipeline; }
    VkPipelineLayout Layout() const { return mPipelineLayout; }
    VkDescriptorSetLayout DescriptorSetLayout(uint32_t setIndex) const {
        return mDescriptorSetLayouts.at(setIndex);
    }
    std::map<uint32_t, VkDescriptorSetLayoutBinding>
    DescriptorSetLayoutBindings(uint32_t setIndex) const {
        return mDescriptorSetLayoutBindings.at(setIndex);
    }
    std::map<std::string, std::pair<uint32_t, uint32_t>> BindingMap() const {
        return mBindingMap;
    }

private:
    void CreatePipelineLayout();
    void CreateGraphicsPipeline(const std::vector<VkShader *> &shaders);
    void
    MergeDescriptorSetLayoutBindings(const std::vector<VkShader *> &shaders);
    void MergeBindingMaps(const std::vector<VkShader *> &shaders);
    void CreateDescriptorSetLayouts();

    VkCore *mVkCore;
    VkRenderPass *mRenderPass;

    VkPipelineLayout mPipelineLayout;
    std::vector<VkDescriptorSetLayout> mDescriptorSetLayouts;
    std::map<uint32_t, std::map<uint32_t, VkDescriptorSetLayoutBinding>>
        mDescriptorSetLayoutBindings;
    std::map<std::string, std::pair<uint32_t, uint32_t>> mBindingMap;
    VkPipeline mPipeline;
    VkExtent2D mExtent;
};
} // namespace SnowEngine