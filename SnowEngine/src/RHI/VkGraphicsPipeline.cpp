#include "VkGraphicsPipeline.hpp"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkDescriptorSet.hpp"

namespace SnowEngine::Vulkan {
VkCullModeFlags ConvertCullMode(VkGraphicsPipeline::CullMode cullMode) {
    switch (cullMode) {
    case VkGraphicsPipeline::CullMode::None:
        return VK_CULL_MODE_NONE;
    case VkGraphicsPipeline::CullMode::Front:
        return VK_CULL_MODE_FRONT_BIT;
    case VkGraphicsPipeline::CullMode::Back:
        return VK_CULL_MODE_BACK_BIT;
    default:
        LOG_ERROR("Unhandled cull mode: {}", static_cast<int>(cullMode));
        return VK_CULL_MODE_NONE;
    }
};

VkFrontFace ConvertFrontFace(VkGraphicsPipeline::FrontFace frontFace) {
    switch (frontFace) {
    case VkGraphicsPipeline::FrontFace::Clockwise:
        return VK_FRONT_FACE_CLOCKWISE;
    case VkGraphicsPipeline::FrontFace::CounterClockwise:
        return VK_FRONT_FACE_COUNTER_CLOCKWISE;
    default:
        LOG_ERROR("Unhandled front face: {}", static_cast<int>(frontFace));
        return VK_FRONT_FACE_COUNTER_CLOCKWISE;
    }
};

VkCompareOp ConvertDepthTest(VkGraphicsPipeline::DepthTest depthTest) {
    switch (depthTest) {
    case VkGraphicsPipeline::DepthTest::None:
        return VK_COMPARE_OP_NEVER;
    case VkGraphicsPipeline::DepthTest::Less:
        return VK_COMPARE_OP_LESS;
    case VkGraphicsPipeline::DepthTest::LessEqual:
        return VK_COMPARE_OP_LESS_OR_EQUAL;
    case VkGraphicsPipeline::DepthTest::Greater:
        return VK_COMPARE_OP_GREATER;
    case VkGraphicsPipeline::DepthTest::GreaterEqual:
        return VK_COMPARE_OP_GREATER_OR_EQUAL;
    case VkGraphicsPipeline::DepthTest::Equal:
        return VK_COMPARE_OP_EQUAL;
    default:
        LOG_ERROR("Unhandled depth test: {}", static_cast<int>(depthTest));
        return VK_COMPARE_OP_NEVER;
    }
};

VkBool32 ConvertDepthWrite(VkGraphicsPipeline::DepthWrite depthWrite) {
    switch (depthWrite) {
    case VkGraphicsPipeline::DepthWrite::None:
        return VK_FALSE;
    case VkGraphicsPipeline::DepthWrite::Write:
        return VK_TRUE;
    default:
        LOG_ERROR("Unhandled depth write: {}", static_cast<int>(depthWrite));
        return VK_FALSE;
    }
}

VkGraphicsPipeline::VkGraphicsPipeline(std::shared_ptr<VkCore> vkCore,
                                       const std::vector<VkShader *> &shaders,
                                       VkExtent2D extent,
                                       std::shared_ptr<VkRenderPass> renderPass,
                                       const Settings &settings)
    : mVkCore(vkCore), mRenderPass(renderPass) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, settings);
}

VkGraphicsPipeline::~VkGraphicsPipeline() {
    for (const auto &descriptorSetLayout : mDescriptorSetLayouts) {
        vkDestroyDescriptorSetLayout(mVkCore->GetDevice(), descriptorSetLayout,
                                     nullptr);
    }

    vkDestroyPipeline(mVkCore->GetDevice(), mPipeline, nullptr);
    vkDestroyPipelineLayout(mVkCore->GetDevice(), mPipelineLayout, nullptr);
}

void VkGraphicsPipeline::Bind(
    const std::shared_ptr<VkCommandBuffer> &commandBuffer, VkExtent2D extent,
    VkExtent2D offset) const {
    ::VkCommandBuffer vkCommandBuffer = commandBuffer->GetCommandBuffer();

    vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      mPipeline);

    VkViewport viewport{};
    viewport.x = static_cast<float>(offset.width);
    viewport.y = static_cast<float>(offset.height);
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(vkCommandBuffer, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {static_cast<int32_t>(offset.width),
                      static_cast<int32_t>(offset.height)};
    scissor.extent = extent;
    vkCmdSetScissor(vkCommandBuffer, 0, 1, &scissor);
}

void VkGraphicsPipeline::BindDescriptorSet(
    const std::shared_ptr<VkCommandBuffer> &commandBuffer,
    const std::shared_ptr<VkDescriptorSet> &descriptorSet) const {
    ::VkDescriptorSet descriptorSetHandle = descriptorSet->GetDescriptorSet(
        commandBuffer->GetCurrentCommandBufferIndex());

    vkCmdBindDescriptorSets(commandBuffer->GetCommandBuffer(),
                            VK_PIPELINE_BIND_POINT_GRAPHICS, mPipelineLayout,
                            descriptorSet->SetIndex(), 1, &descriptorSetHandle,
                            0, nullptr);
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

    VK_CHECK(vkCreatePipelineLayout(mVkCore->GetDevice(), &pipelineLayoutInfo,
                                    nullptr, &mPipelineLayout));
}

void VkGraphicsPipeline::CreateGraphicsPipeline(
    const std::vector<VkShader *> &shaders, VkExtent2D extent,
    const Settings &settings) {
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    for (const auto &shader : shaders) {
        shaderStages.push_back(shader->GetPipelineShaderStageCreateInfo());
    }

    std::vector<VkDynamicState> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount =
        static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    std::vector<VkVertexInputBindingDescription> bindingDescriptions =
        settings.VertexType->GetBindingDescriptions();

    std::vector<VkVertexInputAttributeDescription> attributeDescriptions =
        settings.VertexType->GetAttributeDescriptions();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = bindingDescriptions.size();
    vertexInputInfo.pVertexBindingDescriptions = bindingDescriptions.data();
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
    rasterizer.cullMode = ConvertCullMode(settings.CullMode);
    rasterizer.frontFace = ConvertFrontFace(settings.FrontFace);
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
    pipelineInfo.renderPass = mRenderPass->GetRenderPass();
    pipelineInfo.subpass = 0;
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
    pipelineInfo.basePipelineIndex = -1;

    if (mRenderPass->HasDepthAttachment()) {
        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType =
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = ConvertDepthWrite(settings.DepthWrite);
        depthStencil.depthCompareOp = ConvertDepthTest(settings.DepthTest);
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.minDepthBounds = 0.0f;
        depthStencil.maxDepthBounds = 1.0f;
        depthStencil.stencilTestEnable = VK_FALSE;

        pipelineInfo.pDepthStencilState = &depthStencil;
    }

    VK_CHECK(vkCreateGraphicsPipelines(mVkCore->GetDevice(), VK_NULL_HANDLE, 1,
                                       &pipelineInfo, nullptr, &mPipeline));
}

void VkGraphicsPipeline::MergeDescriptorSetLayoutBindings(
    const std::vector<VkShader *> &shaders) {

    for (const auto &shader : shaders) {
        const auto &shaderBindings = shader->GetDescriptorSetLayoutBindings();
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
        VK_CHECK(vkCreateDescriptorSetLayout(mVkCore->GetDevice(), &layoutInfo,
                                             nullptr, &descriptorSetLayout));
        mDescriptorSetLayouts.push_back(descriptorSetLayout);
    }
}

void VkGraphicsPipeline::MergeBindingMaps(
    const std::vector<VkShader *> &shaders) {
    for (const auto &shader : shaders) {
        const auto &shaderBindingMap = shader->GetBindingMap();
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
    const std::vector<VkShader *> &shaders) {
    uint32_t currentOffset{0};
    for (const auto &shader : shaders) {
        const auto &shaderPushConstantRanges = shader->GetPushConstantRanges();
        for (const auto &[name, range] : shaderPushConstantRanges) {

            if (mPushConstantRanges.find(name) == mPushConstantRanges.end()) {
                VkPushConstantRange adjustedRange = range;
                adjustedRange.offset += currentOffset;

                mPushConstantRanges[name] = {shader->GetStage(), adjustedRange};
                currentOffset += adjustedRange.size;
            } else {
                LOG_ERROR("Push constant range conflict for name: {}", name);
            }
        }
    }
}
} // namespace SnowEngine::Vulkan