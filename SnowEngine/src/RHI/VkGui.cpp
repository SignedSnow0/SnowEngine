#include "VkGui.h"

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>

namespace SnowEngine::Vulkan {
VkGui::VkGui(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
             std::shared_ptr<VkRenderPass> renderPass)
    : mCore(core), mWindow(window), mRenderPass(renderPass) {
    CreateDescriptorPool();
    CreateSceneSampler();
    InitImGui();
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
}

void VkGui::End(const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    ImGui::Render();

    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }

    auto vkCommandBuffer =
        std::static_pointer_cast<VkCommandBuffer>(commandBuffer);

    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),
                                    vkCommandBuffer->GetCommandBuffer());
}

ImTextureID VkGui::SetSceneFramebuffer(
    const std::shared_ptr<Framebuffer> &sceneFramebuffer) {
    auto vkFramebuffer =
        std::dynamic_pointer_cast<VkFramebuffer>(sceneFramebuffer);

    return reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(
        mSceneSampler,
        reinterpret_cast<VkImage *>(vkFramebuffer->GetColorImage())
            ->GetImageView(),
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
}

void VkGui::DeregisterSceneFramebuffer(ImTextureID textureId) {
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

    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = 1000;
    poolInfo.poolSizeCount = std::size(pool_sizes);
    poolInfo.pPoolSizes = pool_sizes;

    VkDescriptorPool imguiPool;
    VK_CHECK(vkCreateDescriptorPool(mCore->GetDevice(), &poolInfo, nullptr,
                                    &mDescriptorPool));
}

void VkGui::CreateSceneSampler() {
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 16.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    VK_CHECK(vkCreateSampler(mCore->GetDevice(), &samplerInfo, nullptr,
                             &mSceneSampler));
}

void VkGui::InitImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGui_ImplGlfw_InitForVulkan(mWindow->NativeWindow(), true);

    ImGui_ImplVulkan_InitInfo initInfo = {};
    initInfo.Instance = mCore->GetInstance();
    initInfo.PhysicalDevice = mCore->GetPhysicalDevice();
    initInfo.Device = mCore->GetDevice();
    initInfo.QueueFamily = mCore->GetGraphicsQueue().Index;
    initInfo.Queue = mCore->GetGraphicsQueue().Queue;
    initInfo.PipelineCache = VK_NULL_HANDLE;
    initInfo.DescriptorPool = mDescriptorPool;
    initInfo.Allocator = nullptr;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = 2;
    initInfo.CheckVkResultFn = nullptr;
    initInfo.PipelineInfoMain.RenderPass = mRenderPass->GetRenderPass();
    initInfo.PipelineInfoMain.Subpass = 0;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    ImGui_ImplVulkan_Init(&initInfo);
}
} // namespace SnowEngine::Vulkan