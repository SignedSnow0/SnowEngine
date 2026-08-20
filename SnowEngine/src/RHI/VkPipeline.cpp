#include "VkPipeline.h"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkDescriptorSet.hpp"

namespace SnowEngine::Vulkan {
VkCullModeFlags ConvertCullMode(CullMode cullMode) {
    switch (cullMode) {
    case CullMode::None:
        return VK_CULL_MODE_NONE;
    case CullMode::Front:
        return VK_CULL_MODE_FRONT_BIT;
    case CullMode::Back:
        return VK_CULL_MODE_BACK_BIT;
    default:
        LOG_ERROR("Unhandled cull mode: {}", static_cast<int>(cullMode));
        return VK_CULL_MODE_NONE;
    }
};

VkFrontFace ConvertFrontFace(FrontFace frontFace) {
    switch (frontFace) {
    case FrontFace::Clockwise:
        return VK_FRONT_FACE_CLOCKWISE;
    case FrontFace::CounterClockwise:
        return VK_FRONT_FACE_COUNTER_CLOCKWISE;
    default:
        LOG_ERROR("Unhandled front face: {}", static_cast<int>(frontFace));
        return VK_FRONT_FACE_COUNTER_CLOCKWISE;
    }
};

VkCompareOp ConvertDepthTest(DepthTest depthTest) {
    switch (depthTest) {
    case DepthTest::None:
        return VK_COMPARE_OP_NEVER;
    case DepthTest::Less:
        return VK_COMPARE_OP_LESS;
    case DepthTest::LessEqual:
        return VK_COMPARE_OP_LESS_OR_EQUAL;
    case DepthTest::Greater:
        return VK_COMPARE_OP_GREATER;
    case DepthTest::GreaterEqual:
        return VK_COMPARE_OP_GREATER_OR_EQUAL;
    case DepthTest::Equal:
        return VK_COMPARE_OP_EQUAL;
    default:
        LOG_ERROR("Unhandled depth test: {}", static_cast<int>(depthTest));
        return VK_COMPARE_OP_NEVER;
    }
};

VkBool32 ConvertDepthWrite(DepthWrite depthWrite) {
    switch (depthWrite) {
    case DepthWrite::None:
        return VK_FALSE;
    case DepthWrite::Write:
        return VK_TRUE;
    default:
        LOG_ERROR("Unhandled depth write: {}", static_cast<int>(depthWrite));
        return VK_FALSE;
    }
}

VkPipeline::VkPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<const VkShader *> &shaders,
                       VkExtent2D extent, const VkRenderPass *renderPass,
                       const Settings &settings)
    : mVkCore(vkCore) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, renderPass, settings);
}

VkPipeline::~VkPipeline() {
    for (const auto &descriptorSetLayout : mDescriptorSetLayouts) {
        vkDestroyDescriptorSetLayout(mVkCore->GetDevice(), descriptorSetLayout,
                                     nullptr);
    }

    vkDestroyPipeline(mVkCore->GetDevice(), mPipeline, nullptr);
    vkDestroyPipelineLayout(mVkCore->GetDevice(), mPipelineLayout, nullptr);
}

void VkPipeline::Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const {
    ::VkCommandBuffer vkCommandBuffer =
        reinterpret_cast<VkCommandBuffer *>(commandBuffer.get())
            ->GetCommandBuffer();

    vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      mPipeline);

    VkViewport viewport{};
    viewport.x = static_cast<f32>(offset.x);
    viewport.y = static_cast<f32>(offset.y);
    viewport.width = static_cast<f32>(extent.x);
    viewport.height = static_cast<f32>(extent.y);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(vkCommandBuffer, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {static_cast<i32>(offset.x), static_cast<i32>(offset.y)};
    scissor.extent =
        VkExtent2D{static_cast<u32>(extent.x), static_cast<u32>(extent.y)};
    vkCmdSetScissor(vkCommandBuffer, 0, 1, &scissor);
}

void VkPipeline::BindDescriptorSet(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet) const {
    const auto &vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    const auto &vkDescriptorSet =
        std::dynamic_pointer_cast<VkDescriptorSet>(descriptorSet);

    ::VkDescriptorSet descriptorSetHandle = vkDescriptorSet->GetDescriptorSet(
        vkCommandBuffer->GetCurrentCommandBufferIndex());

    vkCmdBindDescriptorSets(vkCommandBuffer->GetCommandBuffer(),
                            VK_PIPELINE_BIND_POINT_GRAPHICS, mPipelineLayout,
                            vkDescriptorSet->SetIndex(), 1,
                            &descriptorSetHandle, 0, nullptr);
}

void VkPipeline::PushConstant(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::string &name, const void *data, u32 size) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    std::map<std::string, std::pair<VkShaderStageFlags, VkPushConstantRange>>
        pushConstantRanges = mPushConstantRanges;

    auto it = pushConstantRanges.find(name);
    if (it == pushConstantRanges.end()) {
        LOG_WARNING("Push constant not found: {}", name);
        return;
    }
    auto &[stageFlags, range] = it->second;

    if (size != range.size) {
        LOG_WARNING("Push constant size does not match defined range for: {}. "
                    "Defined size: {}, Pushed size: {}",
                    name, range.size, size);
    }

    vkCmdPushConstants(vkCommandBuffer->GetCommandBuffer(), mPipelineLayout,
                       stageFlags, range.offset, size, data);
}

void VkPipeline::CreatePipelineLayout() {
    std::vector<VkPushConstantRange> pushConstantRanges;
    for (const auto &[name, range] : mPushConstantRanges) {
        pushConstantRanges.push_back(range.second);
    }

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount =
        static_cast<u32>(mDescriptorSetLayouts.size());
    pipelineLayoutInfo.pSetLayouts = mDescriptorSetLayouts.data();
    pipelineLayoutInfo.pushConstantRangeCount =
        static_cast<u32>(pushConstantRanges.size());
    pipelineLayoutInfo.pPushConstantRanges = pushConstantRanges.data();

    VK_CHECK(vkCreatePipelineLayout(mVkCore->GetDevice(), &pipelineLayoutInfo,
                                    nullptr, &mPipelineLayout));
}

void VkPipeline::CreateGraphicsPipeline(
    const std::vector<const VkShader *> &shaders, VkExtent2D extent,
    const VkRenderPass *renderPass, const Settings &settings) {
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    for (const auto &shader : shaders) {
        shaderStages.push_back(reinterpret_cast<const VkShader *>(shader)
                                   ->GetPipelineShaderStageCreateInfo());
    }

    std::vector<VkDynamicState> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<u32>(dynamicStates.size());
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
    pipelineInfo.renderPass = renderPass->GetRenderPass();
    pipelineInfo.subpass = 0;
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
    pipelineInfo.basePipelineIndex = -1;

    if (renderPass->HasDepthAttachment()) {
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

void VkPipeline::MergeDescriptorSetLayoutBindings(
    const std::vector<const VkShader *> &shaders) {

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

void VkPipeline::CreateDescriptorSetLayouts() {
    mDescriptorSetLayouts.reserve(mDescriptorSetLayoutBindings.size());

    for (const auto &[set, bindings] : mDescriptorSetLayoutBindings) {
        std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
        for (const auto &[binding, layoutBinding] : bindings) {
            layoutBindings.push_back(layoutBinding);
        }

        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = static_cast<u32>(layoutBindings.size());
        layoutInfo.pBindings = layoutBindings.data();

        VkDescriptorSetLayout descriptorSetLayout;
        VK_CHECK(vkCreateDescriptorSetLayout(mVkCore->GetDevice(), &layoutInfo,
                                             nullptr, &descriptorSetLayout));
        mDescriptorSetLayouts.push_back(descriptorSetLayout);
    }
}

void VkPipeline::MergeBindingMaps(
    const std::vector<const VkShader *> &shaders) {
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

void VkPipeline::MergePushConstantRanges(
    const std::vector<const VkShader *> &shaders) {
    u32 currentOffset{0};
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

VkComputePipeline::VkComputePipeline(std::shared_ptr<VkCore> vkCore,
                                     const VkShader *shader)
    : VkPipeline(vkCore, shader->GetDescriptorSetLayoutBindings(),
                 shader->GetBindingMap()) {
    CreateDescriptorSetLayouts();

    CreatePipelineLayout();
    CreateComputePipeline(shader);
}

VkComputePipeline::~VkComputePipeline() {
    for (const auto &descriptorSetLayout : mDescriptorSetLayouts) {
        vkDestroyDescriptorSetLayout(mVkCore->GetDevice(), descriptorSetLayout,
                                     nullptr);
    }

    vkDestroyPipeline(mVkCore->GetDevice(), mPipeline, nullptr);
    vkDestroyPipelineLayout(mVkCore->GetDevice(), mPipelineLayout, nullptr);
}

void VkComputePipeline::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    ::VkCommandBuffer vkCommandBuffer =
        reinterpret_cast<VkCommandBuffer *>(commandBuffer.get())
            ->GetCommandBuffer();

    vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                      mPipeline);
}

void VkComputePipeline::BindDescriptorSet(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet) const {
    const auto &vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    const auto &vkDescriptorSet =
        std::dynamic_pointer_cast<VkDescriptorSet>(descriptorSet);

    ::VkDescriptorSet descriptorSetHandle = vkDescriptorSet->GetDescriptorSet(
        vkCommandBuffer->GetCurrentCommandBufferIndex());

    vkCmdBindDescriptorSets(vkCommandBuffer->GetCommandBuffer(),
                            VK_PIPELINE_BIND_POINT_COMPUTE, mPipelineLayout,
                            vkDescriptorSet->SetIndex(), 1,
                            &descriptorSetHandle, 0, nullptr);
}

void VkComputePipeline::Dispatch(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    uvec3 groupCount) const {
    ::VkCommandBuffer vkCommandBuffer =
        reinterpret_cast<VkCommandBuffer *>(commandBuffer.get())
            ->GetCommandBuffer();

    vkCmdDispatch(vkCommandBuffer, groupCount.x, groupCount.y, groupCount.z);
}

void VkComputePipeline::CreateComputePipeline(const VkShader *shader) {
    VkPipelineShaderStageCreateInfo shaderStageInfo =
        shader->GetPipelineShaderStageCreateInfo();

    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.stage = shaderStageInfo;
    pipelineInfo.layout = mPipelineLayout;

    VK_CHECK(vkCreateComputePipelines(mVkCore->GetDevice(), VK_NULL_HANDLE, 1,
                                      &pipelineInfo, nullptr, &mPipeline));
}
} // namespace SnowEngine::Vulkan