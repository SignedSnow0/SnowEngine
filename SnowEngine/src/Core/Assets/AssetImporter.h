#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Core/Assets/MaterialManifest.h"
#include "Core/Assets/ModelManifest.h"

namespace SnowEngine {
/**
 * @brief Options controlling how a source model is imported.
 */
struct ModelImportOptions {
    std::string
        Name; ///< Overrides the asset name; empty derives it from the source.
};

/**
 * @brief Outcome of a model import or reimport operation.
 */
struct ModelImportResult {
    b8 Success{false}; ///< True if the import completed successfully.
    std::string Error; ///< Error description when Success is false.
    std::filesystem::path ManifestPath; ///< Path to the written model manifest.
    std::vector<std::filesystem::path>
        GeneratedMaterials; ///< Material manifests written.
};

/**
 * @brief Imports source models into a project asset tree.
 *
 * ImportModel copies the source (and companion files) into
 * Assets/Models/<Name>/Source, extracts or copies textures into
 * Assets/Models/<Name>/Textures, writes one material manifest per source
 * material under Assets/Materials, and finally writes <Name>.model.yaml.
 */
class AssetImporter {
public:
    /**
     * @brief Imports a model file into the project's asset tree.
     *
     * @param sourcePath The source model file to import.
     * @param projectRoot The root directory of the target project.
     * @param options Optional import settings.
     * @return ModelImportResult The import result and generated manifests.
     */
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
