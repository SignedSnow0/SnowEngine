#include "VkGui.h"

#include <algorithm>

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>

namespace SnowEngine {
VkGui::VkGui(VkCore *core, VkRenderPass *renderPass, Window *window,
             std::vector<VkFramebuffer *> sceneFramebuffers)
    : mCore(core), mRenderPass(renderPass), mWindow(window),
      mSceneFramebuffers(sceneFramebuffers),
      mViewportExtent({window->Width(), window->Height()}) {
    CreateDescriptorPool();
    CreateSceneSampler();
    InitImGui();
    RegisterSceneImages();
}

VkGui::~VkGui() {
    for (auto id : mSceneTextureIds) {
        ImGui_ImplVulkan_RemoveTexture(reinterpret_cast<::VkDescriptorSet>(id));
    }

    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();

    vkDestroySampler(mCore->Device(), mSceneSampler, nullptr);
    vkDestroyDescriptorPool(mCore->Device(), mDescriptorPool, nullptr);
}

void VkGui::Begin(VkCommandBuffer *commandBuffer) {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::DockSpaceOverViewport();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    if (ImGui::Begin("Viewport")) {
        ImVec2 viewportSize = ImGui::GetContentRegionAvail();
        mViewportExtent.width =
            std::max(1u, static_cast<uint32_t>(viewportSize.x));
        mViewportExtent.height =
            std::max(1u, static_cast<uint32_t>(viewportSize.y));

        ImGui::Image(
            mSceneTextureIds[commandBuffer->CurrentCommandBufferIndex()],
            ImVec2(static_cast<float>(mViewportExtent.width),
                   static_cast<float>(mViewportExtent.height)));
    }
    ImGui::End();

    ImGui::PopStyleVar(3);
}

void VkGui::SetSceneFramebuffers(
    std::vector<VkFramebuffer *> sceneFramebuffers) {
    for (auto id : mSceneTextureIds) {
        ImGui_ImplVulkan_RemoveTexture(reinterpret_cast<::VkDescriptorSet>(id));
    }

    mSceneTextureIds.clear();
    mSceneFramebuffers = sceneFramebuffers;
    RegisterSceneImages();
}

void VkGui::End(VkCommandBuffer *commandBuffer) {
    ImGui::Render();

    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }

    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),
                                    commandBuffer->CommandBuffer());
}

void VkGui::RegisterSceneImages() {
    for (auto *framebuffer : mSceneFramebuffers) {
        mSceneTextureIds.push_back(
            reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(
                mSceneSampler, framebuffer->Image()->ImageView(),
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)));
    }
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
    VK_CHECK(vkCreateDescriptorPool(mCore->Device(), &poolInfo, nullptr,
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

    VK_CHECK(vkCreateSampler(mCore->Device(), &samplerInfo, nullptr,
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
    initInfo.Instance = mCore->Instance();
    initInfo.PhysicalDevice = mCore->PhysicalDevice();
    initInfo.Device = mCore->Device();
    initInfo.QueueFamily = mCore->GraphicsQueue().Index;
    initInfo.Queue = mCore->GraphicsQueue().Queue;
    initInfo.PipelineCache = VK_NULL_HANDLE;
    initInfo.DescriptorPool = mDescriptorPool;
    initInfo.Allocator = nullptr;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = 2;
    initInfo.CheckVkResultFn = nullptr;
    initInfo.PipelineInfoMain.RenderPass = mRenderPass->RenderPass();
    initInfo.PipelineInfoMain.Subpass = 0;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    ImGui_ImplVulkan_Init(&initInfo);
}
} // namespace SnowEngine