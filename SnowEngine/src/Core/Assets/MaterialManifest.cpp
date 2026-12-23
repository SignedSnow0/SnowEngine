#include "MaterialManifest.h"

#include <algorithm>
#include <assimp/GltfMaterial.h>
#include <assimp/material.h>
#include <cctype>
#include <cmath>
#include <fstream>

#include <yaml-cpp/yaml.h>

#include "Core/Assets/AssetManifest.h"
#include "Core/FileUtils.h"
#include "Core/Logger.h"

namespace SnowEngine {
namespace {
void EmitVec3(YAML::Emitter &out, const vec3 &value) {
    out << YAML::Flow << YAML::BeginSeq << value.x << value.y << value.z
        << YAML::EndSeq;
}

b8 ReadVec3(const YAML::Node &node, vec3 &value) {
    if (!node || !node.IsSequence() || node.size() != 3) {
        return false;
    }
    value.x = node[0].as<f32>();
    value.y = node[1].as<f32>();
    value.z = node[2].as<f32>();
    return true;
}

const char *AlphaModeToString(AlphaMode mode) {
    switch (mode) {
    case AlphaMode::Mask:
        return "mask";
    case AlphaMode::Blend:
        return "blend";
    case AlphaMode::Opaque:
    default:
        return "opaque";
    }
}

AlphaMode ParseAlphaMode(const std::string &str) {
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    if (lower == "mask") {
        return AlphaMode::Mask;
    }
    if (lower == "blend") {
        return AlphaMode::Blend;
    }
    return AlphaMode::Opaque;
}

void EmitSettings(YAML::Emitter &out, const MaterialSettings &settings) {
    out << YAML::Key << "settings" << YAML::Value << YAML::BeginMap << YAML::Key
        << "color" << YAML::Value;
    EmitVec3(out, settings.Color);
    out << YAML::Key << "metallic" << YAML::Value << settings.MetallicFactor
        << YAML::Key << "emissive_color" << YAML::Value;
    EmitVec3(out, settings.EmissiveColor);
    out << YAML::Key << "roughness" << YAML::Value << settings.RoughnessFactor
        << YAML::Key << "emissive_factor" << YAML::Value
        << settings.EmissiveFactor << YAML::Key << "alpha_mode" << YAML::Value
        << AlphaModeToString(settings.AlphaMode) << YAML::Key << "alpha_cutoff"
        << YAML::Value << settings.AlphaCutoff << YAML::Key << "opacity"
        << YAML::Value << settings.Opacity << YAML::Key << "ior" << YAML::Value
        << settings.IOR << YAML::Key << "double_sided" << YAML::Value
        << static_cast<bool>(settings.DoubleSided) << YAML::EndMap;
}

void LoadSettings(const YAML::Node &node, MaterialSettings &settings) {
    if (!node || !node.IsMap()) {
        return;
    }

    if (node["color"]) {
        ReadVec3(node["color"], settings.Color);
    }
    if (node["metallic"]) {
        settings.MetallicFactor = node["metallic"].as<f32>();
    }
    if (node["emissive_color"]) {
        ReadVec3(node["emissive_color"], settings.EmissiveColor);
    }
    if (node["roughness"]) {
        settings.RoughnessFactor = node["roughness"].as<f32>();
    }
    if (node["emissive_factor"]) {
        settings.EmissiveFactor = node["emissive_factor"].as<f32>();
    }
    if (node["alpha_mode"]) {
        settings.AlphaMode =
            ParseAlphaMode(node["alpha_mode"].as<std::string>("opaque"));
    }
    if (node["alpha_cutoff"]) {
        settings.AlphaCutoff = node["alpha_cutoff"].as<f32>();
    }
    if (node["opacity"]) {
        settings.Opacity = node["opacity"].as<f32>();
    }
    if (node["ior"]) {
        settings.IOR = node["ior"].as<f32>();
    }
    if (node["double_sided"]) {
        settings.DoubleSided = node["double_sided"].as<bool>(false);
    }
}

void LoadTextureBindings(const YAML::Node &node,
                         std::vector<MaterialTextureBinding> &bindings) {
    if (!node || !node.IsMap()) {
        return;
    }

    for (const auto &entry : node) {
        const std::string binding = entry.first.as<std::string>("");
        const std::string path = entry.second.as<std::string>("");
        if (!binding.empty() && !path.empty()) {
            bindings.push_back({binding, path});
        }
    }
}

void EmitTextureBindings(YAML::Emitter &out,
                         const std::vector<MaterialTextureBinding> &bindings) {
    out << YAML::Key << "textures" << YAML::Value << YAML::BeginMap;
    for (const auto &binding : bindings) {
        out << YAML::Key << binding.Binding << YAML::Value << binding.Path;
    }
    out << YAML::EndMap;
}

void LoadSettingsOverride(const YAML::Node &node,
                          MaterialSettingsOverride &override) {
    if (!node || !node.IsMap()) {
        return;
    }

    vec3 value;
    if (node["color"] && ReadVec3(node["color"], value)) {
        override.Color = value;
    }
    if (node["metallic"]) {
        override.MetallicFactor = node["metallic"].as<f32>();
    }
    if (node["emissive_color"] && ReadVec3(node["emissive_color"], value)) {
        override.EmissiveColor = value;
    }
    if (node["roughness"]) {
        override.RoughnessFactor = node["roughness"].as<f32>();
    }
    if (node["emissive_factor"]) {
        override.EmissiveFactor = node["emissive_factor"].as<f32>();
    }
    if (node["alpha_mode"]) {
        override.AlphaMode =
            ParseAlphaMode(node["alpha_mode"].as<std::string>("opaque"));
    }
    if (node["alpha_cutoff"]) {
        override.AlphaCutoff = node["alpha_cutoff"].as<f32>();
    }
    if (node["opacity"]) {
        override.Opacity = node["opacity"].as<f32>();
    }
    if (node["ior"]) {
        override.IOR = node["ior"].as<f32>();
    }
    if (node["double_sided"]) {
        override.DoubleSided = node["double_sided"].as<bool>(false);
    }
}

void EmitSettingsOverride(YAML::Emitter &out,
                          const MaterialSettingsOverride &override) {
    out << YAML::Key << "settings" << YAML::Value << YAML::BeginMap;
    if (override.Color) {
        out << YAML::Key << "color" << YAML::Value;
        EmitVec3(out, *override.Color);
    }
    if (override.MetallicFactor) {
        out << YAML::Key << "metallic" << YAML::Value
            << *override.MetallicFactor;
    }
    if (override.EmissiveColor) {
        out << YAML::Key << "emissive_color" << YAML::Value;
        EmitVec3(out, *override.EmissiveColor);
    }
    if (override.RoughnessFactor) {
        out << YAML::Key << "roughness" << YAML::Value
            << *override.RoughnessFactor;
    }
    if (override.EmissiveFactor) {
        out << YAML::Key << "emissive_factor" << YAML::Value
            << *override.EmissiveFactor;
    }
    if (override.AlphaMode) {
        out << YAML::Key << "alpha_mode" << YAML::Value
            << AlphaModeToString(*override.AlphaMode);
    }
    if (override.AlphaCutoff) {
        out << YAML::Key << "alpha_cutoff" << YAML::Value
            << *override.AlphaCutoff;
    }
    if (override.Opacity) {
        out << YAML::Key << "opacity" << YAML::Value << *override.Opacity;
    }
    if (override.IOR) {
        out << YAML::Key << "ior" << YAML::Value << *override.IOR;
    }
    if (override.DoubleSided) {
        out << YAML::Key << "double_sided" << YAML::Value
            << static_cast<bool>(*override.DoubleSided);
    }
    out << YAML::EndMap;
}
} // namespace

b8 MaterialSettingsOverride::Empty() const {
    return !Color && !MetallicFactor && !EmissiveColor && !RoughnessFactor &&
           !EmissiveFactor && !AlphaMode && !AlphaCutoff && !Opacity && !IOR &&
           !DoubleSided;
}

std::filesystem::path MaterialInstanceManifest::BasePath() const {
    return ResolveAssetPath(ManifestPath, Base);
}

std::optional<MaterialManifest>
LoadMaterialManifest(const std::filesystem::path &path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        LOG_ERROR("Material manifest does not exist: {}", path.string());
        return std::nullopt;
    }

    try {
        const YAML::Node root = YAML::LoadFile(path.string());
        const u32 version = root["version"].as<u32>(0);
        if (version != kAssetManifestVersion) {
            LOG_ERROR("Unsupported material manifest version {} in {}", version,
                      path.string());
            return std::nullopt;
        }

        MaterialManifest manifest;
        manifest.ManifestPath = std::filesystem::absolute(path);
        manifest.Name = root["name"].as<std::string>(path.stem().string());
        manifest.Pipeline = root["pipeline"].as<std::string>("pbr");
        LoadSettings(root["settings"], manifest.Settings);
        LoadTextureBindings(root["textures"], manifest.Textures);
        return manifest;
    } catch (const std::exception &exception) {
        LOG_ERROR("Failed to parse material manifest {}: {}", path.string(),
                  exception.what());
        return std::nullopt;
    }
}

b8 SaveMaterialManifest(const MaterialManifest &manifest,
                        const std::filesystem::path &path) {
    YAML::Emitter out;
    out << YAML::BeginMap << YAML::Key << "version" << YAML::Value
        << kAssetManifestVersion << YAML::Key << "kind" << YAML::Value
        << "material" << YAML::Key << "name" << YAML::Value << manifest.Name
        << YAML::Key << "pipeline" << YAML::Value << manifest.Pipeline;
    EmitSettings(out, manifest.Settings);
    EmitTextureBindings(out, manifest.Textures);
    out << YAML::EndMap;

    if (!out.good()) {
        LOG_ERROR("Failed to emit material manifest for {}", path.string());
        return false;
    }
    return WriteTextFileAtomic(path, out.c_str());
}

std::optional<MaterialInstanceManifest>
LoadMaterialInstanceManifest(const std::filesystem::path &path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        LOG_ERROR("Material instance manifest does not exist: {}",
                  path.string());
        return std::nullopt;
    }

    try {
        const YAML::Node root = YAML::LoadFile(path.string());
        const u32 version = root["version"].as<u32>(0);
        if (version != kAssetManifestVersion) {
            LOG_ERROR("Unsupported material instance version {} in {}", version,
                      path.string());
            return std::nullopt;
        }

        MaterialInstanceManifest manifest;
        manifest.ManifestPath = std::filesystem::absolute(path);
        manifest.Name = root["name"].as<std::string>(path.stem().string());
        manifest.Base = root["base"].as<std::string>("");
        if (manifest.Base.empty()) {
            LOG_ERROR("Material instance has no base material: {}",
                      path.string());
            return std::nullopt;
        }

        LoadSettingsOverride(root["settings"], manifest.Settings);
        LoadTextureBindings(root["textures"], manifest.Textures);
        return manifest;
    } catch (const std::exception &exception) {
        LOG_ERROR("Failed to parse material instance {}: {}", path.string(),
                  exception.what());
        return std::nullopt;
    }
}

b8 SaveMaterialInstanceManifest(const MaterialInstanceManifest &manifest,
                                const std::filesystem::path &path) {
    YAML::Emitter out;
    out << YAML::BeginMap << YAML::Key << "version" << YAML::Value
        << kAssetManifestVersion << YAML::Key << "kind" << YAML::Value
        << "material_instance" << YAML::Key << "name" << YAML::Value
        << manifest.Name << YAML::Key << "base" << YAML::Value << manifest.Base;
    EmitSettingsOverride(out, manifest.Settings);
    EmitTextureBindings(out, manifest.Textures);
    out << YAML::EndMap;

    if (!out.good()) {
        LOG_ERROR("Failed to emit material instance for {}", path.string());
        return false;
    }
    return WriteTextFileAtomic(path, out.c_str());
}

MaterialSettings
ApplyMaterialSettingsOverride(const MaterialSettings &base,
                              const MaterialSettingsOverride &override) {
    MaterialSettings settings = base;
    if (override.Color) {
        settings.Color = *override.Color;
    }
    if (override.MetallicFactor) {
        settings.MetallicFactor = *override.MetallicFactor;
    }
    if (override.EmissiveColor) {
        settings.EmissiveColor = *override.EmissiveColor;
    }
    if (override.RoughnessFactor) {
        settings.RoughnessFactor = *override.RoughnessFactor;
    }
    if (override.EmissiveFactor) {
        settings.EmissiveFactor = *override.EmissiveFactor;
    }
    if (override.AlphaMode) {
        settings.AlphaMode = *override.AlphaMode;
    }
    if (override.AlphaCutoff) {
        settings.AlphaCutoff = *override.AlphaCutoff;
    }
    if (override.Opacity) {
        settings.Opacity = *override.Opacity;
    }
    if (override.IOR) {
        settings.IOR = *override.IOR;
    }
    if (override.DoubleSided) {
        settings.DoubleSided = *override.DoubleSided;
    }
    return settings;
}

MaterialSettingsOverride
MakeMaterialSettingsOverride(const MaterialSettings &base,
                             const MaterialSettings &settings) {
    MaterialSettingsOverride override;

    const auto differs = [](f32 a, f32 b) { return std::abs(a - b) > 0.0001f; };

    if (differs(base.Color.r, settings.Color.r) ||
        differs(base.Color.g, settings.Color.g) ||
        differs(base.Color.b, settings.Color.b)) {
        override.Color = settings.Color;
    }
    if (differs(base.MetallicFactor, settings.MetallicFactor)) {
        override.MetallicFactor = settings.MetallicFactor;
    }
    if (differs(base.EmissiveColor.r, settings.EmissiveColor.r) ||
        differs(base.EmissiveColor.g, settings.EmissiveColor.g) ||
        differs(base.EmissiveColor.b, settings.EmissiveColor.b)) {
        override.EmissiveColor = settings.EmissiveColor;
    }
    if (differs(base.RoughnessFactor, settings.RoughnessFactor)) {
        override.RoughnessFactor = settings.RoughnessFactor;
    }
    if (differs(base.EmissiveFactor, settings.EmissiveFactor)) {
        override.EmissiveFactor = settings.EmissiveFactor;
    }
    if (base.AlphaMode != settings.AlphaMode) {
        override.AlphaMode = settings.AlphaMode;
    }
    if (differs(base.AlphaCutoff, settings.AlphaCutoff)) {
        override.AlphaCutoff = settings.AlphaCutoff;
    }
    if (differs(base.Opacity, settings.Opacity)) {
        override.Opacity = settings.Opacity;
    }
    if (differs(base.IOR, settings.IOR)) {
        override.IOR = settings.IOR;
    }
    if (base.DoubleSided != settings.DoubleSided) {
        override.DoubleSided = settings.DoubleSided;
    }
    return override;
}

b8 ReadAssimpMaterialSettings(const aiMaterial *material,
                              MaterialSettings &settings) {
    if (!material) {
        return false;
    }

    b8 found = false;
    aiColor3D color3;
    aiColor4D color4;
    f32 value;

    if (material->Get(AI_MATKEY_COLOR_DIFFUSE, color4) == AI_SUCCESS) {
        settings.Color = {color4.r, color4.g, color4.b};
        settings.Opacity = std::clamp(color4.a, 0.0f, 1.0f);
        found = true;
    }
    if (material->Get(AI_MATKEY_BASE_COLOR, color4) == AI_SUCCESS) {
        settings.Color = {color4.r, color4.g, color4.b};
        settings.Opacity = std::clamp(color4.a, 0.0f, 1.0f);
        found = true;
    }
    if (material->Get(AI_MATKEY_COLOR_EMISSIVE, color3) == AI_SUCCESS) {
        settings.EmissiveColor = {color3.r, color3.g, color3.b};
        found = true;
    }
    if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == AI_SUCCESS) {
        settings.RoughnessFactor = value;
        found = true;
    } else if (material->Get(AI_MATKEY_SHININESS, value) == AI_SUCCESS) {
        settings.RoughnessFactor =
            std::clamp(1.0f - (value / 256.0f), 0.05f, 1.0f);
        found = true;
    }
    if (material->Get(AI_MATKEY_METALLIC_FACTOR, value) == AI_SUCCESS) {
        settings.MetallicFactor = value;
        found = true;
    } else {
        aiColor3D specular;
        if (material->Get(AI_MATKEY_COLOR_SPECULAR, specular) == AI_SUCCESS) {
            const f32 luminance =
                0.299f * specular.r + 0.587f * specular.g + 0.114f * specular.b;
            settings.MetallicFactor = std::clamp(luminance, 0.0f, 1.0f);
            found = true;
        } else {
            settings.MetallicFactor = 0.0f;
        }
    }
    if (material->Get(AI_MATKEY_EMISSIVE_INTENSITY, value) == AI_SUCCESS) {
        settings.EmissiveFactor = value;
        found = true;
    } else if (settings.EmissiveColor.r > 0.0f ||
               settings.EmissiveColor.g > 0.0f ||
               settings.EmissiveColor.b > 0.0f) {
        settings.EmissiveFactor = 1.0f;
    }

    aiString alphaModeStr;
    if (material->Get(AI_MATKEY_GLTF_ALPHAMODE, alphaModeStr) == AI_SUCCESS &&
        alphaModeStr.length > 0) {
        settings.AlphaMode = ParseAlphaMode(alphaModeStr.C_Str());
        found = true;
    } else if (material->Get(AI_MATKEY_OPACITY, value) == AI_SUCCESS) {
        settings.Opacity = std::clamp(value, 0.0f, 1.0f);
        if (settings.Opacity < 0.999f) {
            settings.AlphaMode = AlphaMode::Blend;
        }
        found = true;
    }

    if (material->Get(AI_MATKEY_GLTF_ALPHACUTOFF, value) == AI_SUCCESS) {
        settings.AlphaCutoff = std::clamp(value, 0.0f, 1.0f);
        found = true;
    }

    if (material->Get(AI_MATKEY_REFRACTI, value) == AI_SUCCESS &&
        value >= 1.0f) {
        settings.IOR = std::clamp(value, 1.0f, 3.0f);
        found = true;
    }

    i32 twoSided = 0;
    if (material->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS) {
        settings.DoubleSided = (twoSided != 0);
        found = true;
    }

    if (material->Get(AI_MATKEY_TRANSMISSION_FACTOR, value) == AI_SUCCESS &&
        value > 1e-4f) {
        if (settings.AlphaMode == AlphaMode::Opaque) {
            settings.AlphaMode = AlphaMode::Blend;
            settings.Opacity = std::clamp(1.0f - value, 0.08f, 1.0f);
        }
        found = true;
    }

    return found;
}
} // namespace SnowEngine
