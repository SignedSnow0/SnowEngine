#include "Material.h"

#include "Core/Application.h"

namespace SnowEngine {
Material::Material(const Asset<Pipeline> &pipeline, uint32_t setIndex)
    : mPipeline(pipeline) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();
    uint32_t count = Application::Get()->GetSurface()->GetImageCount();

    mDescriptorSet = std::unique_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), setIndex, count));
}

void Material::Bind(std::shared_ptr<CommandBuffer> commandBuffer) const {
    mPipeline->BindDescriptorSet(commandBuffer, mDescriptorSet);
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    for (uint32_t i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mDescriptorSet->BindTexture(binding, texture.Get(), i);
    }

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine