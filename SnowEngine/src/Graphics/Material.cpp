#include "Material.h"

#include "Core/Application.h"

namespace SnowEngine {
Material::Material(const Asset<Pipeline> &pipeline, u32 setIndex)
    : mPipeline(pipeline) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();
    u32 count = Application::Get()->GetSurface()->GetImageCount();

    mDescriptorSet = std::unique_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), setIndex, count));

    mMaterialSettingsBuffer = std::unique_ptr<UniformBuffer<MaterialSettings>>(
        UniformBuffer<MaterialSettings>::Create());

    for (u32 i = 0; i < count; i++) {
        mDescriptorSet->BindUniformBuffer("MaterialSettings",
                                          mMaterialSettingsBuffer.get(), i);
    }
}

void Material::SetMaterialSettings(const MaterialSettings &settings) {
    mMaterialSettings = settings;
    mMaterialSettingsBuffer->Update(&mMaterialSettings);
}

void Material::Bind(std::shared_ptr<CommandBuffer> commandBuffer) const {
    mPipeline->BindDescriptorSet(commandBuffer, mDescriptorSet);
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mDescriptorSet->BindTexture(binding, texture.Get(), i);
    }

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine