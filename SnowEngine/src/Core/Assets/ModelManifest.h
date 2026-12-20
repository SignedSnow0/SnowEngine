#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Options applied when importing a source model.
 */
struct ModelImportSettings {
    b8 Triangulate{true};   ///< Triangulates non-triangular meshes.
    b8 FlipUVs{true};       ///< Flips texture coordinates vertically.
    b8 SmoothNormals{true}; ///< Generates smooth vertex normals.
    b8 Tangents{true};      ///< Generates tangent frames for normal mapping.
};

/** One material slot in the source model. `Node` is the slash-separated node
 *  path from the scene root and `Mesh` is the mesh index inside that node. */
struct ModelMaterialBinding {
    std::string Node; ///< Slash-separated node path from the scene root.
    u32 Mesh{0};      ///< Mesh index inside the node.
    std::string SourceMaterial; ///< Material name in the source model.
    std::string Material;       ///< Linked material manifest path.
};

/**
 * @brief Serialized description of a model asset and its material bindings.
 */
struct ModelManifest {
    std::string Name;       ///< Model asset name.
    std::string Source;     ///< Source model path, relative to the manifest.
    std::string SourceHash; ///< Hash of the source file contents.
    ModelImportSettings Import;                  ///< Import settings used.
    std::vector<ModelMaterialBinding> Materials; ///< Material slot bindings.
    std::filesystem::path ManifestPath; ///< Location of the manifest file.

    /**
     * @brief Resolves the absolute path of the source model file.
     *
     * @return std::filesystem::path The resolved source model path.
     */
    std::filesystem::path SourcePath() const;
};

/**
 * @brief Loads a model manifest from disk.
 *
 * @param path The manifest file path.
 * @return std::optional<ModelManifest> The loaded manifest, or std::nullopt on
 * failure.
 */
std::optional<ModelManifest>
LoadModelManifest(const std::filesystem::path &path);
/**
 * @brief Saves a model manifest to disk.
 *
 * @param manifest The manifest to write.
 * @param path The destination file path.
 * @return b8 True if the manifest was saved successfully.
 */
b8 SaveModelManifest(const ModelManifest &manifest,
                     const std::filesystem::path &path);
} // namespace SnowEngine
