#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Material.h"

struct aiMaterial;

namespace SnowEngine {
struct MaterialTextureBinding {
    std::string Binding;
    std::string Path; // relative to the manifest that owns it
};

struct MaterialSettingsOverride {
    std::optional<vec3> Color;
    std::optional<f32> MetallicFactor;
    std::optional<vec3> EmissiveColor;
    std::optional<f32> RoughnessFactor;
    std::optional<f32> EmissiveFactor;

    b8 Empty() const;
};

struct MaterialManifest {
    std::string Name;
    std::string Pipeline{"pbr"};
    MaterialSettings Settings;
    std::vector<MaterialTextureBinding> Textures;
    std::filesystem::path ManifestPath;
};

struct MaterialInstanceManifest {
    std::string Name;
    std::string Base; // relative to the instance manifest
    MaterialSettingsOverride Settings;
    std::vector<MaterialTextureBinding> Textures;
    std::filesystem::path ManifestPath;

    std::filesystem::path BasePath() const;
};

std::optional<MaterialManifest>
LoadMaterialManifest(const std::filesystem::path &path);
b8 SaveMaterialManifest(const MaterialManifest &manifest,
                        const std::filesystem::path &path);

std::optional<MaterialInstanceManifest>
LoadMaterialInstanceManifest(const std::filesystem::path &path);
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
