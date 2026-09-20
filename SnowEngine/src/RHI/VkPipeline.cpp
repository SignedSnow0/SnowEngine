#include "VkPipeline.h"

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkShader.h"
#include "RHI/VkUtils.h"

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
                       const PipelineSettings &settings)
    : mVkCore(vkCore) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, renderPass, {}, settings);
}

VkPipeline::VkPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<const VkShader *> &shaders,
                       VkExtent2D extent, const DynamicRenderingInfo &formats,
                       const PipelineSettings &settings)
    : mVkCore(vkCore) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, nullptr, formats, settings);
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

    VkViewport viewport{
        .x = static_cast<f32>(offset.x),
        .y = static_cast<f32>(extent.y - offset.y),
        .width = static_cast<f32>(extent.x),
        .height = -static_cast<f32>(extent.y),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };

    vkCmdSetViewport(vkCommandBuffer, 0, 1, &viewport);

    VkRect2D scissor{
        .offset = {static_cast<i32>(offset.x), static_cast<i32>(offset.y)},
        .extent =
            VkExtent2D{static_cast<u32>(extent.x), static_cast<u32>(extent.y)},
    };

    vkCmdSetScissor(vkCommandBuffer, 0, 1, &scissor);
}

void VkPipeline::DrawMeshTasks(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    uvec3 groupCount) const {
    ::VkCommandBuffer vkCommandBuffer =
        reinterpret_cast<VkCommandBuffer *>(commandBuffer.get())
            ->GetCommandBuffer();

    vkCmdDrawMeshTasksEXT(vkCommandBuffer, groupCount.x, groupCount.y,
                          groupCount.z);
}

void VkPipeline::BindDescriptorSet(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet, u32 frameIndex) const {
    const auto &vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    const auto &vkDescriptorSet =
        std::dynamic_pointer_cast<VkDescriptorSet>(descriptorSet);

    ::VkDescriptorSet descriptorSetHandle =
        vkDescriptorSet->GetDescriptorSet(frameIndex);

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

b8 VkPipeline::IsVariableIndexing(u32 setIndex) const {
    auto it = mDescriptorSetBindingFlags.find(setIndex);
    if (it == mDescriptorSetBindingFlags.end()) {
        return false;
    }

    for (const auto &[binding, flags] : it->second) {
        if (flags & VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT) {
            return true;
        }
    }

    return false;
}

u32 VkPipeline::GetMaxVariableDescriptorCount(u32 setIndex) const {
    const auto &bindingsIt = mDescriptorSetLayoutBindings.find(setIndex);
    const auto &flagsIt = mDescriptorSetBindingFlags.find(setIndex);
    if (bindingsIt == mDescriptorSetLayoutBindings.end() ||
        flagsIt == mDescriptorSetBindingFlags.end()) {
        return 0;
    }

    for (const auto &[binding, flags] : flagsIt->second) {
        if (flags & VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT) {
            auto layoutBinding = bindingsIt->second.find(binding);
            if (layoutBinding != bindingsIt->second.end()) {
                return layoutBinding->second.descriptorCount;
            }
        }
    }

    return 0;
}

b8 VkPipeline::HasUpdateAfterBind(u32 setIndex) const {
    auto it = mDescriptorSetBindingFlags.find(setIndex);
    if (it == mDescriptorSetBindingFlags.end()) {
        return false;
    }

    for (const auto &[binding, flags] : it->second) {
        if (flags & VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT) {
            return true;
        }
    }

    return false;
}

void VkPipeline::CreatePipelineLayout() {
    std::vector<VkPushConstantRange> pushConstantRanges;
    for (const auto &[name, range] : mPushConstantRanges) {
        pushConstantRanges.push_back(range.second);
    }

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = static_cast<u32>(mDescriptorSetLayouts.size()),
        .pSetLayouts = mDescriptorSetLayouts.data(),
        .pushConstantRangeCount = static_cast<u32>(pushConstantRanges.size()),
        .pPushConstantRanges = pushConstantRanges.data(),
    };

    VK_CHECK(vkCreatePipelineLayout(mVkCore->GetDevice(), &pipelineLayoutInfo,
                                    nullptr, &mPipelineLayout));
}

void VkPipeline::CreateGraphicsPipeline(
    const std::vector<const VkShader *> &shaders, VkExtent2D extent,
    const VkRenderPass *renderPass, const DynamicRenderingInfo &formats,
    const PipelineSettings &settings) {
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    b8 hasMeshShader = VK_FALSE;
    for (const auto &shader : shaders) {
        const auto *vkShader = reinterpret_cast<const VkShader *>(shader);
        shaderStages.push_back(vkShader->GetPipelineShaderStageCreateInfo());
        if (vkShader->GetStage() == VK_SHADER_STAGE_MESH_BIT_NV) {
            hasMeshShader = VK_TRUE;
        }
    }

    std::vector<VkDynamicState> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};

    VkPipelineDynamicStateCreateInfo dynamicState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<u32>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
    };

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .primitiveRestartEnable = VK_FALSE,
    };

    std::vector<VkVertexInputBindingDescription> bindingDescriptions =
        GetBindingDescriptions(settings.VertexDescription);

    std::vector<VkVertexInputAttributeDescription> attributeDescriptions =
        GetAttributeDescriptions(settings.VertexDescription);

    if (!hasMeshShader) {
        vertexInputInfo.vertexBindingDescriptionCount =
            bindingDescriptions.size();
        vertexInputInfo.pVertexBindingDescriptions = bindingDescriptions.data();
        vertexInputInfo.vertexAttributeDescriptionCount =
            attributeDescriptions.size();
        vertexInputInfo.pVertexAttributeDescriptions =
            attributeDescriptions.data();
    }

    VkViewport viewport{
        .x = 0.0f,
        .y = 0.0f,
        .width = static_cast<f32>(extent.width),
        .height = static_cast<f32>(-extent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };

    VkRect2D scissor{
        .offset = {0, 0},
        .extent = extent,
    };

    VkPipelineViewportStateCreateInfo viewportState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .pViewports = &viewport,
        .scissorCount = 1,
        .pScissors = &scissor,
    };

    VkPipelineRasterizationStateCreateInfo rasterizer{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = ConvertCullMode(settings.CullMode),
        .frontFace = ConvertFrontFace(settings.FrontFace),
        .depthBiasEnable = VK_FALSE,
        .depthBiasConstantFactor = 0.0f,
        .depthBiasClamp = 0.0f,
        .depthBiasSlopeFactor = 0.0f,
        .lineWidth = 1.0f,
    };

    VkPipelineMultisampleStateCreateInfo multisampling{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .sampleShadingEnable = VK_FALSE,
        .minSampleShading = 1.0f,
        .pSampleMask = nullptr,
        .alphaToCoverageEnable = VK_FALSE,
        .alphaToOneEnable = VK_FALSE,
    };

    VkPipelineColorBlendAttachmentState colorBlendAttachment{
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };

    VkPipelineColorBlendStateCreateInfo colorBlending{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY,
        .attachmentCount = 1,
        .pAttachments = &colorBlendAttachment,
        .blendConstants = {0.0f, 0.0f, 0.0f, 0.0f},
    };

    VkPipelineRenderingCreateInfo renderingInfo{};
    if (!renderPass) {
        renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingInfo.colorAttachmentCount =
            static_cast<u32>(formats.ColorFormats.size());
        renderingInfo.pColorAttachmentFormats = formats.ColorFormats.data();
        renderingInfo.depthAttachmentFormat = formats.DepthFormat;
        renderingInfo.stencilAttachmentFormat = formats.StencilFormat;
    }

    VkPipelineDepthStencilStateCreateInfo depthStencil{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = ConvertDepthWrite(settings.DepthWrite),
        .depthCompareOp = ConvertDepthTest(settings.DepthTest),
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
        .minDepthBounds = 0.0f,
        .maxDepthBounds = 1.0f,
    };

    b8 hadDepthAttachment = formats.DepthFormat != VK_FORMAT_UNDEFINED ||
                            (renderPass && renderPass->HasDepthAttachment());
    VkGraphicsPipelineCreateInfo pipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = !renderPass ? &renderingInfo : nullptr,
        .stageCount = static_cast<u32>(shaderStages.size()),
        .pStages = shaderStages.data(),
        .pVertexInputState = hasMeshShader ? VK_NULL_HANDLE : &vertexInputInfo,
        .pInputAssemblyState = hasMeshShader ? VK_NULL_HANDLE : &inputAssembly,
        .pViewportState = &viewportState,
        .pRasterizationState = &rasterizer,
        .pMultisampleState = &multisampling,
        .pDepthStencilState = hadDepthAttachment ? &depthStencil : nullptr,
        .pColorBlendState = &colorBlending,
        .pDynamicState = &dynamicState,
        .layout = mPipelineLayout,
        .renderPass = renderPass ? renderPass->GetRenderPass() : VK_NULL_HANDLE,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };

    VK_CHECK(vkCreateGraphicsPipelines(mVkCore->GetDevice(), VK_NULL_HANDLE, 1,
                                       &pipelineInfo, nullptr, &mPipeline));
}

void VkPipeline::MergeDescriptorSetLayoutBindings(
    const std::vector<const VkShader *> &shaders) {

    for (const auto &shader : shaders) {
        const auto &shaderBindings = shader->GetDescriptorSetLayoutBindings();
        const auto &setBindingFlags = shader->GetDescriptorSetBindingFlags();

        for (const auto &[set, bindings] : shaderBindings) {
            for (const auto &[binding, layoutBinding] : bindings) {
                if (!mDescriptorSetLayoutBindings[set].contains(binding)) {
                    mDescriptorSetLayoutBindings[set][binding] = layoutBinding;

                    if (setBindingFlags.contains(set) &&
                        setBindingFlags.at(set).contains(binding)) {
                        mDescriptorSetBindingFlags[set][binding] =
                            setBindingFlags.at(set).at(binding);
                    }
                } else {
                    if (mDescriptorSetLayoutBindings[set][binding]
                            .descriptorType != layoutBinding.descriptorType) {
                        LOG_ERROR(
                            "Descriptor set layout binding conflict for set "
                            "{} binding {}: descriptor type mismatch",
                            set, binding);

                        continue;
                    }

                    mDescriptorSetLayoutBindings[set][binding].stageFlags |=
                        layoutBinding.stageFlags;

                    if (setBindingFlags.contains(set) &&
                        setBindingFlags.at(set).contains(binding)) {
                        mDescriptorSetBindingFlags[set][binding] |=
                            setBindingFlags.at(set).at(binding);
                    }
                }
            }
        }
    }
}

void VkPipeline::CreateDescriptorSetLayouts() {
    if (mDescriptorSetLayoutBindings.empty()) {
        return;
    }

    const u32 maxSetIndex = mDescriptorSetLayoutBindings.rbegin()->first;
    mDescriptorSetLayouts.resize(maxSetIndex + 1, VK_NULL_HANDLE);

    for (const auto &[set, bindings] : mDescriptorSetLayoutBindings) {
        std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
        std::vector<VkDescriptorBindingFlags> bindingFlags;
        layoutBindings.reserve(bindings.size());
        bindingFlags.reserve(bindings.size());

        const auto &setFlagsIt = mDescriptorSetBindingFlags.find(set);
        const auto *setFlags = setFlagsIt == mDescriptorSetBindingFlags.end()
                                   ? nullptr
                                   : &setFlagsIt->second;

        b8 hasUpdateAfterBind = false;
        for (const auto &[binding, layoutBinding] : bindings) {
            layoutBindings.push_back(layoutBinding);

            VkDescriptorBindingFlags flags = 0;
            if (setFlags != nullptr) {
                auto flagsIt = setFlags->find(binding);
                if (flagsIt != setFlags->end()) {
                    flags = flagsIt->second;
                }
            }
            bindingFlags.push_back(flags);

            if (flags & VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT) {
                hasUpdateAfterBind = true;
            }
        }

        if (!bindingFlags.empty()) {
            b8 variableBindingFound = false;
            for (auto it = bindingFlags.rbegin(); it != bindingFlags.rend();
                 ++it) {
                if (*it & VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT) {
                    if (variableBindingFound) {
                        *it &=
                            ~VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
                    }
                    variableBindingFound = true;
                }
            }

            u32 bindingIndex = 0;
            for (const auto &[binding, layoutBinding] : bindings) {
                mDescriptorSetBindingFlags[set][binding] =
                    bindingFlags[bindingIndex++];
            }
        }

        VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsInfo{
            .sType =
                VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .bindingCount = static_cast<u32>(layoutBindings.size()),
            .pBindingFlags = bindingFlags.data(),
        };

        VkDescriptorSetLayoutCreateInfo layoutInfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .pNext = &bindingFlagsInfo,
            .flags =
                hasUpdateAfterBind
                    ? VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT
                    : VkDescriptorSetLayoutCreateFlags(0),
            .bindingCount = static_cast<u32>(layoutBindings.size()),
            .pBindings = layoutBindings.data(),
        };

        VkDescriptorSetLayout descriptorSetLayout;
        VK_CHECK(vkCreateDescriptorSetLayout(mVkCore->GetDevice(), &layoutInfo,
                                             nullptr, &descriptorSetLayout));
        mDescriptorSetLayouts[set] = descriptorSetLayout;
    }

    for (u32 set = 0; set < mDescriptorSetLayouts.size(); ++set) {
        if (mDescriptorSetLayouts[set] != VK_NULL_HANDLE) {
            continue;
        }

        VkDescriptorSetLayoutCreateInfo emptyLayoutInfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        };

        VkDescriptorSetLayout descriptorSetLayout;
        VK_CHECK(vkCreateDescriptorSetLayout(mVkCore->GetDevice(),
                                             &emptyLayoutInfo, nullptr,
                                             &descriptorSetLayout));
        mDescriptorSetLayouts[set] = descriptorSetLayout;
    }
}

void VkPipeline::MergeBindingMaps(
    const std::vector<const VkShader *> &shaders) {
    for (const auto &shader : shaders) {
        const auto &shaderBindingMap = shader->GetBindingMap();
        for (const auto &[name, setBinding] : shaderBindingMap) {
            mBindingMap[name] = setBinding;
        }
    }
}

void VkPipeline::MergePushConstantRanges(
    const std::vector<const VkShader *> &shaders) {
    for (const auto &shader : shaders) {
        for (const auto &[name, range] : shader->GetPushConstantRanges()) {
            if (mPushConstantRanges.find(name) == mPushConstantRanges.end()) {
                mPushConstantRanges[name] = {shader->GetStage(), range};
            } else {

                u32 oldOffset = mPushConstantRanges[name].second.offset;
                u32 oldSize = mPushConstantRanges[name].second.size;
                u32 newOffset = std::min(oldOffset, range.offset);
                u32 newEnd =
                    std::max(oldOffset + oldSize, range.offset + range.size);

                mPushConstantRanges[name].first |= shader->GetStage();
                mPushConstantRanges[name].second.stageFlags |= range.stageFlags;
                mPushConstantRanges[name].second.offset = newOffset;
                mPushConstantRanges[name].second.size = newEnd - newOffset;
            }
        }
    }
}

VkComputePipeline::VkComputePipeline(std::shared_ptr<VkCore> vkCore,
                                     const VkShader *shader)
    : VkPipeline(vkCore, shader->GetDescriptorSetLayoutBindings(),
                 shader->GetBindingMap()) {
    CreateDescriptorSetLayouts();

    for (const auto &[name, range] : shader->GetPushConstantRanges()) {
        mPushConstantRanges[name] = {shader->GetStage(), range};
    }

    CreatePipelineLayout();
    CreateComputePipeline(shader);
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

    VkComputePipelineCreateInfo pipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = shaderStageInfo,
        .layout = mPipelineLayout,
    };

    VK_CHECK(vkCreateComputePipelines(mVkCore->GetDevice(), VK_NULL_HANDLE, 1,
                                      &pipelineInfo, nullptr, &mPipeline));
}
} // namespace SnowEngine::Vulkan