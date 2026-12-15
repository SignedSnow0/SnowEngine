#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Assets/MaterialManifest.h"
#include "Assets/ModelManifest.h"

namespace SnowEngine {
struct ModelImportOptions {
    std::string Name;
};

struct ModelImportResult {
    b8 Success{false};
    std::string Error;
    std::filesystem::path ManifestPath;
    std::vector<std::filesystem::path> GeneratedMaterials;
};

/**
 * Imports source models into a project asset tree.
 *
 * ImportModel copies the source (and companion files) into
 * Assets/Models/<Name>/Source, extracts or copies textures into
 * Assets/Models/<Name>/Textures, writes one material manifest per source
 * material under Assets/Materials, and finally writes <Name>.model.yaml.
 */
class AssetImporter {
public:
    static ModelImportResult
    ImportModel(const std::filesystem::path &sourcePath,
                const std::filesystem::path &projectRoot,
                const ModelImportOptions &options = {});

    /** Rebuilds an existing model manifest from its source while preserving
     *  existing material manifest links. */
    static ModelImportResult
    ReimportModel(const std::filesystem::path &manifestPath);

    /** Writes a material instance manifest that inherits from baseMaterialPath.
     *  Texture paths are absolute source paths and are stored relative to the
     *  generated manifest. */
    static std::filesystem::path CreateMaterialInstance(
        const std::filesystem::path &baseMaterialPath,
        const std::string &suggestedName,
        const MaterialSettingsOverride &settings,
        const std::vector<std::pair<std::string, std::filesystem::path>>
            &textures);
};
} // namespace SnowEngine
