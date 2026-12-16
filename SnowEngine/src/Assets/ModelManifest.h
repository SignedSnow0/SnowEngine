#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
struct ModelImportSettings {
    b8 Triangulate{true};
    b8 FlipUVs{true};
    b8 SmoothNormals{true};
    b8 Tangents{true};
};

/** One material slot in the source model. `Node` is the slash-separated node
 *  path from the scene root and `Mesh` is the mesh index inside that node. */
struct ModelMaterialBinding {
    std::string Node;
    u32 Mesh{0};
    std::string SourceMaterial;
    std::string Material;
};

struct ModelManifest {
    std::string Name;
    std::string Source; // relative to the manifest
    std::string SourceHash;
    ModelImportSettings Import;
    std::vector<ModelMaterialBinding> Materials;
    std::filesystem::path ManifestPath;

    std::filesystem::path SourcePath() const;
};

std::optional<ModelManifest> LoadModelManifest(const std::filesystem::path &path);
b8 SaveModelManifest(const ModelManifest &manifest,
                     const std::filesystem::path &path);
} // namespace SnowEngine
