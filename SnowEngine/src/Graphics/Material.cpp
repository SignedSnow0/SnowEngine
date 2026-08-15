#include "Material.h"

#include "Core/Application.h"

namespace SnowEngine {
Material::Material(const Asset<Vulkan::VkGraphicsPipeline> &pipeline,
                   uint32_t setIndex)
    : mPipeline(pipeline) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();
    uint32_t count = Application::Get()->GetSurface()->GetImageCount();

    mDescriptorSet = std::make_unique<Vulkan::VkDescriptorSet>(
        vkCore, mPipeline.Get(), setIndex, count);
}

void Material::Bind(
    std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const {
    mPipeline->BindDescriptorSet(commandBuffer, mDescriptorSet);
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    for (uint32_t i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        texture->Bind(mDescriptorSet, binding, i);
    }

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine