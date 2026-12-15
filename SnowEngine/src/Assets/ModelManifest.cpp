#include "ModelManifest.h"

#include <fstream>
#include <string_view>

#include <yaml-cpp/yaml.h>

#include "Assets/AssetManifest.h"
#include "Core/FileUtils.h"
#include "Core/Logger.h"

namespace SnowEngine {
std::filesystem::path ModelManifest::SourcePath() const {
    return ResolveAssetPath(ManifestPath, Source);
}

std::optional<ModelManifest> LoadModelManifest(
    const std::filesystem::path &path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        LOG_ERROR("Model manifest does not exist: {}", path.string());
        return std::nullopt;
    }

    try {
        const YAML::Node root = YAML::LoadFile(path.string());
        if (!root.IsMap()) {
            LOG_ERROR("Model manifest is not a map: {}", path.string());
            return std::nullopt;
        }

        const u32 version = root["version"].as<u32>(0);
        if (version != kAssetManifestVersion) {
            LOG_ERROR("Unsupported model manifest version {} in {} (expected "
                      "{})",
                      version, path.string(), kAssetManifestVersion);
            return std::nullopt;
        }

        ModelManifest manifest;
        manifest.ManifestPath = std::filesystem::absolute(path);
        manifest.Name = root["name"].as<std::string>(path.stem().string());
        manifest.Source = root["source"].as<std::string>("");
        manifest.SourceHash = root["source_hash"].as<std::string>("");

        if (manifest.Source.empty()) {
            LOG_ERROR("Model manifest has no source: {}", path.string());
            return std::nullopt;
        }

        if (const YAML::Node import = root["import"]; import &&
                                                   import.IsMap()) {
            manifest.Import.Triangulate =
                import["triangulate"].as<b8>(true);
            manifest.Import.FlipUVs = import["flip_uvs"].as<b8>(true);
            manifest.Import.SmoothNormals =
                import["smooth_normals"].as<b8>(true);
            manifest.Import.Tangents = import["tangents"].as<b8>(true);
        }

        if (const YAML::Node materials = root["materials"];
            materials && materials.IsSequence()) {
            for (const auto &entry : materials) {
                if (!entry.IsMap()) {
                    continue;
                }
                ModelMaterialBinding binding;
                binding.Node = entry["node"].as<std::string>("");
                binding.Mesh = entry["mesh"].as<u32>(0);
                binding.SourceMaterial =
                    entry["source_material"].as<std::string>("");
                binding.Material = entry["material"].as<std::string>("");
                if (!binding.Material.empty()) {
                    manifest.Materials.push_back(std::move(binding));
                }
            }
        }

        return manifest;
    } catch (const std::exception &exception) {
        LOG_ERROR("Failed to parse model manifest {}: {}", path.string(),
                  exception.what());
        return std::nullopt;
    }
}

b8 SaveModelManifest(const ModelManifest &manifest,
                     const std::filesystem::path &path) {
    YAML::Emitter out;
    out << YAML::BeginMap << YAML::Key << "version" << YAML::Value
        << kAssetManifestVersion << YAML::Key << "kind" << YAML::Value
        << "model" << YAML::Key << "name" << YAML::Value << manifest.Name
        << YAML::Key << "source" << YAML::Value << manifest.Source;

    if (!manifest.SourceHash.empty()) {
        out << YAML::Key << "source_hash" << YAML::Value
            << manifest.SourceHash;
    }

    out << YAML::Key << "import" << YAML::Value << YAML::BeginMap
        << YAML::Key << "triangulate" << YAML::Value
        << static_cast<bool>(manifest.Import.Triangulate) << YAML::Key
        << "flip_uvs" << YAML::Value
        << static_cast<bool>(manifest.Import.FlipUVs) << YAML::Key
        << "smooth_normals" << YAML::Value
        << static_cast<bool>(manifest.Import.SmoothNormals) << YAML::Key
        << "tangents" << YAML::Value
        << static_cast<bool>(manifest.Import.Tangents) << YAML::EndMap;

    out << YAML::Key << "materials" << YAML::Value << YAML::BeginSeq;
    for (const auto &binding : manifest.Materials) {
        out << YAML::BeginMap << YAML::Key << "node" << YAML::Value
            << binding.Node << YAML::Key << "mesh" << YAML::Value
            << binding.Mesh << YAML::Key << "source_material" << YAML::Value
            << binding.SourceMaterial << YAML::Key << "material"
            << YAML::Value << binding.Material << YAML::EndMap;
    }
    out << YAML::EndSeq << YAML::EndMap;

    if (!out.good()) {
        LOG_ERROR("Failed to emit model manifest for {}", path.string());
        return false;
    }

    return WriteTextFileAtomic(path, out.c_str());
}
} // namespace SnowEngine
