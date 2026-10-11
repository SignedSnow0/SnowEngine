#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Pipeline;
class Texture;

struct PbrMaterialSettings {
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 MetallicFactor{1.0f};
    alignas(16) vec3 EmissiveColor{0.0f, 0.0f, 0.0f};
    f32 RoughnessFactor{1.0f};
    f32 EmissiveFactor{0.0f};
};

struct DefaultMaterialSettings {
    alignas(16) vec3 AlbedoColor{1.0f, 1.0f, 1.0f};
    f32 _padding1{0.0f};
    alignas(16) vec3 SpecularColor{1.0f, 1.0f, 1.0f};
    f32 Shininess{32.0f};
};

union MaterialSettings {
    PbrMaterialSettings Pbr;
    DefaultMaterialSettings Default;

    MaterialSettings(bool isPbr) {
        if (isPbr) {
            new (&Pbr) PbrMaterialSettings();
        } else {
            new (&Default) DefaultMaterialSettings();
        }
    }
};

class Material {
public:
    Material(const Asset<Pipeline> &pipeline, u32 setIndex, b8 isPbr);

    b8 IsPbr() const { return mIsPbr; }
    u32 GetMaterialIndex() const { return mMaterialIndex; }
    b8 IsUnique() const { return mIsUnique; }
    void SetUnique(b8 unique) { mIsUnique = unique; }
    MaterialSettings &GetMaterialSettings() { return mMaterialSettings; }
    const MaterialSettings &GetMaterialSettings() const {
        return mMaterialSettings;
    }
    void SetMaterialSettings(const PbrMaterialSettings &settings);
    void SetMaterialSettings(const DefaultMaterialSettings &settings);
    const Asset<Pipeline> &GetPipeline() const { return mPipeline; }
    const std::unordered_map<std::string, Asset<Texture>> &
    GetBoundTextures() const {
        return mBoundTextures;
    }
    std::unordered_map<std::string, Asset<Texture>> &GetBoundTextures() {
        return mBoundTextures;
    }

    void SetTexture(const std::string &binding, Asset<Texture> texture);

private:
    Asset<Pipeline> mPipeline;
    b8 mIsPbr;
    u32 mMaterialIndex{0};
    b8 mIsUnique{false};

    MaterialSettings mMaterialSettings;
    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;
};
} // namespace SnowEngine