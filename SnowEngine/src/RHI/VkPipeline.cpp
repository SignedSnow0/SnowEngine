#include "VkPipeline.h"

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkShader.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
std::shared_ptr<VkCommandBuffer>
GetVkCommandBuffer(const std::shared_ptr<CommandBuffer> &commandBuffer) {
    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    if (!vkCommandBuffer) {
        LOG_ERROR("Command buffer is not a Vulkan command buffer");
    }
    return vkCommandBuffer;
}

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
                       const PipelineSettings &settings,
                       const std::string &debugName)
    : mVkCore(vkCore) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, renderPass, {}, settings);
    SetDebugName(vkCore, VK_OBJECT_TYPE_PIPELINE, (u64)mPipeline, debugName);
}

VkPipeline::VkPipeline(std::shared_ptr<VkCore> vkCore,
                       const std::vector<const VkShader *> &shaders,
                       VkExtent2D extent, const DynamicRenderingInfo &formats,
                       const PipelineSettings &settings,
                       const std::string &debugName)
    : mVkCore(vkCore) {
    MergeDescriptorSetLayoutBindings(shaders);
    CreateDescriptorSetLayouts();

    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreatePipelineLayout();
    CreateGraphicsPipeline(shaders, extent, nullptr, formats, settings);
    SetDebugName(vkCore, VK_OBJECT_TYPE_PIPELINE, (u64)mPipeline, debugName);
}

VkPipeline::~VkPipeline() {
    vkDestroyPipeline(mVkCore->GetDevice(), mPipeline, nullptr);
    vkDestroyPipelineLayout(mVkCore->GetDevice(), mPipelineLayout, nullptr);

    for (const auto &descriptorSetLayout : mDescriptorSetLayouts) {
        vkDestroyDescriptorSetLayout(mVkCore->GetDevice(), descriptorSetLayout,
                                     nullptr);
    }
}

void VkPipeline::Bind(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      const uvec2 &extent, const uvec2 &offset) const {
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    vkCmdBindPipeline(vkCommandBuffer->GetCommandBuffer(),
                      VK_PIPELINE_BIND_POINT_GRAPHICS, mPipeline);

    VkViewport viewport{
        .x = static_cast<f32>(offset.x),
        .y = static_cast<f32>(extent.y - offset.y),
        .width = static_cast<f32>(extent.x),
        .height = -static_cast<f32>(extent.y),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };

    vkCmdSetViewport(vkCommandBuffer->GetCommandBuffer(), 0, 1, &viewport);

    VkRect2D scissor{
        .offset = {static_cast<i32>(offset.x), static_cast<i32>(offset.y)},
        .extent =
            VkExtent2D{static_cast<u32>(extent.x), static_cast<u32>(extent.y)},
    };

    vkCmdSetScissor(vkCommandBuffer->GetCommandBuffer(), 0, 1, &scissor);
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
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    auto it = mPushConstantRanges.find(name);
    if (it == mPushConstantRanges.end()) {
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

    u32 blendAttachmentCount = 1;
    if (!renderPass && !formats.ColorFormats.empty()) {
        blendAttachmentCount = static_cast<u32>(formats.ColorFormats.size());
    }
    std::vector<VkPipelineColorBlendAttachmentState> colorBlendAttachments(
        blendAttachmentCount, colorBlendAttachment);

    VkPipelineColorBlendStateCreateInfo colorBlending{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY,
        .attachmentCount = static_cast<u32>(colorBlendAttachments.size()),
        .pAttachments = colorBlendAttachments.data(),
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
            const b8 highestIsVariable =
                (bindingFlags.back() &
                 VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT) != 0;
            b8 variableBindingFound = false;
            for (auto it = bindingFlags.rbegin(); it != bindingFlags.rend();
                 ++it) {
                if (*it & VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT) {
                    if (variableBindingFound || !highestIsVariable) {
                        *it &=
                            ~VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
                    } else {
                        variableBindingFound = true;
                    }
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
                                     const VkShader *shader,
                                     const std::string &debugName)
    : VkPipeline(vkCore, shader->GetDescriptorSetLayoutBindings(),
                 shader->GetBindingMap()) {
    CreateDescriptorSetLayouts();

    for (const auto &[name, range] : shader->GetPushConstantRanges()) {
        mPushConstantRanges[name] = {shader->GetStage(), range};
    }

    CreatePipelineLayout();
    CreateComputePipeline(shader);
    SetDebugName(vkCore, VK_OBJECT_TYPE_PIPELINE, (u64)mPipeline, debugName);
}

void VkComputePipeline::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    vkCmdBindPipeline(vkCommandBuffer->GetCommandBuffer(),
                      VK_PIPELINE_BIND_POINT_COMPUTE, mPipeline);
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
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    vkCmdDispatch(vkCommandBuffer->GetCommandBuffer(), groupCount.x,
                  groupCount.y, groupCount.z);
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

VkRayTracingPipeline::VkRayTracingPipeline(
    std::shared_ptr<VkCore> vkCore,
    const std::vector<const VkShader *> &shaders, u32 maxRecursionDepth,
    const std::string &debugName)
    : VkPipeline(vkCore, {}, {}) {
    MergeDescriptorSetLayoutBindings(shaders);
    MergeBindingMaps(shaders);
    MergePushConstantRanges(shaders);

    CreateDescriptorSetLayouts();
    CreatePipelineLayout();

    CreateRayTracingPipeline(shaders, maxRecursionDepth);
    SetDebugName(vkCore, VK_OBJECT_TYPE_PIPELINE, (u64)mPipeline, debugName);
}

VkRayTracingPipeline::~VkRayTracingPipeline() = default;

void VkRayTracingPipeline::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    vkCmdBindPipeline(vkCommandBuffer->GetCommandBuffer(),
                      VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, mPipeline);
}

void VkRayTracingPipeline::BindDescriptorSet(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet) const {
    const auto &vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    const auto &vkDescriptorSet =
        std::dynamic_pointer_cast<VkDescriptorSet>(descriptorSet);

    ::VkDescriptorSet descriptorSetHandle = vkDescriptorSet->GetDescriptorSet(
        vkCommandBuffer->GetCurrentCommandBufferIndex());

    vkCmdBindDescriptorSets(vkCommandBuffer->GetCommandBuffer(),
                            VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR,
                            mPipelineLayout, vkDescriptorSet->SetIndex(), 1,
                            &descriptorSetHandle, 0, nullptr);
}

void VkRayTracingPipeline::TraceRays(
    const std::shared_ptr<CommandBuffer> &commandBuffer, u32 width, u32 height,
    u32 depth) const {
    const auto vkCommandBuffer = GetVkCommandBuffer(commandBuffer);
    if (!vkCommandBuffer) {
        return;
    }

    vkCmdTraceRaysKHR(vkCommandBuffer->GetCommandBuffer(), &mRaygenRegion,
                      &mMissRegion, &mHitRegion, &mCallableRegion, width,
                      height, depth);
}

static VkDeviceSize AlignUp(VkDeviceSize size, VkDeviceSize alignment) {
    return (size + alignment - 1) & ~(alignment - 1);
}

void VkRayTracingPipeline::CreateRayTracingPipeline(
    const std::vector<const VkShader *> &shaders, u32 maxRecursionDepth) {
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    std::vector<VkRayTracingShaderGroupCreateInfoKHR> raygenGroups;
    std::vector<VkRayTracingShaderGroupCreateInfoKHR> missGroups;
    std::vector<VkRayTracingShaderGroupCreateInfoKHR> hitGroups;
    std::vector<VkRayTracingShaderGroupCreateInfoKHR> callableGroups;

    for (const auto &shader : shaders) {
        u32 shaderIndex = static_cast<u32>(shaderStages.size());
        shaderStages.push_back(shader->GetPipelineShaderStageCreateInfo());

        VkRayTracingShaderGroupCreateInfoKHR group{
            .sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR,
            .generalShader = VK_SHADER_UNUSED_KHR,
            .closestHitShader = VK_SHADER_UNUSED_KHR,
            .anyHitShader = VK_SHADER_UNUSED_KHR,
            .intersectionShader = VK_SHADER_UNUSED_KHR,
        };

        switch (shader->GetStage()) {
        case VK_SHADER_STAGE_RAYGEN_BIT_KHR:
            group.type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
            group.generalShader = shaderIndex;
            raygenGroups.push_back(group);
            break;
        case VK_SHADER_STAGE_MISS_BIT_KHR:
            group.type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
            group.generalShader = shaderIndex;
            missGroups.push_back(group);
            break;
        case VK_SHADER_STAGE_CALLABLE_BIT_KHR:
            group.type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
            group.generalShader = shaderIndex;
            callableGroups.push_back(group);
            break;
        case VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR:
        case VK_SHADER_STAGE_ANY_HIT_BIT_KHR:
            group.type =
                VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR;
            if (shader->GetStage() == VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR) {
                group.closestHitShader = shaderIndex;
            } else {
                group.anyHitShader = shaderIndex;
            }
            hitGroups.push_back(group);
            break;
        case VK_SHADER_STAGE_INTERSECTION_BIT_KHR:
            group.type =
                VK_RAY_TRACING_SHADER_GROUP_TYPE_PROCEDURAL_HIT_GROUP_KHR;
            group.intersectionShader = shaderIndex;
            hitGroups.push_back(group);
            break;
        default:
            LOG_ERROR("Unsupported shader stage for ray tracing pipeline");
            break;
        }
    }

    std::vector<VkRayTracingShaderGroupCreateInfoKHR> groups;
    groups.insert(groups.end(), raygenGroups.begin(), raygenGroups.end());
    groups.insert(groups.end(), missGroups.begin(), missGroups.end());
    groups.insert(groups.end(), hitGroups.begin(), hitGroups.end());
    groups.insert(groups.end(), callableGroups.begin(), callableGroups.end());

    if (shaderStages.empty() || groups.empty()) {
        LOG_ERROR("Ray tracing pipeline requires at least one shader");
        return;
    }

    VkRayTracingPipelineCreateInfoKHR pipelineInfo{
        .sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR,
        .stageCount = static_cast<u32>(shaderStages.size()),
        .pStages = shaderStages.data(),
        .groupCount = static_cast<u32>(groups.size()),
        .pGroups = groups.data(),
        .maxPipelineRayRecursionDepth = std::max(maxRecursionDepth, 1u),
        .layout = mPipelineLayout,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };

    VK_CHECK(vkCreateRayTracingPipelinesKHR(
        mVkCore->GetDevice(), VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &pipelineInfo,
        nullptr, &mPipeline));

    CreateShaderBindingTable(groups, raygenGroups.size(), missGroups.size(),
                             hitGroups.size(), callableGroups.size());
}

void VkRayTracingPipeline::CreateShaderBindingTable(
    const std::vector<VkRayTracingShaderGroupCreateInfoKHR> &groups,
    u32 raygenGroupCount, u32 missGroupCount, u32 hitGroupCount,
    u32 callableGroupCount) {
    VkPhysicalDeviceRayTracingPipelinePropertiesKHR rayTracingProperties{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR,
    };

    VkPhysicalDeviceProperties2 deviceProperties{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        .pNext = &rayTracingProperties,
    };

    vkGetPhysicalDeviceProperties2(mVkCore->GetPhysicalDevice(),
                                   &deviceProperties);

    const VkDeviceSize handleSize = rayTracingProperties.shaderGroupHandleSize;
    const VkDeviceSize groupSize =
        AlignUp(handleSize, rayTracingProperties.shaderGroupHandleAlignment);
    const VkDeviceSize baseAlignment =
        rayTracingProperties.shaderGroupBaseAlignment;

    const VkDeviceSize entryStride = AlignUp(groupSize, baseAlignment);

    const VkDeviceSize raygenSize = entryStride * raygenGroupCount;
    const VkDeviceSize missSize = entryStride * missGroupCount;
    const VkDeviceSize hitSize = entryStride * hitGroupCount;
    const VkDeviceSize callableSize = entryStride * callableGroupCount;

    const VkDeviceSize sbtSize = raygenSize + missSize + hitSize + callableSize;

    mShaderBindingTableBuffer = std::make_unique<VkBuffer>(
        mVkCore, sbtSize,
        VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
            VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        0, baseAlignment, nullptr, "ShaderBindingTableBuffer");

    std::vector<u8> shaderGroupHandles(groups.size() * handleSize);
    VK_CHECK(vkGetRayTracingShaderGroupHandlesKHR(
        mVkCore->GetDevice(), mPipeline, 0, static_cast<u32>(groups.size()),
        shaderGroupHandles.size(), shaderGroupHandles.data()));

    void *mappedData = mShaderBindingTableBuffer->GetMappedData();

    auto copyGroupHandles = [&](u32 groupOffset, VkDeviceSize sbtOffset,
                                VkDeviceSize stride, u32 groupCount) {
        for (u32 i = 0; i < groupCount; i++) {
            memcpy(static_cast<u8 *>(mappedData) + sbtOffset + i * stride,
                   shaderGroupHandles.data() + (groupOffset + i) * handleSize,
                   handleSize);
        }
    };

    copyGroupHandles(0, 0, entryStride, raygenGroupCount);
    copyGroupHandles(raygenGroupCount, raygenSize, entryStride, missGroupCount);
    copyGroupHandles(raygenGroupCount + missGroupCount, raygenSize + missSize,
                     entryStride, hitGroupCount);
    copyGroupHandles(raygenGroupCount + missGroupCount + hitGroupCount,
                     raygenSize + missSize + hitSize, entryStride,
                     callableGroupCount);

    VkDeviceAddress deviceAddress =
        mShaderBindingTableBuffer->GetDeviceAddress();

    mRaygenRegion = {
        .deviceAddress = deviceAddress,
        .stride = raygenSize,
        .size = raygenSize,
    };

    mMissRegion = {
        .deviceAddress = deviceAddress + raygenSize,
        .stride = entryStride,
        .size = missSize,
    };

    mHitRegion = {
        .deviceAddress = deviceAddress + raygenSize + missSize,
        .stride = entryStride,
        .size = hitSize,
    };

    mCallableRegion = {
        .deviceAddress = deviceAddress + raygenSize + missSize + hitSize,
        .stride = entryStride,
        .size = callableSize,
    };
}
} // namespace SnowEngine::Vulkan