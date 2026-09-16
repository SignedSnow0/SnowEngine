#include "Material.h"

#include "Core/Application.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Surface.h"

namespace SnowEngine {
Material::Material(const Asset<Pipeline> &pipeline, u32 setIndex, bool isPbr)
    : mPipeline(pipeline), mIsPbr(isPbr), mMaterialSettings(mIsPbr) {
    auto vkCore = Application::Get()->GetGraphicsCore();
    u32 count = Application::Get()->GetSurface()->GetImageCount();
    mImageCount = count;

    mDescriptorSet = std::unique_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), setIndex, count));

    if (mIsPbr) {
        mPbrMaterialSettingsBuffer =
            std::unique_ptr<UniformBuffer<PbrMaterialSettings>>(
                UniformBuffer<PbrMaterialSettings>::Create(
                    &mMaterialSettings.Pbr));

        for (u32 i = 0; i < count; i++) {
            mDescriptorSet->BindUniformBuffer(
                "MaterialSettings", mPbrMaterialSettingsBuffer.get(), i);
        }
    } else {
        mDefaultMaterialSettingsBuffer =
            std::unique_ptr<UniformBuffer<DefaultMaterialSettings>>(
                UniformBuffer<DefaultMaterialSettings>::Create(
                    &mMaterialSettings.Default));

        for (u32 i = 0; i < count; i++) {
            mDescriptorSet->BindUniformBuffer(
                "MaterialSettings", mDefaultMaterialSettingsBuffer.get(), i);
        }
    }
}

void Material::SetMaterialSettings(const PbrMaterialSettings &settings) {
    if (!mIsPbr) {
        LOG_WARNING(
            "Attempted to set PBR material settings on a non-PBR material.");
        return;
    }

    mMaterialSettings.Pbr = settings;
    mPbrMaterialSettingsBuffer->Update(&mMaterialSettings.Pbr);
}

void Material::SetMaterialSettings(const DefaultMaterialSettings &settings) {
    if (mIsPbr) {
        LOG_WARNING(
            "Attempted to set default material settings on a PBR material.");
        return;
    }

    mMaterialSettings.Default = settings;
    mDefaultMaterialSettingsBuffer->Update(&mMaterialSettings.Default);
}

void Material::Bind(std::shared_ptr<CommandBuffer> commandBuffer) const {
    mPipeline->BindDescriptorSet(commandBuffer, mDescriptorSet,
                                 commandBuffer->GetCurrentFrameIndex());
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mDescriptorSet->BindTexture(binding, texture.Get(), i);
    }

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine