#include "AssetImporter.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "Assets/AssetManifest.h"
#include "Core/FileUtils.h"
#include "Core/Logger.h"

namespace SnowEngine {
namespace {
struct TextureSlot {
    aiTextureType Type;
    const char *Binding;
};

constexpr std::array<TextureSlot, 9> kTextureSlots = {{
    {aiTextureType_BASE_COLOR, "uAlbedoMap"},
    {aiTextureType_DIFFUSE, "uAlbedoMap"},
    {aiTextureType_NORMALS, "uNormalMap"},
    {aiTextureType_GLTF_METALLIC_ROUGHNESS, "uMetallicRoughnessMap"},
    {aiTextureType_METALNESS, "uMetallicRoughnessMap"},
    {aiTextureType_DIFFUSE_ROUGHNESS, "uMetallicRoughnessMap"},
    {aiTextureType_AMBIENT_OCCLUSION, "uAmbientOcclusionMap"},
    {aiTextureType_LIGHTMAP, "uAmbientOcclusionMap"},
    {aiTextureType_EMISSIVE, "uEmissionMap"},
}};

std::string FormatHash(u64 hash) {
    std::ostringstream stream;
    stream << "fnv1a:" << std::hex << hash;
    return stream.str();
}

std::string NodeName(const aiNode *node, u32 fallbackIndex) {
    if (node && node->mName.length > 0) {
        return node->mName.C_Str();
    }
    return "Node_" + std::to_string(fallbackIndex);
}

std::string NodePath(const aiNode *node, const std::string &parent,
                     u32 fallbackIndex) {
    return JoinNodePath(parent, NodeName(node, fallbackIndex));
}

std::string MaterialName(const aiMaterial *material, u32 materialIndex) {
    if (material) {
        const aiString name = material->GetName();
        if (name.length > 0) {
            return name.C_Str();
        }
    }
    return "Material_" + std::to_string(materialIndex);
}

unsigned int AssimpFlags(const ModelImportSettings &settings) {
    unsigned int flags = aiProcess_Triangulate;
    if (settings.FlipUVs) {
        flags |= aiProcess_FlipUVs;
    }
    if (settings.SmoothNormals) {
        flags |= aiProcess_GenSmoothNormals;
    }
    if (settings.Tangents) {
        flags |= aiProcess_CalcTangentSpace;
    }
    return flags;
}

std::filesystem::path MakeUniqueDirectory(
    const std::filesystem::path &desiredPath) {
    std::error_code ec;
    if (!std::filesystem::exists(desiredPath, ec)) {
        return desiredPath;
    }

    for (u32 index = 1; index < 10000; ++index) {
        std::filesystem::path candidate =
            desiredPath.parent_path() /
            (desiredPath.filename().string() + "_" + std::to_string(index));
        if (!std::filesystem::exists(candidate, ec)) {
            return candidate;
        }
    }
    return desiredPath;
}

std::string TrimWhitespace(const std::string &value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

b8 CopyRelativeDependency(const std::filesystem::path &baseDir,
                          const std::filesystem::path &destRoot,
                          const std::string &rawRelPath,
                          std::unordered_set<std::string> &copiedSet,
                          std::string &error) {
    std::string cleaned = TrimWhitespace(rawRelPath);
    if (cleaned.empty() || cleaned.rfind("data:", 0) == 0 ||
        cleaned.rfind("http://", 0) == 0 || cleaned.rfind("https://", 0) == 0) {
        return true;
    }
    if (cleaned.rfind("file://", 0) == 0) {
        cleaned = cleaned.substr(7);
    }
    if (cleaned.size() >= 2 && cleaned.front() == '"' &&
        cleaned.back() == '"') {
        cleaned = cleaned.substr(1, cleaned.size() - 2);
    }
    std::replace(cleaned.begin(), cleaned.end(), '\\', '/');

    std::filesystem::path relPath(cleaned);
    if (relPath.is_absolute()) {
        return true;
    }
    relPath = relPath.lexically_normal();
    // Do not traverse outside the source folder into unrelated directories.
    if (relPath.empty() || *relPath.begin() == "..") {
        return true;
    }

    std::error_code ec;
    const std::filesystem::path srcFile = (baseDir / relPath).lexically_normal();
    if (!std::filesystem::is_regular_file(srcFile, ec)) {
        return true;
    }

    const std::string key = relPath.generic_string();
    if (!copiedSet.insert(key).second) {
        return true;
    }

    const std::filesystem::path target = destRoot / relPath;
    std::filesystem::create_directories(target.parent_path(), ec);
    if (ec) {
        error = "Failed to create directory " +
                target.parent_path().string() + ": " + ec.message();
        return false;
    }
    std::filesystem::copy_file(
        srcFile, target, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "Failed to copy companion file " + srcFile.string() + ": " +
                ec.message();
        return false;
    }
    return true;
}

b8 CopyGltfCompanions(const std::filesystem::path &sourcePath,
                      const std::filesystem::path &sourceDirectory,
                      std::string &error) {
    std::ifstream in(sourcePath, std::ios::binary);
    if (!in.is_open()) {
        return true;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string content = ss.str();

    std::unordered_set<std::string> copied;
    size_t pos = 0;
    while ((pos = content.find("\"uri\"", pos)) != std::string::npos) {
        pos += 5;
        const size_t colon = content.find(':', pos);
        if (colon == std::string::npos) {
            break;
        }
        const size_t openQuote = content.find('"', colon + 1);
        if (openQuote == std::string::npos) {
            break;
        }
        size_t closeQuote = openQuote + 1;
        while (closeQuote < content.size()) {
            if (content[closeQuote] == '\\') {
                closeQuote += 2;
                continue;
            }
            if (content[closeQuote] == '"') {
                break;
            }
            ++closeQuote;
        }
        if (closeQuote >= content.size()) {
            break;
        }
        const std::string uri =
            content.substr(openQuote + 1, closeQuote - openQuote - 1);
        if (!CopyRelativeDependency(sourcePath.parent_path(), sourceDirectory,
                                    uri, copied, error)) {
            return false;
        }
        pos = closeQuote + 1;
    }
    return true;
}

b8 CopyMtlTextures(const std::filesystem::path &mtlPath,
                   const std::filesystem::path &baseDir,
                   const std::filesystem::path &sourceDirectory,
                   std::unordered_set<std::string> &copied,
                   std::string &error) {
    std::ifstream in(mtlPath);
    if (!in.is_open()) {
        return true;
    }
    std::string line;
    while (std::getline(in, line)) {
        const std::string trimmed = TrimWhitespace(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        std::istringstream iss(trimmed);
        std::string keyword;
        iss >> keyword;
        std::transform(
            keyword.begin(), keyword.end(), keyword.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (keyword.rfind("map_", 0) == 0 || keyword == "bump" ||
            keyword == "disp" || keyword == "decal" || keyword == "refl" ||
            keyword == "norm") {
            // Skip MTL texture options (e.g. -bm 1.0, -o u v w) and grab the
            // trailing filename token.
            std::string token;
            std::string lastToken;
            while (iss >> token) {
                lastToken = token;
            }
            if (!lastToken.empty()) {
                const std::filesystem::path relToBase =
                    (mtlPath.parent_path() / lastToken)
                        .lexically_relative(baseDir);
                if (!CopyRelativeDependency(baseDir, sourceDirectory,
                                            relToBase.generic_string(), copied,
                                            error)) {
                    return false;
                }
            }
        }
    }
    return true;
}

b8 CopyObjCompanions(const std::filesystem::path &sourcePath,
                     const std::filesystem::path &sourceDirectory,
                     std::string &error) {
    std::ifstream in(sourcePath);
    if (!in.is_open()) {
        return true;
    }
    std::unordered_set<std::string> copied;
    std::string line;
    while (std::getline(in, line)) {
        const std::string trimmed = TrimWhitespace(line);
        if (trimmed.size() > 7 && trimmed.rfind("mtllib", 0) == 0 &&
            (trimmed[6] == ' ' || trimmed[6] == '\t')) {
            const std::string mtlRel = TrimWhitespace(trimmed.substr(7));
            if (!CopyRelativeDependency(sourcePath.parent_path(),
                                        sourceDirectory, mtlRel, copied,
                                        error)) {
                return false;
            }
            const std::filesystem::path mtlAbs =
                (sourcePath.parent_path() / mtlRel).lexically_normal();
            if (!CopyMtlTextures(mtlAbs, sourcePath.parent_path(),
                                 sourceDirectory, copied, error)) {
                return false;
            }
        }
    }
    return true;
}

b8 CopyDaeCompanions(const std::filesystem::path &sourcePath,
                     const std::filesystem::path &sourceDirectory,
                     std::string &error) {
    std::ifstream in(sourcePath, std::ios::binary);
    if (!in.is_open()) {
        return true;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string content = ss.str();

    std::unordered_set<std::string> copied;
    size_t pos = 0;
    while ((pos = content.find("<init_from>", pos)) != std::string::npos) {
        pos += 11;
        const size_t end = content.find("</init_from>", pos);
        if (end == std::string::npos) {
            break;
        }
        const std::string ref = content.substr(pos, end - pos);
        if (!CopyRelativeDependency(sourcePath.parent_path(), sourceDirectory,
                                    ref, copied, error)) {
            return false;
        }
        pos = end + 12;
    }
    return true;
}

std::filesystem::path CopySourceIntoProject(
    const std::filesystem::path &sourcePath,
    const std::filesystem::path &modelDirectory, std::string &error) {
    const std::filesystem::path sourceDirectory = modelDirectory / "Source";
    std::error_code ec;
    std::filesystem::create_directories(sourceDirectory, ec);
    if (ec) {
        error = "Failed to create source directory: " + ec.message();
        return {};
    }

    std::string extension = sourcePath.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    // Multi-file formats reference companion buffers/materials/textures
    // relative to the source file. Copy only those referenced companions rather
    // than sweeping unrelated files from the parent folder (e.g. Downloads).
    if (extension == ".gltf") {
        if (!CopyGltfCompanions(sourcePath, sourceDirectory, error)) {
            return {};
        }
    } else if (extension == ".obj") {
        if (!CopyObjCompanions(sourcePath, sourceDirectory, error)) {
            return {};
        }
    } else if (extension == ".dae") {
        if (!CopyDaeCompanions(sourcePath, sourceDirectory, error)) {
            return {};
        }
    }

    const std::filesystem::path target = sourceDirectory / sourcePath.filename();
    std::filesystem::copy_file(sourcePath, target,
                               std::filesystem::copy_options::overwrite_existing,
                               ec);
    if (ec) {
        error = "Failed to copy model source: " + ec.message();
        return {};
    }
    return target;
}

b8 WriteEmbeddedTexture(const aiTexture *texture,
                        const std::filesystem::path &outputPath,
                        std::string &error) {
    if (!texture || !texture->pcData) {
        error = "Embedded texture has no pixel data.";
        return false;
    }

    if (texture->mHeight == 0) {
        int width = 0;
        int height = 0;
        int channels = 0;
        stbi_uc *pixels = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc *>(texture->pcData),
            static_cast<int>(texture->mWidth), &width, &height, &channels, 4);
        if (!pixels) {
            error = "Failed to decode an embedded texture.";
            return false;
        }

        const int written =
            stbi_write_png(outputPath.string().c_str(), width, height, 4,
                           pixels, width * 4);
        stbi_image_free(pixels);
        if (written == 0) {
            error = "Failed to write embedded texture " + outputPath.string();
            return false;
        }
        return true;
    }

    std::vector<u8> pixels(static_cast<size_t>(texture->mWidth) *
                           texture->mHeight * 4);
    for (u32 i = 0; i < texture->mWidth * texture->mHeight; ++i) {
        const aiTexel &texel = texture->pcData[i];
        pixels[i * 4 + 0] = texel.r;
        pixels[i * 4 + 1] = texel.g;
        pixels[i * 4 + 2] = texel.b;
        pixels[i * 4 + 3] = texel.a;
    }

    const int written = stbi_write_png(
        outputPath.string().c_str(), static_cast<int>(texture->mWidth),
        static_cast<int>(texture->mHeight), 4, pixels.data(),
        static_cast<int>(texture->mWidth) * 4);
    if (written == 0) {
        error = "Failed to write embedded texture " + outputPath.string();
        return false;
    }
    return true;
}

std::string EmbeddedTextureFileName(const aiTexture *texture,
                                    const std::string &materialName,
                                    const std::string &binding) {
    std::filesystem::path name;
    if (texture && texture->mFilename.length > 0) {
        name = std::filesystem::path(texture->mFilename.C_Str()).filename();
    }

    if (name.empty()) {
        name = SanitizeAssetName(materialName) + "_" + binding;
    }

    std::string stem = SanitizeAssetName(name.stem().string());
    return stem + ".png";
}

std::filesystem::path ResolveTexture(
    const aiScene *scene, const aiMaterial *material, aiTextureType type,
    const std::string &materialName, const std::string &binding,
    const std::filesystem::path &sourceDirectory,
    const std::filesystem::path &textureDirectory,
    std::unordered_map<std::string, std::filesystem::path> &textureCache,
    std::string &error) {
    aiString texturePath;
    if (material->GetTexture(type, 0, &texturePath) != AI_SUCCESS ||
        texturePath.length == 0) {
        return {};
    }

    const std::string storedPath = texturePath.C_Str();
    if (storedPath.empty()) {
        return {};
    }

    if (storedPath[0] == '*') {
        const i32 textureIndex = std::atoi(storedPath.c_str() + 1);
        if (textureIndex < 0 ||
            static_cast<u32>(textureIndex) >= scene->mNumTextures) {
            LOG_WARNING("Invalid embedded texture index {} in material {}",
                        textureIndex, materialName);
            return {};
        }

        const aiTexture *texture = scene->mTextures[textureIndex];
        const std::string cacheKey =
            "embedded:" + std::to_string(textureIndex);
        if (const auto cached = textureCache.find(cacheKey);
            cached != textureCache.end()) {
            return cached->second;
        }

        std::filesystem::path outputPath =
            MakeUniquePath(textureDirectory /
                           EmbeddedTextureFileName(texture, materialName,
                                                   binding));
        if (!WriteEmbeddedTexture(texture, outputPath, error)) {
            return {};
        }
        textureCache[cacheKey] = outputPath;
        return outputPath;
    }

    const std::filesystem::path absolute =
        (sourceDirectory / std::filesystem::path(storedPath)).lexically_normal();
    const std::string cacheKey = absolute.string();
    if (const auto cached = textureCache.find(cacheKey);
        cached != textureCache.end()) {
        return cached->second;
    }

    std::error_code ec;
    if (!std::filesystem::exists(absolute, ec)) {
        LOG_WARNING("Texture referenced by material {} was not found: {}",
                    materialName, absolute.string());
        return {};
    }

    std::filesystem::path fileName = absolute.filename();
    fileName = SanitizeAssetName(fileName.stem().string()) + fileName.extension().string();
    const std::filesystem::path outputPath =
        MakeUniquePath(textureDirectory / fileName);

    std::filesystem::copy_file(absolute, outputPath,
                               std::filesystem::copy_options::overwrite_existing,
                               ec);
    if (ec) {
        error = "Failed to copy texture " + absolute.string() + ": " +
                ec.message();
        return {};
    }

    textureCache[cacheKey] = outputPath;
    return outputPath;
}

std::filesystem::path CreateMaterialManifest(
    const aiScene *scene, u32 materialIndex,
    const std::filesystem::path &materialsDirectory,
    const std::filesystem::path &textureDirectory,
    const std::filesystem::path &sourceDirectory, const std::string &modelName,
    std::unordered_map<std::string, std::filesystem::path> &textureCache,
    std::string &error) {
    if (materialIndex >= scene->mNumMaterials) {
        error = "Model references an invalid material index.";
        return {};
    }

    const aiMaterial *sourceMaterial = scene->mMaterials[materialIndex];
    const std::string sourceName = MaterialName(sourceMaterial, materialIndex);
    const std::string assetName =
        SanitizeAssetName(modelName + "_" + sourceName);

    std::filesystem::path manifestPath =
        MakeUniquePath(materialsDirectory / (assetName + ".material.yaml"));

    MaterialManifest manifest;
    manifest.Name = sourceName;
    manifest.ManifestPath = manifestPath;
    ReadAssimpMaterialSettings(sourceMaterial, manifest.Settings);

    std::unordered_set<std::string> boundSlots;
    for (const TextureSlot &slot : kTextureSlots) {
        if (boundSlots.contains(slot.Binding)) {
            continue;
        }
        const std::filesystem::path texturePath = ResolveTexture(
            scene, sourceMaterial, slot.Type, sourceName, slot.Binding,
            sourceDirectory, textureDirectory, textureCache, error);
        if (texturePath.empty()) {
            continue;
        }
        boundSlots.insert(slot.Binding);
        manifest.Textures.push_back(
            {slot.Binding, RelativeAssetPath(manifestPath, texturePath)});
    }

    // The material name comes from the source; keep the model prefix as the
    // display name for clarity when the same material name appears in several
    // models.
    manifest.Name = modelName + " " + sourceName;

    if (!SaveMaterialManifest(manifest, manifestPath)) {
        error = "Failed to write material manifest " + manifestPath.string();
        return {};
    }

    return manifestPath;
}

struct BindingMaps {
    std::unordered_map<std::string, std::string> BySlot;
    std::unordered_map<std::string, std::string> BySourceMaterial;
};

BindingMaps BuildBindingMaps(const ModelManifest *manifest) {
    BindingMaps maps;
    if (!manifest) {
        return maps;
    }

    for (const auto &binding : manifest->Materials) {
        const std::string slotKey =
            binding.Node + "|" + std::to_string(binding.Mesh);
        maps.BySlot[slotKey] = binding.Material;
        if (!binding.SourceMaterial.empty()) {
            maps.BySourceMaterial[binding.SourceMaterial] = binding.Material;
        }
    }
    return maps;
}

struct GeneratedBinding {
    ModelMaterialBinding Binding;
    std::filesystem::path MaterialPath;
};

void CollectBindings(const aiScene *scene, const aiNode *node,
                     const std::string &parentPath, u32 nodeIndex,
                     const std::filesystem::path &modelDirectory,
                     const std::filesystem::path &materialsDirectory,
                     const std::filesystem::path &textureDirectory,
                     const std::filesystem::path &sourceDirectory,
                     const std::string &modelName,
                     const std::filesystem::path &existingManifestPath,
                     const BindingMaps &existing,
                     std::unordered_map<u32, std::filesystem::path>
                         &materialCache,
                     std::unordered_map<std::string, std::filesystem::path>
                         &textureCache,
                     std::vector<GeneratedBinding> &bindings,
                     std::vector<std::filesystem::path> &generatedMaterials,
                     std::string &error) {
    if (!node || !error.empty()) {
        return;
    }

    const std::string path = NodePath(node, parentPath, nodeIndex);

    for (u32 meshIndex = 0; meshIndex < node->mNumMeshes; ++meshIndex) {
        const u32 sourceMeshIndex = node->mMeshes[meshIndex];
        if (sourceMeshIndex >= scene->mNumMeshes) {
            continue;
        }
        const aiMesh *mesh = scene->mMeshes[sourceMeshIndex];
        const u32 materialIndex = mesh->mMaterialIndex;

        GeneratedBinding binding;
        binding.Binding.Node = path;
        binding.Binding.Mesh = meshIndex;
        const aiMaterial *sourceMaterial =
            materialIndex < scene->mNumMaterials
                ? scene->mMaterials[materialIndex]
                : nullptr;
        binding.Binding.SourceMaterial =
            MaterialName(sourceMaterial, materialIndex);

        const std::string slotKey =
            path + "|" + std::to_string(meshIndex);
        if (!existing.BySlot.empty() || !existing.BySourceMaterial.empty()) {
            const std::string *material = nullptr;
            if (const auto found = existing.BySlot.find(slotKey);
                found != existing.BySlot.end()) {
                material = &found->second;
            } else if (const auto found =
                           existing.BySourceMaterial.find(
                               binding.Binding.SourceMaterial);
                       found != existing.BySourceMaterial.end()) {
                material = &found->second;
            }

            if (material) {
                const std::filesystem::path materialPath =
                    ResolveAssetPath(existingManifestPath, *material);
                if (std::filesystem::exists(materialPath)) {
                    binding.Binding.Material = *material;
                    binding.MaterialPath = materialPath;
                    bindings.push_back(std::move(binding));
                    continue;
                }
            }
        }

        std::filesystem::path materialPath;
        if (const auto cached = materialCache.find(materialIndex);
            cached != materialCache.end()) {
            materialPath = cached->second;
        } else {
            materialPath = CreateMaterialManifest(
                scene, materialIndex, materialsDirectory, textureDirectory,
                sourceDirectory, modelName, textureCache, error);
            if (materialPath.empty()) {
                return;
            }
            materialCache[materialIndex] = materialPath;
            generatedMaterials.push_back(materialPath);
        }

        binding.Binding.Material =
            RelativeAssetPath(modelDirectory / (modelName + ".model.yaml"),
                              materialPath);
        binding.MaterialPath = materialPath;
        bindings.push_back(std::move(binding));
    }

    for (u32 childIndex = 0; childIndex < node->mNumChildren; ++childIndex) {
        CollectBindings(scene, node->mChildren[childIndex], path, childIndex,
                        modelDirectory, materialsDirectory, textureDirectory,
                        sourceDirectory, modelName, existingManifestPath,
                        existing, materialCache, textureCache, bindings,
                        generatedMaterials, error);
        if (!error.empty()) {
            return;
        }
    }
}

const aiScene *ReadScene(Assimp::Importer &importer,
                         const std::filesystem::path &path,
                         const ModelImportSettings &settings,
                         std::string &error) {
    const aiScene *scene =
        importer.ReadFile(path.string(), AssimpFlags(settings));
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !scene->mRootNode) {
        error = "Assimp failed to import " + path.string() + ": " +
                importer.GetErrorString();
        return nullptr;
    }
    return scene;
}

ModelImportResult ImportInternal(const std::filesystem::path &sourcePath,
                                 const std::filesystem::path &projectRoot,
                                 const std::string &requestedName,
                                 const ModelManifest *existingManifest) {
    ModelImportResult result;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(sourcePath, ec)) {
        result.Error = "Source model does not exist: " + sourcePath.string();
        return result;
    }

    ModelManifest manifest;
    manifest.Import = existingManifest ? existingManifest->Import
                                       : ModelImportSettings{};

    Assimp::Importer importer;
    std::string error;
    const aiScene *scene = ReadScene(importer, sourcePath, manifest.Import, error);
    if (!scene) {
        result.Error = error;
        return result;
    }

    const std::string modelName =
        SanitizeAssetName(requestedName.empty() ? sourcePath.stem().string()
                                                : requestedName);

    const std::filesystem::path assetsRoot = projectRoot / "Assets";
    const std::filesystem::path modelsRoot = assetsRoot / "Models";
    const std::filesystem::path materialsDirectory = assetsRoot / "Materials";
    std::filesystem::create_directories(modelsRoot, ec);
    std::filesystem::create_directories(materialsDirectory, ec);
    if (ec) {
        result.Error = "Failed to create asset directories: " + ec.message();
        return result;
    }

    std::filesystem::path modelDirectory =
        modelsRoot / modelName;
    std::filesystem::path manifestPath =
        modelDirectory / (modelName + ".model.yaml");

    if (existingManifest) {
        manifestPath = existingManifest->ManifestPath;
        modelDirectory = manifestPath.parent_path();
    } else {
        if (std::filesystem::exists(manifestPath, ec)) {
            result.Error = "A model manifest already exists at " +
                           manifestPath.string() +
                           ". Reimport it instead of importing a new copy.";
            return result;
        }
        modelDirectory = MakeUniqueDirectory(modelDirectory);
        manifestPath = modelDirectory / (modelName + ".model.yaml");
    }

    const std::filesystem::path textureDirectory = modelDirectory / "Textures";
    std::filesystem::create_directories(textureDirectory, ec);
    std::filesystem::create_directories(modelDirectory / "Source", ec);

    std::filesystem::path copiedSource;
    if (existingManifest) {
        copiedSource = existingManifest->SourcePath();
        if (!std::filesystem::exists(copiedSource, ec)) {
            result.Error = "The copied model source is missing: " +
                           copiedSource.string();
            return result;
        }
    } else {
        copiedSource =
            CopySourceIntoProject(sourcePath, modelDirectory, result.Error);
        if (copiedSource.empty()) {
            return result;
        }
    }

    manifest.Name = existingManifest ? existingManifest->Name : modelName;
    manifest.ManifestPath = manifestPath;
    manifest.Source = RelativeAssetPath(manifestPath, copiedSource);
    manifest.SourceHash = FormatHash(HashFile(copiedSource));

    std::unordered_map<u32, std::filesystem::path> materialCache;
    std::unordered_map<std::string, std::filesystem::path> textureCache;
    std::vector<GeneratedBinding> bindings;

    // Parse the original source for the first import so external textures
    // resolve there. Reimports read the copied source.
    const std::filesystem::path parsePath =
        existingManifest ? copiedSource : sourcePath;
    const std::filesystem::path sourceDirectory = parsePath.parent_path();

    modelDirectory = manifestPath.parent_path();
    const BindingMaps existingBindings = BuildBindingMaps(existingManifest);
    CollectBindings(scene, scene->mRootNode, "", 0, modelDirectory,
                    materialsDirectory, textureDirectory, sourceDirectory,
                    manifest.Name,
                    existingManifest ? manifestPath
                                     : std::filesystem::path(),
                    existingBindings, materialCache, textureCache, bindings,
                    result.GeneratedMaterials, result.Error);
    if (!result.Error.empty()) {
        return result;
    }

    for (auto &entry : bindings) {
        manifest.Materials.push_back(std::move(entry.Binding));
    }

    if (!SaveModelManifest(manifest, manifestPath)) {
        result.Error = "Failed to write model manifest " + manifestPath.string();
        return result;
    }

    result.Success = true;
    result.ManifestPath = manifestPath;
    LOG_INFO("Imported model {} -> {}", sourcePath.string(),
             manifestPath.string());
    return result;
}
} // namespace

ModelImportResult AssetImporter::ImportModel(
    const std::filesystem::path &sourcePath,
    const std::filesystem::path &projectRoot,
    const ModelImportOptions &options) {
    return ImportInternal(sourcePath, projectRoot, options.Name, nullptr);
}

ModelImportResult
AssetImporter::ReimportModel(const std::filesystem::path &manifestPath) {
    const std::optional<ModelManifest> manifest =
        LoadModelManifest(manifestPath);
    if (!manifest) {
        ModelImportResult result;
        result.Error = "Could not read model manifest: " + manifestPath.string();
        return result;
    }

    const std::filesystem::path assetsRoot = FindAssetsRoot(manifestPath);
    if (assetsRoot.empty()) {
        ModelImportResult result;
        result.Error =
            "Could not find the Assets folder above " + manifestPath.string();
        return result;
    }

    return ImportInternal(manifest->SourcePath(), assetsRoot.parent_path(),
                          manifest->Name, &*manifest);
}

std::filesystem::path AssetImporter::CreateMaterialInstance(
    const std::filesystem::path &baseMaterialPath,
    const std::string &suggestedName,
    const MaterialSettingsOverride &settings,
    const std::vector<std::pair<std::string, std::filesystem::path>>
        &textures) {
    const std::optional<MaterialManifest> base =
        LoadMaterialManifest(baseMaterialPath);
    if (!base) {
        return {};
    }

    const std::filesystem::path assetsRoot = FindAssetsRoot(baseMaterialPath);
    if (assetsRoot.empty()) {
        LOG_ERROR("Could not find the Assets folder above {}",
                  baseMaterialPath.string());
        return {};
    }

    const std::filesystem::path instancesDirectory =
        assetsRoot / "Materials" / "Instances";
    std::error_code ec;
    std::filesystem::create_directories(instancesDirectory, ec);

    const std::string assetName =
        SanitizeAssetName(suggestedName.empty() ? base->Name : suggestedName);
    const std::filesystem::path manifestPath =
        MakeUniquePath(instancesDirectory / (assetName + ".instance.yaml"));

    MaterialInstanceManifest instance;
    instance.ManifestPath = manifestPath;
    instance.Name = suggestedName.empty() ? base->Name : suggestedName;
    instance.Base = RelativeAssetPath(manifestPath, baseMaterialPath);
    instance.Settings = settings;

    for (const auto &[binding, path] : textures) {
        if (path.empty()) {
            continue;
        }
        instance.Textures.push_back(
            {binding, RelativeAssetPath(manifestPath, path)});
    }

    if (!SaveMaterialInstanceManifest(instance, manifestPath)) {
        return {};
    }
    return manifestPath;
}
} // namespace SnowEngine
