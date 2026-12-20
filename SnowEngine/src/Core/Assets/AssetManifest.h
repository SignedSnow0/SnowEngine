#pragma once

#include <filesystem>
#include <string>

#include "Core/Types.h"

namespace SnowEngine {
/// Current version of the on-disk asset manifest format.
constexpr u32 kAssetManifestVersion = 1;

/**
 * @brief Kinds of assets recognized by the manifest pipeline.
 */
enum class AssetKind {
    Unknown,          ///< Unrecognized file type.
    ModelManifest,    ///< A `.model.yaml` model manifest.
    MaterialManifest, ///< A `.material.yaml` material manifest.
    MaterialInstance, ///< A material instance manifest.
    Texture,          ///< An image file used as a texture.
    SourceModel,      ///< A source model file (e.g. glTF, OBJ).
    Other,            ///< A recognized but uncategorized file.
};

/** Classifies an asset by its filename. Manifest suffixes are checked first,
 *  so a texture named "foo.material.yaml.png" still resolves as a texture. */
AssetKind ClassifyAsset(const std::filesystem::path &path);

/**
 * @brief Checks whether a file is a supported model source format.
 *
 * @param path The file path to check.
 * @return b8 True if the model format is supported.
 */
b8 IsSupportedModelSource(const std::filesystem::path &path);
/**
 * @brief Checks whether a file is a supported texture image format.
 *
 * @param path The file path to check.
 * @return b8 True if the image format is supported.
 */
b8 IsTextureFile(const std::filesystem::path &path);

/** Resolves a manifest-stored path relative to the manifest that contains it.
 *  Absolute paths are returned unchanged. */
std::filesystem::path
ResolveAssetPath(const std::filesystem::path &manifestPath,
                 const std::string &storedPath);

/** Converts a target path to a string relative to the folder that contains the
 *  given manifest file. Falls back to the filename if a relative path cannot be
 *  produced. */
std::string RelativeAssetPath(const std::filesystem::path &manifestPath,
                              const std::filesystem::path &target);

/** Replaces characters that are awkward in filenames and collapses runs of
 *  separators. Returns "Asset" if nothing usable remains. */
std::string SanitizeAssetName(const std::string &name);

/** Returns desiredPath if it does not exist, otherwise appends _1, _2, ... */
std::filesystem::path MakeUniquePath(const std::filesystem::path &desiredPath);

/** Walks up from a path until it finds a directory named "Assets". Returns an
 *  empty path when none exists. */
std::filesystem::path FindAssetsRoot(const std::filesystem::path &path);

/** Joins a node path used by model manifests. */
std::string JoinNodePath(const std::string &parent, const std::string &name);
} // namespace SnowEngine
