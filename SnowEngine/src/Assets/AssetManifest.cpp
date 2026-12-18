#include "Assets/AssetManifest.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace SnowEngine {
namespace {
std::string ToLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

b8 EndsWith(const std::string &value, const std::string &suffix) {
    if (suffix.size() > value.size()) {
        return false;
    }
    return std::equal(suffix.rbegin(), suffix.rend(), value.rbegin());
}
} // namespace

AssetKind ClassifyAsset(const std::filesystem::path &path) {
    const std::string fileName = ToLower(path.filename().string());

    if (EndsWith(fileName, ".model.yaml")) {
        return AssetKind::ModelManifest;
    }
    if (EndsWith(fileName, ".material.yaml")) {
        return AssetKind::MaterialManifest;
    }
    if (EndsWith(fileName, ".instance.yaml")) {
        return AssetKind::MaterialInstance;
    }
    if (IsTextureFile(path)) {
        return AssetKind::Texture;
    }
    if (IsSupportedModelSource(path)) {
        return AssetKind::SourceModel;
    }
    return AssetKind::Other;
}

b8 IsSupportedModelSource(const std::filesystem::path &path) {
    static constexpr const char *kExtensions[] = {
        ".glb", ".gltf", ".fbx", ".obj", ".dae", ".ply", ".stl", ".3ds",
    };

    const std::string extension = ToLower(path.extension().string());
    for (const char *candidate : kExtensions) {
        if (extension == candidate) {
            return true;
        }
    }
    return false;
}

b8 IsTextureFile(const std::filesystem::path &path) {
    static constexpr const char *kExtensions[] = {
        ".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".ktx", ".dds",
    };

    const std::string extension = ToLower(path.extension().string());
    for (const char *candidate : kExtensions) {
        if (extension == candidate) {
            return true;
        }
    }
    return false;
}

std::filesystem::path ResolveAssetPath(const std::filesystem::path &manifestPath,
                                       const std::string &storedPath) {
    std::filesystem::path value(storedPath);
    if (value.is_absolute()) {
        return value.lexically_normal();
    }

    return (manifestPath.parent_path() / value).lexically_normal();
}

std::string RelativeAssetPath(const std::filesystem::path &manifestPath,
                              const std::filesystem::path &target) {
    std::error_code ec;
    std::filesystem::path relative = std::filesystem::relative(
        target, manifestPath.parent_path(), ec);
    if (ec || relative.empty()) {
        relative = target.filename();
    }
    return relative.generic_string();
}

std::string SanitizeAssetName(const std::string &name) {
    std::string result;
    result.reserve(name.size());

    b8 lastWasSeparator = false;
    for (const char character : name) {
        const unsigned char value = static_cast<unsigned char>(character);
        const b8 allowed = std::isalnum(value) || character == '_' ||
                           character == '-';
        if (allowed) {
            result.push_back(character);
            lastWasSeparator = false;
        } else if (!lastWasSeparator) {
            result.push_back('_');
            lastWasSeparator = true;
        }
    }

    while (!result.empty() &&
           (result.back() == '_' || result.back() == '-')) {
        result.pop_back();
    }
    while (!result.empty() &&
           (result.front() == '_' || result.front() == '-')) {
        result.erase(result.begin());
    }

    if (result.empty()) {
        result = "Asset";
    }
    return result;
}

std::filesystem::path MakeUniquePath(const std::filesystem::path &desiredPath) {
    std::error_code ec;
    if (!std::filesystem::exists(desiredPath, ec)) {
        return desiredPath;
    }

    const std::filesystem::path parent = desiredPath.parent_path();
    const std::string fileName = desiredPath.filename().string();
    const std::string lowerFileName = ToLower(fileName);

    std::string stem;
    std::string extension;
    static constexpr const char *kCompoundSuffixes[] = {
        ".model.yaml",
        ".material.yaml",
        ".instance.yaml",
    };
    b8 matchedCompound = false;
    for (const char *suffix : kCompoundSuffixes) {
        const std::string suffixStr(suffix);
        if (EndsWith(lowerFileName, suffixStr) &&
            fileName.size() > suffixStr.size()) {
            const size_t split = fileName.size() - suffixStr.size();
            stem = fileName.substr(0, split);
            extension = fileName.substr(split);
            matchedCompound = true;
            break;
        }
    }
    if (!matchedCompound) {
        stem = desiredPath.stem().string();
        extension = desiredPath.extension().string();
    }

    for (u32 index = 1; index < 10000; ++index) {
        std::filesystem::path candidate =
            parent / (stem + "_" + std::to_string(index) + extension);
        if (!std::filesystem::exists(candidate, ec)) {
            return candidate;
        }
    }

    return desiredPath;
}

std::filesystem::path FindAssetsRoot(const std::filesystem::path &path) {
    std::filesystem::path current = path;
    std::error_code ec;
    if (std::filesystem::is_regular_file(current, ec)) {
        current = current.parent_path();
    }

    while (!current.empty()) {
        if (current.filename() == "Assets") {
            return current;
        }
        const std::filesystem::path parent = current.parent_path();
        if (parent == current) {
            break;
        }
        current = parent;
    }

    return {};
}

std::string JoinNodePath(const std::string &parent, const std::string &name) {
    if (parent.empty()) {
        return name;
    }
    if (name.empty()) {
        return parent;
    }
    return parent + "/" + name;
}
} // namespace SnowEngine
