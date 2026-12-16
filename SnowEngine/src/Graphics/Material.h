#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Pipeline;
class Texture;

struct MaterialSettings {
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 MetallicFactor{1.0f};
    alignas(16) vec3 EmissiveColor{0.0f, 0.0f, 0.0f};
    f32 RoughnessFactor{1.0f};
    f32 EmissiveFactor{0.0f};
};

class Material {
public:
    Material(const Asset<Pipeline> &pipeline, u32 setIndex = 0);

    u32 GetMaterialIndex() const { return mMaterialIndex; }
    b8 IsUnique() const { return mIsUnique; }
    void SetUnique(b8 unique) { mIsUnique = unique; }
    MaterialSettings &GetMaterialSettings() { return mMaterialSettings; }
    const MaterialSettings &GetMaterialSettings() const {
        return mMaterialSettings;
    }
    void SetMaterialSettings(const MaterialSettings &settings);
    const Asset<Pipeline> &GetPipeline() const { return mPipeline; }
    const std::unordered_map<std::string, Asset<Texture>> &
    GetBoundTextures() const {
        return mBoundTextures;
    }
    std::unordered_map<std::string, Asset<Texture>> &GetBoundTextures() {
        return mBoundTextures;
    }

    const std::string &ManifestPath() const { return mManifestPath; }
    const std::string &Name() const { return mName; }
    b8 IsInstance() const { return mIsInstance; }

    /** Used by the editor after an in-memory material has been promoted to a
     *  material instance manifest on disk. */
    void SetManifestPath(const std::string &path) { mManifestPath = path; }
    void SetInstance(b8 instance) { mIsInstance = instance; }
    void SetName(const std::string &name) { mName = name; }

    void SetTexture(const std::string &binding, Asset<Texture> texture);

private:
    Asset<Pipeline> mPipeline;
    u32 mMaterialIndex{0};
    b8 mIsUnique{false};
    b8 mIsInstance{false};

    std::string mManifestPath;
    std::string mName;

    MaterialSettings mMaterialSettings;
    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;

    friend class AssetLoader;
};
} // namespace SnowEngine