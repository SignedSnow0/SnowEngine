#include "Material.h"

#include "Graphics/MaterialManager.h"

namespace SnowEngine {
Material::Material(const Asset<Pipeline> &pipeline, u32 setIndex)
    : mPipeline(pipeline) {
    (void)setIndex;
    mMaterialIndex = MaterialManager::Get().RegisterMaterial(pipeline);
}

Material::~Material() {
    if (MaterialManager::IsAlive()) {
        MaterialManager::Get().UnregisterMaterial(mMaterialIndex);
    }
}

void Material::SetMaterialSettings(const MaterialSettings &settings) {
    mMaterialSettings = settings;
    MaterialManager::Get().SetMaterialSettings(mMaterialIndex, settings);
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    MaterialManager::Get().SetTexture(mPipeline, mMaterialIndex, binding,
                                      texture);

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine