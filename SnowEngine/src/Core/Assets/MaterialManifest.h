#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Material.h"

struct aiMaterial;

namespace SnowEngine {
/**
 * @brief Links a material texture slot to a texture file.
 */
struct MaterialTextureBinding {
    std::string Binding; ///< The texture slot name (e.g. "baseColor").
    std::string Path;    ///< Texture path relative to the owning manifest.
};

/**
 * @brief Sparse set of material settings used to override a base material.
 *
 * Each field is optional; unset fields inherit the base material's value.
 */
struct MaterialSettingsOverride {
    std::optional<vec3> Color;          ///< Base color override.
    std::optional<f32> MetallicFactor;  ///< Metallic factor override.
    std::optional<vec3> EmissiveColor;  ///< Emissive color override.
    std::optional<f32> RoughnessFactor; ///< Roughness factor override.
    std::optional<f32> EmissiveFactor;  ///< Emissive intensity override.
    std::optional<SnowEngine::AlphaMode> AlphaMode; ///< Alpha mode override.
    std::optional<f32> AlphaCutoff;     ///< Alpha cutoff override.
    std::optional<f32> Opacity;         ///< Base opacity override.
    std::optional<f32> IOR;             ///< Dielectric IOR override.
    std::optional<b8> DoubleSided;      ///< Double-sided flag override.

    /**
     * @brief Checks whether no override fields are set.
     *
     * @return b8 True if every field is unset.
     */
    b8 Empty() const;
};

/**
 * @brief Serialized description of a material asset.
 */
struct MaterialManifest {
    std::string Name;                             ///< Material asset name.
    std::string Pipeline{"pbr"};                  ///< Rendering pipeline name.
    MaterialSettings Settings;                    ///< Material settings.
    std::vector<MaterialTextureBinding> Textures; ///< Texture bindings.
    std::filesystem::path ManifestPath; ///< Location of the manifest file.
};

/**
 * @brief Serialized description of a material instance that inherits from a
 * base material manifest.
 */
struct MaterialInstanceManifest {
    std::string Name; ///< Instance asset name.
    std::string Base; ///< Base material path, relative to this manifest.
    MaterialSettingsOverride Settings; ///< Sparse settings overrides.
    std::vector<MaterialTextureBinding> Textures; ///< Texture overrides.
    std::filesystem::path ManifestPath; ///< Location of the manifest file.

    /**
     * @brief Resolves the absolute path of the base material manifest.
     *
     * @return std::filesystem::path The resolved base material path.
     */
    std::filesystem::path BasePath() const;
};

/**
 * @brief Loads a material manifest from disk.
 *
 * @param path The manifest file path.
 * @return std::optional<MaterialManifest> The loaded manifest, or std::nullopt
 * on failure.
 */
std::optional<MaterialManifest>
LoadMaterialManifest(const std::filesystem::path &path);
/**
 * @brief Saves a material manifest to disk.
 *
 * @param manifest The manifest to write.
 * @param path The destination file path.
 * @return b8 True if the manifest was saved successfully.
 */
b8 SaveMaterialManifest(const MaterialManifest &manifest,
                        const std::filesystem::path &path);

/**
 * @brief Loads a material instance manifest from disk.
 *
 * @param path The manifest file path.
 * @return std::optional<MaterialInstanceManifest> The loaded manifest, or
 * std::nullopt on failure.
 */
std::optional<MaterialInstanceManifest>
LoadMaterialInstanceManifest(const std::filesystem::path &path);
/**
 * @brief Saves a material instance manifest to disk.
 *
 * @param manifest The manifest to write.
 * @param path The destination file path.
 * @return b8 True if the manifest was saved successfully.
 */
b8 SaveMaterialInstanceManifest(const MaterialInstanceManifest &manifest,
                                const std::filesystem::path &path);

/** Applies the sparse instance overrides on top of the base settings. */
MaterialSettings
ApplyMaterialSettingsOverride(const MaterialSettings &base,
                              const MaterialSettingsOverride &override);

/** Reads PBR fields from an Assimp material into settings. Returns false when
 *  no supported field was found. */
b8 ReadAssimpMaterialSettings(const aiMaterial *material,
                              MaterialSettings &settings);

/** Computes the sparse override needed to turn base into settings. */
MaterialSettingsOverride
MakeMaterialSettingsOverride(const MaterialSettings &base,
                             const MaterialSettings &settings);
} // namespace SnowEngine
