#include "Material.h"

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Pipeline.h"

namespace SnowEngine {
Material::Material(const Asset<Pipeline> &pipeline, u32 setIndex, b8 isPbr)
    : mPipeline(pipeline), mIsPbr(isPbr), mMaterialSettings(mIsPbr) {
    mMaterialIndex = MaterialManager::Get().RegisterMaterial(pipeline, isPbr);
}

void Material::SetMaterialSettings(const PbrMaterialSettings &settings) {
    if (!mIsPbr) {
        LOG_WARNING(
            "Attempted to set PBR material settings on a non-PBR material.");
        return;
    }

    mMaterialSettings.Pbr = settings;
    MaterialManager::Get().SetPbrMaterialSettings(mMaterialIndex, settings);
}

void Material::SetMaterialSettings(const DefaultMaterialSettings &settings) {
    if (mIsPbr) {
        LOG_WARNING(
            "Attempted to set default material settings on a PBR material.");
        return;
    }

    mMaterialSettings.Default = settings;
    MaterialManager::Get().SetDefaultMaterialSettings(mMaterialIndex, settings);
}

void Material::Bind(std::shared_ptr<CommandBuffer> commandBuffer) const {
    const std::shared_ptr<DescriptorSet> &descriptorSet =
        MaterialManager::Get().GetDescriptorSet(mPipeline);
    if (descriptorSet) {
        mPipeline->BindDescriptorSet(commandBuffer, descriptorSet,
                                     commandBuffer->GetCurrentFrameIndex());
    }
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    MaterialManager::Get().SetTexture(mPipeline, mMaterialIndex, binding,
                                      texture.Get());

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine