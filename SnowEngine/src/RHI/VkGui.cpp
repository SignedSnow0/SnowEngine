#include "VkGui.h"

#include <ImGuizmo.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <vulkan/vk_enum_string_helper.h>

#include "Core/Window.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkImage.h"
#include "RHI/VkSurface.h"

namespace SnowEngine::Vulkan {
void CheckVkResult(VkResult err) {
    if (err == VK_SUCCESS)
        return;

    LOG_ERROR("ImGui vulkan error: {}", string_VkResult(err));
}

VkGui::VkGui(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
             std::shared_ptr<VkSurface> surface, VkFormat colorFormat)
    : mCore(core), mWindow(window), mSurface(surface) {
    CreateDescriptorPool();
    CreateSceneSampler();
    InitImGui(colorFormat);
}

VkGui::~VkGui() {
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();

    vkDestroySampler(mCore->GetDevice(), mSceneSampler, nullptr);
    vkDestroyDescriptorPool(mCore->GetDevice(), mDescriptorPool, nullptr);
}

void VkGui::Begin(const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGuizmo::BeginFrame();
}

void VkGui::End(const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    ImGui::Render();

    auto vkCommandBuffer =
        std::static_pointer_cast<VkCommandBuffer>(commandBuffer);

    vkCommandBuffer->BeginDebugLabel("Gui Pass");
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),
                                    vkCommandBuffer->GetCommandBuffer());
    vkCommandBuffer->EndDebugLabel();

    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();

        vkCommandBuffer->BeginDebugLabel("Gui Pass (Secondary Viewports)");
        ImGui::RenderPlatformWindowsDefault();
        vkCommandBuffer->EndDebugLabel();
    }
}

ImTextureID VkGui::SetSceneImage(const std::shared_ptr<Image> &image) {
    auto vkImage = std::dynamic_pointer_cast<VkImage>(image);

    return reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(
        mSceneSampler, vkImage->GetImageView(), VK_IMAGE_LAYOUT_GENERAL));
}

void VkGui::DeregisterSceneImage(ImTextureID textureId) {
    DeleteImGuiTexture(textureId);
}

ImFont *VkGui::LoadFont(const std::string &fontPath, b8 isDefault, f32 size) {
    ImGuiIO &io = ImGui::GetIO();
    ImFont *font = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), size);

    ImGui::GetIO().Fonts->Build();

    if (isDefault) {
        io.FontDefault = font;
    }
    return font;
}

void VkGui::LoadIconFont(const std::string &fontPath,
                         const ImWchar *glyphRanges, f32 size) {
    ImGuiIO &io = ImGui::GetIO();
    ImFontConfig config;
    config.MergeMode = true;
    config.PixelSnapH = true;

    io.Fonts->AddFontFromFileTTF(fontPath.c_str(), size, &config, glyphRanges);
}

ImTextureID VkGui::GetImGuiTexture(VkImage *image, VkImageSampler *sampler) {
    return reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(
        sampler->GetSampler(), image->GetImageView(), image->GetLayout()));
}

void VkGui::DeleteImGuiTexture(ImTextureID textureId) {
    ImGui_ImplVulkan_RemoveTexture(
        reinterpret_cast<::VkDescriptorSet>(textureId));
}

void VkGui::CreateDescriptorPool() {
    VkDescriptorPoolSize pool_sizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLER, 1000},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
        {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000}};

    VkDescriptorPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = 1000,
        .poolSizeCount = std::size(pool_sizes),
        .pPoolSizes = pool_sizes,
    };

    VK_CHECK(vkCreateDescriptorPool(mCore->GetDevice(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkGui::CreateSceneSampler() {
    VkSamplerCreateInfo samplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 16.0f,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VK_CHECK(vkCreateSampler(mCore->GetDevice(), &samplerInfo, nullptr,
                             &mSceneSampler));
}

void VkGui::InitImGui(VkFormat colorFormat) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGui_ImplGlfw_InitForVulkan(mWindow->NativeWindow(), true);

    ImGui_ImplVulkan_PipelineInfo pipelineInfo{
        .Subpass = 0,
        .MSAASamples = VK_SAMPLE_COUNT_1_BIT,
        .PipelineRenderingCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &colorFormat,
        },
    };

    ImGui_ImplVulkan_InitInfo initInfo{
        .Instance = mCore->GetInstance(),
        .PhysicalDevice = mCore->GetPhysicalDevice(),
        .Device = mCore->GetDevice(),
        .QueueFamily = mCore->GetGraphicsQueue().Index,
        .Queue = mCore->GetGraphicsQueue().Handle,
        .DescriptorPool = mDescriptorPool,
        .MinImageCount = mSurface->GetImageCount(),
        .ImageCount = mSurface->GetImageCount(),
        .PipelineCache = VK_NULL_HANDLE,
        .PipelineInfoMain = pipelineInfo,
        .UseDynamicRendering = true,
        .Allocator = nullptr,
        .CheckVkResultFn = CheckVkResult,
    };

    ImGui_ImplVulkan_Init(&initInfo);
}
} // namespace SnowEngine::Vulkan