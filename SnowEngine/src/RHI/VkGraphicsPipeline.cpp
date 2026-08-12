#include "VkGraphicsPipeline.h"

#include "VkBuffers.h"

namespace SnowEngine {
VkDescriptorSet::VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                                 std::shared_ptr<VkGraphicsPipeline> pipeline,
                                 uint32_t setIndex, uint32_t count)
    : mVkCore(vkCore), mPipeline(pipeline), mSetIndex(setIndex) {
    CreateDescriptorPool(count);
    CreateDescriptorSets(count);
    CreateBindingMap();
}

VkDescriptorSet::~VkDescriptorSet() {
    vkDestroyDescriptorPool(mVkCore->Device(), mDescriptorPool, nullptr);
}

void VkDescriptorSet::BindImage(uint32_t binding, VkImage *image,
                                VkImageSampler *sampler, uint32_t index) {
    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = image->Layout();
    imageInfo.imageView = image->ImageView();
    imageInfo.sampler = sampler->Sampler();

    VkWriteDescriptorSet descriptorWrite{};
    descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrite.dstSet = mDescriptorSets[index];
    descriptorWrite.dstBinding = binding;
    descriptorWrite.dstArrayElement = 0;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(mVkCore->Device(), 1, &descriptorWrite, 0, nullptr);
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
    const auto descriptorSetLayout = mPipeline->DescriptorSetLayout(mSetIndex);
    const auto descriptorSetLayoutBindings =
        mPipeline->DescriptorSetLayoutBindings(mSetIndex);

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

    VK_CHECK(vkCreateDescriptorPool(mVkCore->Device(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkDescriptorSet::CreateDescriptorSets(uint32_t count) {
    std::vector<::VkDescriptorSetLayout> layouts(count);
    for (uint32_t i = 0; i < count; ++i) {
        layouts[i] = mPipeline->DescriptorSetLayout(mSetIndex);
    }

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = mDescriptorPool;
    allocInfo.descriptorSetCount = count;
    allocInfo.pSetLayouts = layouts.data();

    mDescriptorSets.resize(count);
    VK_CHECK(vkAllocateDescriptorSets(mVkCore->Device(), &allocInfo,
                                      mDescriptorSets.data()));
}

void VkDescriptorSet::CreateBindingMap() {
    const auto descriptorSetLayoutBindings =
        mPipeline->DescriptorSetLayoutBindings(mSetIndex);

    for (const auto &[binding, layoutBinding] : descriptorSetLayoutBindings) {
        for (const auto &[name, bindingInfo] : mPipeline->BindingMap()) {
            if (bindingInfo.first == mSetIndex &&
                bindingInfo.second == binding) {
                mBindingMap[name] = binding;
                break;
            }
        }
    }
}

VkImageSampler::VkImageSampler(std::shared_ptr<VkCore> vkCore)
    : mVkCore(vkCore) {
    CreateSampler();
}

VkImageSampler::~VkImageSampler() {
    vkDestroySampler(mVkCore->Device(), mSampler, nullptr);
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

    VK_CHECK(
        vkCreateSampler(mVkCore->Device(), &samplerInfo, nullptr, &mSampler));
}

VkGraphicsPipeline::VkGraphicsPipeline(
    std::shared_ptr<VkCore> vkCore,
    const std::vector<std::shared_ptr<VkShader>> &shaders, VkExtent2D extent,
    std::shared_ptr<VkRenderPass> renderPass)
    : mVkCore(vkCore), mRenderPass(renderPass) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent);
}

VkGraphicsPipeline::~VkGraphicsPipeline() {
    for (const auto &descriptorSetLayout : mDescriptorSetLayouts) {
        vkDestroyDescriptorSetLayout(mVkCore->Device(), descriptorSetLayout,
                                     nullptr);
    }

    vkDestroyPipeline(mVkCore->Device(), mPipeline, nullptr);
    vkDestroyPipelineLayout(mVkCore->Device(), mPipelineLayout, nullptr);
}

void VkGraphicsPipeline::CreatePipelineLayout() {
    std::vector<VkPushConstantRange> pushConstantRanges;
    for (const auto &[name, range] : mPushConstantRanges) {
        pushConstantRanges.push_back(range.second);
    }

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount =
        static_cast<uint32_t>(mDescriptorSetLayouts.size());
    pipelineLayoutInfo.pSetLayouts = mDescriptorSetLayouts.data();
    pipelineLayoutInfo.pushConstantRangeCount =
        static_cast<uint32_t>(pushConstantRanges.size());
    pipelineLayoutInfo.pPushConstantRanges = pushConstantRanges.data();

    VK_CHECK(vkCreatePipelineLayout(mVkCore->Device(), &pipelineLayoutInfo,
                                    nullptr, &mPipelineLayout));
}

void VkGraphicsPipeline::CreateGraphicsPipeline(
    const std::vector<std::shared_ptr<VkShader>> &shaders, VkExtent2D extent) {
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    for (const auto &shader : shaders) {
        shaderStages.push_back(shader->PipelineShaderStageCreateInfo());
    }

    std::vector<VkDynamicState> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount =
        static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    VkVertexInputBindingDescription bindingDescription =
        Vertex::GetBindingDescription();

    std::array<VkVertexInputAttributeDescription, 3> attributeDescriptions =
        Vertex::GetAttributeDescriptions();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
    vertexInputInfo.vertexAttributeDescriptionCount =
        attributeDescriptions.size();
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = extent;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;
    rasterizer.depthBiasConstantFactor = 0.0f;
    rasterizer.depthBiasClamp = 0.0f;
    rasterizer.depthBiasSlopeFactor = 0.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.minSampleShading = 1.0f;
    multisampling.pSampleMask = nullptr;
    multisampling.alphaToCoverageEnable = VK_FALSE;
    multisampling.alphaToOneEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_TRUE;
    colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    colorBlendAttachment.dstColorBlendFactor =
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType =
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f;
    colorBlending.blendConstants[1] = 0.0f;
    colorBlending.blendConstants[2] = 0.0f;
    colorBlending.blendConstants[3] = 0.0f;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = shaderStages.size();
    pipelineInfo.pStages = shaderStages.data();
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = mPipelineLayout;
    pipelineInfo.renderPass = mRenderPass->RenderPass();
    pipelineInfo.subpass = 0;
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
    pipelineInfo.basePipelineIndex = -1;

    if (mRenderPass->HasDepthAttachment()) {
        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType =
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = VK_TRUE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.minDepthBounds = 0.0f;
        depthStencil.maxDepthBounds = 1.0f;
        depthStencil.stencilTestEnable = VK_FALSE;

        pipelineInfo.pDepthStencilState = &depthStencil;
    }

    VK_CHECK(vkCreateGraphicsPipelines(mVkCore->Device(), VK_NULL_HANDLE, 1,
                                       &pipelineInfo, nullptr, &mPipeline));
}

void VkGraphicsPipeline::MergeDescriptorSetLayoutBindings(
    const std::vector<std::shared_ptr<VkShader>> &shaders) {

    for (const auto &shader : shaders) {
        const auto &shaderBindings = shader->DescriptorSetLayoutBindings();
        for (const auto &[set, bindings] : shaderBindings) {
            for (const auto &[binding, layoutBinding] : bindings) {
                if (mDescriptorSetLayoutBindings[set].find(binding) ==
                    mDescriptorSetLayoutBindings[set].end()) {
                    mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
                } else {
                    LOG_ERROR("Descriptor set layout binding conflict for set "
                              "{} binding {}",
                              set, binding);
                }
            }
        }
    }
}

void VkGraphicsPipeline::CreateDescriptorSetLayouts() {
    mDescriptorSetLayouts.reserve(mDescriptorSetLayoutBindings.size());

    for (const auto &[set, bindings] : mDescriptorSetLayoutBindings) {
        std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
        for (const auto &[binding, layoutBinding] : bindings) {
            layoutBindings.push_back(layoutBinding);
        }

        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = static_cast<uint32_t>(layoutBindings.size());
        layoutInfo.pBindings = layoutBindings.data();

        VkDescriptorSetLayout descriptorSetLayout;
        VK_CHECK(vkCreateDescriptorSetLayout(mVkCore->Device(), &layoutInfo,
                                             nullptr, &descriptorSetLayout));
        mDescriptorSetLayouts.push_back(descriptorSetLayout);
    }
}

void VkGraphicsPipeline::MergeBindingMaps(
    const std::vector<std::shared_ptr<VkShader>> &shaders) {
    for (const auto &shader : shaders) {
        const auto &shaderBindingMap = shader->BindingMap();
        for (const auto &[name, setBinding] : shaderBindingMap) {
            if (mBindingMap.find(name) == mBindingMap.end()) {
                mBindingMap[name] = setBinding;
            } else {
                LOG_ERROR("Descriptor binding map conflict");
            }
        }
    }
}

void VkGraphicsPipeline::MergePushConstantRanges(
    const std::vector<std::shared_ptr<VkShader>> &shaders) {
    uint32_t currentOffset{0};
    for (const auto &shader : shaders) {
        const auto &shaderPushConstantRanges = shader->PushConstantRanges();
        for (const auto &[name, range] : shaderPushConstantRanges) {

            if (mPushConstantRanges.find(name) == mPushConstantRanges.end()) {
                VkPushConstantRange adjustedRange = range;
                adjustedRange.offset += currentOffset;

                mPushConstantRanges[name] = {shader->Stage(), adjustedRange};
                currentOffset += adjustedRange.size;
            } else {
                LOG_ERROR("Push constant range conflict for name: {}", name);
            }
        }
    }
}
} // namespace SnowEngine