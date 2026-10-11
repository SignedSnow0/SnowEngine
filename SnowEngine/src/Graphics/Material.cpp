#include "Material.h"

#include "Core/Logger.h"
#include "Graphics/MaterialManager.h"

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

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    MaterialManager::Get().SetTexture(mPipeline, mMaterialIndex, binding,
                                      texture, mIsPbr);

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine