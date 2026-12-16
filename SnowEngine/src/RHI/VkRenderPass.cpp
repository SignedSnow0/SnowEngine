#include "VkRenderPass.h"

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkImage.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkRenderPass::VkRenderPass(std::shared_ptr<VkCore> vkCore,
                           const std::vector<RenderPassAttachment> &attachments)
    : mVkCore(vkCore), mHasDepthAttachment(false) {
    std::vector<VkAttachmentDescription> attachmentDescriptions =
        CreateAttachmentDescriptions(attachments);
    SubpassAttachmentReferences attachmentRefs =
        CreateAttachmentReferences(attachments);
    std::vector<VkSubpassDependency> subpassDependencies =
        CreateSubpassDependencies(attachments);

    CreateRenderPass(attachmentDescriptions, attachmentRefs,
                     subpassDependencies);

    mHasDepthAttachment = attachmentRefs.hasDepthAttachment;
}

VkRenderPass::VkRenderPass(std::shared_ptr<VkCore> vkCore, VkFormat colorFormat,
                           VkFormat depthFormat)
    : mVkCore(vkCore), mHasDepthAttachment(depthFormat != VK_FORMAT_UNDEFINED) {
    CreateRenderPass(
        colorFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, depthFormat);
}

VkRenderPass::VkRenderPass(std::shared_ptr<VkCore> vkCore, VkImage *image,
                           VkImage *depthImage)
    : mVkCore(vkCore), mHasDepthAttachment(depthImage != nullptr) {
    CreateRenderPass(
        image->GetFormat(), image->GetLayout(), image->GetLayout(),
        VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        mHasDepthAttachment ? depthImage->GetFormat() : VK_FORMAT_UNDEFINED);
}

VkRenderPass::~VkRenderPass() {
    vkDestroyRenderPass(mVkCore->GetDevice(), mRenderPass, nullptr);
}

void VkRenderPass::Begin(const std::shared_ptr<CommandBuffer> &commandBuffer,
                         const std::shared_ptr<Framebuffer> &framebuffer,
                         const std::vector<ClearValue> &clearValues) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    std::shared_ptr<VkFramebuffer> vkFramebuffer =
        std::dynamic_pointer_cast<VkFramebuffer>(framebuffer);
    const auto *vkClearValues =
        reinterpret_cast<const VkClearValue *>(clearValues.data());

    VkRect2D renderArea{
        .offset = {0, 0},
        .extent =
            VkExtent2D{framebuffer->GetExtent().x, framebuffer->GetExtent().y},
    };

    VkRenderPassBeginInfo renderPassInfo{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = mRenderPass,
        .framebuffer = vkFramebuffer->GetFramebuffer(),
        .renderArea = renderArea,
        .clearValueCount = static_cast<u32>(clearValues.size()),
        .pClearValues = vkClearValues,
    };

    vkCmdBeginRenderPass(vkCommandBuffer->GetCommandBuffer(), &renderPassInfo,
                         VK_SUBPASS_CONTENTS_INLINE);
}

void VkRenderPass::End(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    vkCmdEndRenderPass(vkCommandBuffer->GetCommandBuffer());
}

std::vector<VkAttachmentDescription> VkRenderPass::CreateAttachmentDescriptions(
    const std::vector<RenderPassAttachment> &attachments) {
    std::vector<VkAttachmentDescription> attachmentDescriptions;
    attachmentDescriptions.reserve(attachments.size());

    for (const auto &attachment : attachments) {
        VkAttachmentDescription attachmentDescription{
            .format = ConvertImageFormat(attachment.Format),
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = ConvertImageLayout(attachment.Layout),
        };

        attachmentDescriptions.push_back(attachmentDescription);
    }

    return attachmentDescriptions;
}

SubpassAttachmentReferences VkRenderPass::CreateAttachmentReferences(
    const std::vector<RenderPassAttachment> &attachments) {
    SubpassAttachmentReferences refs;

    for (u32 i = 0; i < attachments.size(); ++i) {
        VkAttachmentReference reference{};
        reference.attachment = i;

        switch (attachments[i].Usage) {
        case AttachmentUsage::Color:
            reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            refs.colorReferences.push_back(reference);
            break;

        case AttachmentUsage::Depth:
        case AttachmentUsage::Stencil:
        case AttachmentUsage::DepthStencil:
            reference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            refs.depthReference = reference;
            refs.hasDepthAttachment = true;
            break;

        default:
            LOG_WARNING("Unknown attachment usage, defaulting to "
                        "VK_IMAGE_LAYOUT_UNDEFINED");
            reference.layout = VK_IMAGE_LAYOUT_UNDEFINED;
            break;
        }
    }

    return refs;
}

std::vector<VkSubpassDependency> VkRenderPass::CreateSubpassDependencies(
    const std::vector<RenderPassAttachment> &attachments) {
    std::vector<VkSubpassDependency> subpassDependencies;

    bool hasColor = false;
    bool hasDepth = false;

    for (const auto &attachment : attachments) {
        if (attachment.Usage == AttachmentUsage::Color) {
            hasColor = true;
        } else if (attachment.Usage == AttachmentUsage::Depth ||
                   attachment.Usage == AttachmentUsage::Stencil ||
                   attachment.Usage == AttachmentUsage::DepthStencil) {
            hasDepth = true;
        }
    }

    VkSubpassDependency inbound{
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,
        .srcStageMask = 0,
        .dstStageMask = 0,
        .srcAccessMask = 0,
        .dstAccessMask = 0,
    };

    if (hasColor) {
        inbound.srcStageMask |= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        inbound.dstStageMask |= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        inbound.dstAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    }

    if (hasDepth) {
        inbound.srcStageMask |= VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        inbound.dstStageMask |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        inbound.srcAccessMask |= VK_ACCESS_SHADER_READ_BIT;
        inbound.dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    }

    subpassDependencies.push_back(inbound);

    VkSubpassDependency outbound{
        .srcSubpass = 0,
        .dstSubpass = VK_SUBPASS_EXTERNAL,
        .srcStageMask = 0,
        .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        .srcAccessMask = 0,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
    };

    if (hasColor) {
        outbound.srcStageMask |= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        outbound.srcAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    }

    if (hasDepth) {
        outbound.srcStageMask |= VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        outbound.srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    }

    subpassDependencies.push_back(outbound);

    return subpassDependencies;
}

void VkRenderPass::CreateRenderPass(
    const std::vector<VkAttachmentDescription> &attachmentDescriptions,
    const SubpassAttachmentReferences &attachmentRefs,
    const std::vector<VkSubpassDependency> &subpassDependencies) {
    VkSubpassDescription subpass{
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount =
            static_cast<u32>(attachmentRefs.colorReferences.size()),
        .pColorAttachments = attachmentRefs.colorReferences.empty()
                                 ? nullptr
                                 : attachmentRefs.colorReferences.data(),
        .pDepthStencilAttachment = attachmentRefs.hasDepthAttachment
                                       ? &attachmentRefs.depthReference
                                       : nullptr,
    };

    VkRenderPassCreateInfo renderPassInfo{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = static_cast<u32>(attachmentDescriptions.size()),
        .pAttachments = attachmentDescriptions.data(),
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = static_cast<u32>(subpassDependencies.size()),
        .pDependencies = subpassDependencies.data(),
    };

    VK_CHECK(vkCreateRenderPass(mVkCore->GetDevice(), &renderPassInfo, nullptr,
                                &mRenderPass));
}

void VkRenderPass::CreateRenderPass(
    VkFormat format, VkImageLayout initialLayout, VkImageLayout finalLayout,
    VkAccessFlags srcAccessMask, VkAccessFlags dstAccessMask,
    VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask,
    VkFormat depthFormat) {
    VkSubpassDependency inbound{
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,
        .srcStageMask = srcStageMask,
        .dstStageMask = dstStageMask,
        .srcAccessMask = srcAccessMask,
        .dstAccessMask = dstAccessMask,
    };

    VkSubpassDependency outbound{
        .srcSubpass = 0,
        .dstSubpass = VK_SUBPASS_EXTERNAL,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
    };

    std::vector<VkAttachmentDescription> attachments{};

    VkAttachmentDescription colorAttachment{
        .format = format,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = initialLayout,
        .finalLayout = finalLayout,
    };

    attachments.push_back(colorAttachment);

    VkAttachmentReference colorAttachmentRef{
        .attachment = 0,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    VkSubpassDescription subpass{
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentRef,
    };

    VkAttachmentReference depthAttachmentRef{};
    if (mHasDepthAttachment) {
        VkAttachmentDescription depthAttachment{};
        depthAttachment.format = depthFormat;
        depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        depthAttachment.finalLayout =
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        attachments.push_back(depthAttachment);

        depthAttachmentRef.attachment = 1;
        depthAttachmentRef.layout =
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        subpass.pDepthStencilAttachment = &depthAttachmentRef;

        inbound.srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        inbound.dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        inbound.srcStageMask |= VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        inbound.dstStageMask |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;

        outbound.srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        outbound.srcStageMask |= VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    }

    std::vector<VkSubpassDependency> dependencies{inbound, outbound};

    VkRenderPassCreateInfo renderPassInfo{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = static_cast<u32>(attachments.size()),
        .pAttachments = attachments.data(),
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = static_cast<u32>(dependencies.size()),
        .pDependencies = dependencies.data(),
    };

    VK_CHECK(vkCreateRenderPass(mVkCore->GetDevice(), &renderPassInfo, nullptr,
                                &mRenderPass));
}
} // namespace SnowEngine::Vulkan