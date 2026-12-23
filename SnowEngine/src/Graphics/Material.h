#pragma once

#include <string>
#include <unordered_map>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Pipeline;
class Texture;

/**
 * @brief Surface alpha blending/testing mode for a PBR material.
 */
enum class AlphaMode : u32 {
    Opaque = 0, ///< Fully opaque deferred surface.
    Mask = 1,   ///< Alpha-tested cutout deferred surface.
    Blend = 2,  ///< Alpha-blended forward transparent surface.
};

inline constexpr u32 kMaterialFlagAlphaModeMask = 0x3u;
inline constexpr u32 kMaterialFlagDoubleSided = 1u << 2;

/**
 * @brief CPU-side PBR material settings shared by all materials.
 */
struct MaterialSettings {
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f}; ///< Base color (linear).
    f32 MetallicFactor{1.0f};                 ///< Metallic factor [0, 1].
    alignas(16) vec3 EmissiveColor{0.0f, 0.0f, 0.0f}; ///< Emissive color.
    f32 RoughnessFactor{1.0f}; ///< Roughness factor [0, 1].
    f32 EmissiveFactor{0.0f};  ///< Emissive intensity multiplier.
    SnowEngine::AlphaMode AlphaMode{
        SnowEngine::AlphaMode::Opaque}; ///< Surface alpha mode.
    f32 AlphaCutoff{0.5f}; ///< Cutout threshold for AlphaMode::Mask.
    f32 Opacity{1.0f};     ///< Base opacity multiplier [0, 1].
    f32 IOR{1.5f};         ///< Index of refraction for dielectric F0.
    b8 DoubleSided{false}; ///< Disables backface culling and flips back normals.
};

/** GPU-side std430 material record indexing into the global bindless
 *  texture array `uTextures[]` (Set 1, Binding 0). Layout must match Material
 *  in material.glsl. */
struct GpuMaterial {
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 MetallicFactor{1.0f};
    alignas(16) vec3 EmissiveColor{0.0f, 0.0f, 0.0f};
    f32 RoughnessFactor{1.0f};
    f32 EmissiveFactor{0.0f};
    u32 AlbedoTexIndex{0};
    u32 NormalTexIndex{0};
    u32 MetallicRoughnessTexIndex{0};
    u32 AmbientOcclusionTexIndex{0};
    u32 EmissionTexIndex{0};
    f32 AlphaCutoff{0.5f};
    f32 Opacity{1.0f};
    f32 IOR{1.5f};
    u32 Flags{0};
    u32 _pad0{0};
    u32 _pad1{0};
};
static_assert(sizeof(GpuMaterial) == 80);

/**
 * @brief A PBR material bound to a graphics pipeline, with settings and
 * bindless texture bindings.
 *
 * Materials are registered with the MaterialManager, which assigns each one a
 * GPU slot and uploads its settings into a per-frame storage buffer.
 */
class Material {
public:
    /**
     * @brief Constructs a material for the given pipeline.
     *
     * @param pipeline The pipeline the material is rendered with.
     * @param setIndex The descriptor set index reserved for the material.
     */
    Material(const Asset<Pipeline> &pipeline, u32 setIndex = 0);
    /** @brief Releases material GPU resources. */
    ~Material();

    /**
     * @brief Gets the GPU slot index of the material.
     *
     * @return u32 The material index.
     */
    u32 GetMaterialIndex() const { return mMaterialIndex; }
    /**
     * @brief Checks whether the material is marked as unique (not shared).
     *
     * @return b8 True if the material is unique.
     */
    b8 IsUnique() const { return mIsUnique; }
    /**
     * @brief Marks the material as unique or shared.
     *
     * @param unique The new unique flag.
     */
    void SetUnique(b8 unique) { mIsUnique = unique; }
    /**
     * @brief Gets the mutable material settings.
     *
     * @return MaterialSettings& The material settings.
     */
    MaterialSettings &GetMaterialSettings() { return mMaterialSettings; }
    /**
     * @brief Gets the material settings.
     *
     * @return const MaterialSettings& The material settings.
     */
    const MaterialSettings &GetMaterialSettings() const {
        return mMaterialSettings;
    }
    /**
     * @brief Sets the material settings and marks the GPU copy dirty.
     *
     * @param settings The new material settings.
     */
    void SetMaterialSettings(const MaterialSettings &settings);
    /**
     * @brief Gets the pipeline the material is rendered with.
     *
     * @return const Asset<Pipeline>& The pipeline asset.
     */
    const Asset<Pipeline> &GetPipeline() const { return mPipeline; }
    /**
     * @brief Gets the bound textures by binding name (const).
     *
     * @return const std::unordered_map<std::string, Asset<Texture>>& The
     * texture bindings.
     */
    const std::unordered_map<std::string, Asset<Texture>> &
    GetBoundTextures() const {
        return mBoundTextures;
    }
    /**
     * @brief Gets the bound textures by binding name (mutable).
     *
     * @return std::unordered_map<std::string, Asset<Texture>>& The texture
     * bindings.
     */
    std::unordered_map<std::string, Asset<Texture>> &GetBoundTextures() {
        return mBoundTextures;
    }

    /**
     * @brief Gets the manifest path of the material.
     *
     * @return const std::string& The material manifest path.
     */
    const std::string &ManifestPath() const { return mManifestPath; }
    /**
     * @brief Gets the base manifest path for material instances.
     *
     * @return const std::string& The base material manifest path.
     */
    const std::string &BaseManifestPath() const { return mBaseManifestPath; }
    /**
     * @brief Gets the display name of the material.
     *
     * @return const std::string& The material name.
     */
    const std::string &Name() const { return mName; }
    /**
     * @brief Checks whether the material is an instance of a base material.
     *
     * @return b8 True if the material is a material instance.
     */
    b8 IsInstance() const { return mIsInstance; }

    /** Used by the editor after an in-memory material has been promoted to a
     *  material instance manifest on disk. */
    void SetManifestPath(const std::string &path) { mManifestPath = path; }
    /**
     * @brief Sets the base material manifest path.
     *
     * @param path The base material manifest path.
     */
    void SetBaseManifestPath(const std::string &path) {
        mBaseManifestPath = path;
    }
    /**
     * @brief Sets whether the material is a material instance.
     *
     * @param instance The new instance flag.
     */
    void SetInstance(b8 instance) { mIsInstance = instance; }
    /**
     * @brief Sets the display name of the material.
     *
     * @param name The new material name.
     */
    void SetName(const std::string &name) { mName = name; }

    /**
     * @brief Gets the source texture paths by binding name.
     *
     * @return const std::unordered_map<std::string, std::string>& The texture
     * paths.
     */
    const std::unordered_map<std::string, std::string> &
    GetBoundTexturePaths() const {
        return mBoundTexturePaths;
    }
    /**
     * @brief Sets or clears the stored source path of a texture binding.
     *
     * @param binding The texture binding name.
     * @param path The texture path; an empty string removes the binding.
     */
    void SetTexturePath(const std::string &binding, const std::string &path) {
        if (path.empty()) {
            mBoundTexturePaths.erase(binding);
        } else {
            mBoundTexturePaths[binding] = path;
        }
    }

    /**
     * @brief Binds a texture to a material slot and marks the GPU copy dirty.
     *
     * @param binding The texture binding name.
     * @param texture The texture asset to bind.
     */
    void SetTexture(const std::string &binding, Asset<Texture> texture);

private:
    Asset<Pipeline> mPipeline;
    u32 mMaterialIndex{0};
    b8 mIsUnique{false};
    b8 mIsInstance{false};

    std::string mManifestPath;
    std::string mBaseManifestPath;
    std::string mName;

    MaterialSettings mMaterialSettings;
    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;
    std::unordered_map<std::string, std::string> mBoundTexturePaths;

    friend class AssetLoader;
};
} // namespace SnowEngine