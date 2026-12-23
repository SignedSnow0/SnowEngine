#include "AssetLoader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <stb_image.h>

#include "Core/Application.h"
#include "Core/Assets/AssetManifest.h"
#include "Core/Assets/MaterialManifest.h"
#include "Core/Assets/ModelManifest.h"
#include "Core/Logger.h"
#include "Graphics/Material.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/Mesh.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
namespace {
struct DefaultTexture {
    const char *binding;
    u8 rgba[4];
};

constexpr DefaultTexture kDefaultTextures[] = {
    {"uAlbedoMap", {255, 255, 255, 255}},
    {"uNormalMap", {128, 128, 255, 255}},
    {"uMetallicRoughnessMap", {255, 255, 255, 255}},
    {"uAmbientOcclusionMap", {255, 255, 255, 255}},
    {"uEmissionMap", {255, 255, 255, 255}},
};

JobSystem *GetAssetJobSystem() {
    const auto &app = Application::Get();
    return app ? app->GetJobSystem() : nullptr;
}

void FreeStbPixels(void *ptr) {
    if (ptr) {
        stbi_image_free(ptr);
    }
}

u32 ComputeMipLevels(u32 width, u32 height) {
    if (width == 0 || height == 0) {
        return 1u;
    }
    return static_cast<u32>(std::floor(
               std::log2(static_cast<f64>(std::max(width, height))))) +
           1u;
}

std::string CanonicalKeyPath(const std::filesystem::path &path) {
    std::error_code ec;
    const std::filesystem::path canonical =
        std::filesystem::weakly_canonical(path, ec);
    if (ec) {
        return path.lexically_normal().generic_string();
    }
    return canonical.generic_string();
}

std::string MakeTextureKey(const std::filesystem::path &path, b8 srgb) {
    const std::string baseKey = CanonicalKeyPath(path);
    return srgb ? (baseKey + "#srgb") : baseKey;
}

const char *GetMaterialTextureBindingStr(const aiTextureType type) {
    switch (type) {
    case aiTextureType_DIFFUSE:
        return "Diffuse";
    case aiTextureType_NORMALS:
        return "Normal";
    case aiTextureType_GLTF_METALLIC_ROUGHNESS:
        return "MetallicRoughness";
    case aiTextureType_SPECULAR:
        return "Specular";
    case aiTextureType_AMBIENT:
        return "Ambient";
    case aiTextureType_EMISSIVE:
        return "Emissive";
    case aiTextureType_HEIGHT:
        return "Height";
    case aiTextureType_SHININESS:
        return "Shininess";
    case aiTextureType_OPACITY:
        return "Opacity";
    case aiTextureType_DISPLACEMENT:
        return "Displacement";
    case aiTextureType_LIGHTMAP:
        return "Lightmap";
    case aiTextureType_REFLECTION:
        return "Reflection";
    case aiTextureType_UNKNOWN:
        return "Unknown";
    case aiTextureType_AMBIENT_OCCLUSION:
        return "AmbientOcclusion";
    case aiTextureType_METALNESS:
        return "Metalness";
    case aiTextureType_DIFFUSE_ROUGHNESS:
        return "DiffuseRoughness";
    case aiTextureType_BASE_COLOR:
        return "BaseColor";
    case aiTextureType_NORMAL_CAMERA:
        return "NormalCamera";
    case aiTextureType_EMISSION_COLOR:
        return "EmissionColor";
    default:
        return "";
    }
}

b8 GetPbrMaterialTextureBinding(const aiTextureType type,
                                std::string &outBinding) {
    switch (type) {
    case aiTextureType_DIFFUSE:
    case aiTextureType_BASE_COLOR:
        outBinding = "uAlbedoMap";
        return true;
    case aiTextureType_NORMALS:
        outBinding = "uNormalMap";
        return true;
    case aiTextureType_GLTF_METALLIC_ROUGHNESS:
    case aiTextureType_METALNESS:
    case aiTextureType_DIFFUSE_ROUGHNESS:
        outBinding = "uMetallicRoughnessMap";
        return true;
    case aiTextureType_AMBIENT_OCCLUSION:
    case aiTextureType_LIGHTMAP:
        outBinding = "uAmbientOcclusionMap";
        return true;
    case aiTextureType_EMISSIVE:
        outBinding = "uEmissionMap";
        return true;
    default:
        return false;
    }
}

std::string NodeName(const aiNode *node, u32 fallbackIndex) {
    if (node && node->mName.length > 0) {
        return node->mName.C_Str();
    }
    return "Node_" + std::to_string(fallbackIndex);
}

std::string NodePathFor(const aiNode *node, const std::string &parent,
                        u32 fallbackIndex) {
    return JoinNodePath(parent, NodeName(node, fallbackIndex));
}

std::string SourceMaterialName(const aiScene *scene, u32 materialIndex) {
    if (scene && materialIndex < scene->mNumMaterials) {
        const aiString name = scene->mMaterials[materialIndex]->GetName();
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

mat4 ConvertAssimpMatrix(const aiMatrix4x4 &m) {
    // Assimp stores row-major (a1..a4 is row 0); GLM is column-major.
    return mat4(m.a1, m.b1, m.c1, m.d1, m.a2, m.b2, m.c2, m.d2, m.a3, m.b3,
                m.c3, m.d3, m.a4, m.b4, m.c4, m.d4);
}

struct BindingResolver {
    std::unordered_map<std::string, const ModelMaterialBinding *> BySlot;
    std::unordered_map<std::string, const ModelMaterialBinding *> BySource;

    static BindingResolver
    Build(const std::vector<ModelMaterialBinding> &bindings) {
        BindingResolver resolver;
        for (const auto &binding : bindings) {
            resolver.BySlot[binding.Node + "|" + std::to_string(binding.Mesh)] =
                &binding;
            if (!binding.SourceMaterial.empty()) {
                resolver.BySource[binding.SourceMaterial] = &binding;
            }
        }
        return resolver;
    }

    const ModelMaterialBinding *Find(const std::string &nodePath, u32 meshIndex,
                                     const std::string &sourceMaterial) const {
        if (const auto slot =
                BySlot.find(nodePath + "|" + std::to_string(meshIndex));
            slot != BySlot.end()) {
            return slot->second;
        }
        if (const auto source = BySource.find(sourceMaterial);
            source != BySource.end()) {
            return source->second;
        }
        return nullptr;
    }
};

/* ── Pure-CPU Intermediate Payloads (Built on JobSystem Workers) ────────── */

struct DecodedImage {
    std::string Key;
    std::string DebugName;
    ImageFormat Format{ImageFormat::R8G8B8A8_UNORM};
    u32 Width{0};
    u32 Height{0};
    u32 MipLevels{1};
    std::unique_ptr<u8, void (*)(void *)> StbPixels{nullptr, &FreeStbPixels};
    std::vector<u8> RawPixels;
    b8 IsEmbedded{false};
    b8 FileMissing{false};
    b8 DecodeFailed{false};

    const void *Data() const {
        if (StbPixels) {
            return StbPixels.get();
        }
        return RawPixels.empty() ? nullptr : RawPixels.data();
    }

    b8 HasPixels() const {
        return Data() != nullptr && Width > 0 && Height > 0;
    }
};

struct TextureDecodeRequest {
    std::string Key;
    std::filesystem::path FilePath;
    const aiTexture *EmbeddedTexture{nullptr};
    std::string EmbeddedName;
    b8 IsSrgb{false};
};

DecodedImage DecodeTextureRequestCpu(const TextureDecodeRequest &req) {
    DecodedImage out;
    out.Key = req.Key;
    out.Format =
        req.IsSrgb ? ImageFormat::R8G8B8A8_SRGB : ImageFormat::R8G8B8A8_UNORM;

    if (req.EmbeddedTexture) {
        out.IsEmbedded = true;
        out.DebugName = req.EmbeddedName;
        const aiTexture *embedded = req.EmbeddedTexture;
        if (embedded->mHeight == 0) {
            i32 width = 0;
            i32 height = 0;
            i32 channels = 0;
            stbi_uc *pixels = stbi_load_from_memory(
                reinterpret_cast<const u8 *>(embedded->pcData),
                static_cast<i32>(embedded->mWidth), &width, &height, &channels,
                4);
            if (!pixels || width <= 0 || height <= 0) {
                if (pixels) {
                    stbi_image_free(pixels);
                }
                LOG_WARNING("Failed to decode embedded texture {}.",
                            req.EmbeddedName);
                out.DecodeFailed = true;
                return out;
            }
            out.Width = static_cast<u32>(width);
            out.Height = static_cast<u32>(height);
            out.MipLevels = ComputeMipLevels(out.Width, out.Height);
            out.StbPixels.reset(pixels);
        } else {
            const size_t pixelCount = static_cast<size_t>(embedded->mWidth) *
                                      static_cast<size_t>(embedded->mHeight);
            out.RawPixels.resize(pixelCount * 4u);
            for (size_t i = 0; i < pixelCount; ++i) {
                const aiTexel &px = embedded->pcData[i];
                out.RawPixels[i * 4u + 0u] = px.r;
                out.RawPixels[i * 4u + 1u] = px.g;
                out.RawPixels[i * 4u + 2u] = px.b;
                out.RawPixels[i * 4u + 3u] = px.a;
            }
            out.Width = embedded->mWidth;
            out.Height = embedded->mHeight;
            out.MipLevels = ComputeMipLevels(out.Width, out.Height);
        }
        return out;
    }

    out.DebugName = req.FilePath.string();
    std::error_code ec;
    if (!std::filesystem::exists(req.FilePath, ec)) {
        LOG_ERROR("Texture does not exist: {}", req.FilePath.string());
        out.FileMissing = true;
        return out;
    }

    i32 width = 0;
    i32 height = 0;
    i32 channels = 0;
    stbi_uc *pixels = stbi_load(req.FilePath.string().c_str(), &width, &height,
                                &channels, STBI_rgb_alpha);
    if (!pixels || width <= 0 || height <= 0) {
        if (pixels) {
            stbi_image_free(pixels);
        }
        LOG_ERROR("Failed to load image: {}", req.FilePath.string());
        out.DecodeFailed = true;
        return out;
    }

    out.Width = static_cast<u32>(width);
    out.Height = static_cast<u32>(height);
    out.MipLevels = ComputeMipLevels(out.Width, out.Height);
    out.StbPixels.reset(pixels);
    return out;
}

PreparedMeshData ExtractAndOptimizeMeshCpu(const aiMesh *mesh) {
    if (!mesh || mesh->mNumVertices == 0) {
        return {};
    }

    std::vector<Vertex> vertices(mesh->mNumVertices);
    for (u32 i = 0; i < mesh->mNumVertices; ++i) {
        Vertex vertex;
        vertex.Position = {mesh->mVertices[i].x, mesh->mVertices[i].y,
                           mesh->mVertices[i].z};
        if (mesh->HasNormals()) {
            vertex.Normal = {mesh->mNormals[i].x, mesh->mNormals[i].y,
                             mesh->mNormals[i].z};
        } else {
            vertex.Normal = {0.0f, 0.0f, 0.0f};
        }
        if (mesh->HasTangentsAndBitangents()) {
            const vec3 t{mesh->mTangents[i].x, mesh->mTangents[i].y,
                         mesh->mTangents[i].z};
            const vec3 b{mesh->mBitangents[i].x, mesh->mBitangents[i].y,
                         mesh->mBitangents[i].z};
            const f32 handedness =
                (glm::dot(glm::cross(vertex.Normal, t), b) < 0.0f) ? -1.0f
                                                                   : 1.0f;
            vertex.Tangent = vec4(t, handedness);
        } else {
            vertex.Tangent = vec4(0.0f, 0.0f, 0.0f, 1.0f);
        }
        if (mesh->HasTextureCoords(0)) {
            vertex.UV = {mesh->mTextureCoords[0][i].x,
                         mesh->mTextureCoords[0][i].y};
        } else {
            vertex.UV = {0.0f, 0.0f};
        }
        vertices[i] = vertex;
    }

    std::vector<u32> indices;
    indices.reserve(static_cast<size_t>(mesh->mNumFaces) * 3u);
    for (u32 i = 0; i < mesh->mNumFaces; ++i) {
        const aiFace &face = mesh->mFaces[i];
        if (face.mNumIndices != 3) {
            continue;
        }
        indices.push_back(face.mIndices[0]);
        indices.push_back(face.mIndices[1]);
        indices.push_back(face.mIndices[2]);
    }

    return Mesh::BuildPreparedData(std::move(vertices), std::move(indices));
}

struct PreparedMaterialTextureRef {
    std::string Binding;
    std::string TexturePathGeneric;
    std::string TextureKey;
    std::filesystem::path ResolvedPath;
    b8 IsSrgb{false};
};

struct PreparedMaterialData {
    std::string Key;
    std::filesystem::path ManifestPath;
    b8 IsInstance{false};
    b8 Valid{false};

    // Base material fields
    std::string Name;
    std::string Pipeline{"pbr"};
    MaterialSettings Settings{};

    // Instance fields
    std::string BaseKey;
    std::filesystem::path BasePath;
    MaterialSettingsOverride SettingsOverride{};

    std::vector<PreparedMaterialTextureRef> Textures;
};

struct PreparedLegacyTextureRef {
    std::string Binding;
    std::string TextureKey;
    std::string ExternalPath; // Non-empty for file-backed textures
    b8 IsSrgb{false};
};

struct PreparedLegacyMaterialData {
    std::string Key;
    std::string Name;
    MaterialSettings Settings{};
    std::vector<PreparedLegacyTextureRef> Textures;
};

struct PreparedNodeSlot {
    std::string MeshKey;
    b8 UsesManifestMaterial{false};
    std::string MaterialKey;
    std::filesystem::path MaterialPath;
    b8 HasLegacyFallback{false};
    std::string LegacyMaterialKey;
    std::string NodePath;
    u32 SlotIndex{0};
};

struct PreparedModelNode {
    mat4 LocalTransform{1.0f};
    std::string NodePath;
    std::string Name;
    std::vector<PreparedNodeSlot> Slots;
    std::vector<u32> ChildIndices;
    b8 IsRoot{false};
};

struct MeshBuildTask {
    std::string MeshKey;
    const aiMesh *SourceMesh{nullptr};
};

struct PreparedModelData {
    std::string RequestPath;
    std::string ManifestKey;
    std::string SourcePath;
    std::string SourceHash;
    std::string Directory;
    b8 IsLegacy{false};
    b8 Valid{false};

    // Kept alive ONLY between Stage 1 (Assimp import) and Stage 2 (parallel
    // meshopt + embedded texture decode), then freed on the worker thread.
    std::unique_ptr<Assimp::Importer> Importer;
    const aiScene *Scene{nullptr};

    std::vector<PreparedModelNode> Nodes;
    std::vector<MeshBuildTask> MeshTasks;
    std::vector<TextureDecodeRequest> TextureTasks;

    std::unordered_map<std::string, PreparedMaterialData> ManifestMaterials;
    std::unordered_map<std::string, PreparedLegacyMaterialData> LegacyMaterials;

    // Stage 2 outputs (populated in parallel by JobSystem workers).
    std::vector<std::pair<std::string, PreparedMeshData>> BuiltMeshes;
    std::vector<DecodedImage> DecodedTextures;
};

void AddUniqueTextureRequest(const TextureDecodeRequest &req,
                             std::vector<TextureDecodeRequest> &outRequests,
                             std::unordered_set<std::string> &seenKeys,
                             AssetPool<Texture> &texturePool) {
    if (req.Key.empty() || texturePool.Contains(req.Key)) {
        return;
    }
    if (seenKeys.insert(req.Key).second) {
        outRequests.push_back(req);
    }
}

void CollectMaterialManifestCpu(
    const std::filesystem::path &manifestPath,
    std::unordered_map<std::string, PreparedMaterialData> &outMaterials,
    std::unordered_set<std::string> &visiting,
    std::vector<TextureDecodeRequest> &outTextures,
    std::unordered_set<std::string> &seenTexKeys,
    AssetPool<Material> &materialPool, AssetPool<Texture> &texturePool) {
    const std::string key = CanonicalKeyPath(manifestPath);
    if (materialPool.Contains(key) || outMaterials.count(key) > 0) {
        return;
    }
    if (!visiting.insert(key).second) {
        LOG_ERROR("Cyclic material instance chain detected at {}.",
                  manifestPath.string());
        return;
    }

    struct VisitGuard {
        std::unordered_set<std::string> &Set;
        const std::string &Key;
        ~VisitGuard() { Set.erase(Key); }
    } guard{visiting, key};

    PreparedMaterialData prep;
    prep.Key = key;
    prep.ManifestPath = manifestPath;

    if (ClassifyAsset(manifestPath) == AssetKind::MaterialInstance) {
        const std::optional<MaterialInstanceManifest> instance =
            LoadMaterialInstanceManifest(manifestPath);
        if (!instance) {
            return;
        }
        prep.IsInstance = true;
        prep.Name = instance->Name;
        prep.BasePath = instance->BasePath();
        prep.BaseKey = CanonicalKeyPath(prep.BasePath);
        prep.SettingsOverride = instance->Settings;

        CollectMaterialManifestCpu(prep.BasePath, outMaterials, visiting,
                                   outTextures, seenTexKeys, materialPool,
                                   texturePool);

        for (const auto &binding : instance->Textures) {
            const std::filesystem::path texPath =
                ResolveAssetPath(manifestPath, binding.Path);
            const b8 isSrgb =
                AssetLoader::IsColorTextureBinding(binding.Binding);
            const std::string texKey = MakeTextureKey(texPath, isSrgb);
            prep.Textures.push_back(PreparedMaterialTextureRef{
                .Binding = binding.Binding,
                .TexturePathGeneric = texPath.generic_string(),
                .TextureKey = texKey,
                .ResolvedPath = texPath,
                .IsSrgb = isSrgb,
            });
            AddUniqueTextureRequest(
                TextureDecodeRequest{
                    .Key = texKey,
                    .FilePath = texPath,
                    .IsSrgb = isSrgb,
                },
                outTextures, seenTexKeys, texturePool);
        }
        prep.Valid = true;
    } else {
        const std::optional<MaterialManifest> manifest =
            LoadMaterialManifest(manifestPath);
        if (!manifest) {
            return;
        }
        prep.IsInstance = false;
        prep.Name = manifest->Name;
        prep.Pipeline = manifest->Pipeline;
        prep.Settings = manifest->Settings;

        for (const auto &binding : manifest->Textures) {
            const std::filesystem::path texPath =
                ResolveAssetPath(manifestPath, binding.Path);
            const b8 isSrgb =
                AssetLoader::IsColorTextureBinding(binding.Binding);
            const std::string texKey = MakeTextureKey(texPath, isSrgb);
            prep.Textures.push_back(PreparedMaterialTextureRef{
                .Binding = binding.Binding,
                .TexturePathGeneric = texPath.generic_string(),
                .TextureKey = texKey,
                .ResolvedPath = texPath,
                .IsSrgb = isSrgb,
            });
            AddUniqueTextureRequest(
                TextureDecodeRequest{
                    .Key = texKey,
                    .FilePath = texPath,
                    .IsSrgb = isSrgb,
                },
                outTextures, seenTexKeys, texturePool);
        }
        prep.Valid = true;
    }

    outMaterials.emplace(key, std::move(prep));
}

std::string CollectLegacyMaterialCpu(
    const aiMesh *mesh, const aiScene *scene, const std::string &directory,
    const std::string &assetKey,
    std::unordered_map<std::string, PreparedLegacyMaterialData> &outLegacy,
    std::vector<TextureDecodeRequest> &outTextures,
    std::unordered_set<std::string> &seenTexKeys,
    AssetPool<Material> &materialPool, AssetPool<Texture> &texturePool) {
    const aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];
    aiString materialName = material->GetName();
    if (materialName.length == 0) {
        materialName =
            aiString("Material_" + std::to_string(mesh->mMaterialIndex));
    }

    const std::string materialKey =
        assetKey + "#material:" + materialName.C_Str();
    if (materialPool.Contains(materialKey) ||
        outLegacy.count(materialKey) > 0) {
        return materialKey;
    }

    PreparedLegacyMaterialData prep;
    prep.Key = materialKey;
    prep.Name = materialName.C_Str();
    ReadAssimpMaterialSettings(material, prep.Settings);

    for (u32 i = 0; i <= AI_TEXTURE_TYPE_MAX; ++i) {
        const aiTextureType textureType = static_cast<aiTextureType>(i);
        if (material->GetTextureCount(textureType) == 0) {
            continue;
        }

        std::string binding;
        if (!GetPbrMaterialTextureBinding(textureType, binding)) {
            LOG_WARNING("Unsupported texture type for PBR material: {}",
                        GetMaterialTextureBindingStr(textureType));
            continue;
        }

        aiString str;
        if (material->GetTexture(textureType, 0, &str) != AI_SUCCESS) {
            continue;
        }

        const b8 isSrgb = AssetLoader::IsColorTextureBinding(binding);
        if (str.C_Str()[0] == '*') {
            const i32 textureIndex = std::atoi(str.C_Str() + 1);
            if (!scene || textureIndex < 0 ||
                static_cast<u32>(textureIndex) >= scene->mNumTextures ||
                !scene->mTextures[textureIndex]) {
                LOG_WARNING("Embedded texture index {} out of range.",
                            textureIndex);
                continue;
            }
            const aiTexture *embedded = scene->mTextures[textureIndex];
            const std::string embeddedKey = materialKey +
                                            "#texture:" + str.C_Str() +
                                            (isSrgb ? "#srgb" : "");
            prep.Textures.push_back(PreparedLegacyTextureRef{
                .Binding = binding,
                .TextureKey = embeddedKey,
                .ExternalPath = {},
                .IsSrgb = isSrgb,
            });
            AddUniqueTextureRequest(
                TextureDecodeRequest{
                    .Key = embeddedKey,
                    .EmbeddedTexture = embedded,
                    .EmbeddedName = str.C_Str(),
                    .IsSrgb = isSrgb,
                },
                outTextures, seenTexKeys, texturePool);
        } else {
            const std::string texturePath = directory + "/" + str.C_Str();
            const std::filesystem::path fsPath(texturePath);
            const std::string texKey = MakeTextureKey(fsPath, isSrgb);
            prep.Textures.push_back(PreparedLegacyTextureRef{
                .Binding = binding,
                .TextureKey = texKey,
                .ExternalPath = texturePath,
                .IsSrgb = isSrgb,
            });
            AddUniqueTextureRequest(
                TextureDecodeRequest{
                    .Key = texKey,
                    .FilePath = fsPath,
                    .IsSrgb = isSrgb,
                },
                outTextures, seenTexKeys, texturePool);
        }
    }

    outLegacy.emplace(materialKey, std::move(prep));
    return materialKey;
}

PreparedModelData PrepareModelStage1Cpu(const std::string &path,
                                        AssetPool<Mesh> &meshPool,
                                        AssetPool<Material> &materialPool,
                                        AssetPool<Texture> &texturePool) {
    PreparedModelData data;
    data.RequestPath = path;

    const b8 isManifest = (ClassifyAsset(path) == AssetKind::ModelManifest);
    data.IsLegacy = !isManifest;

    std::optional<ModelManifest> manifest;
    std::filesystem::path manifestPath;
    unsigned int importFlags = aiProcess_Triangulate | aiProcess_FlipUVs |
                               aiProcess_GenSmoothNormals |
                               aiProcess_CalcTangentSpace;

    if (isManifest) {
        manifest = LoadModelManifest(path);
        if (!manifest) {
            return data;
        }
        manifestPath = manifest->ManifestPath;
        data.ManifestKey = CanonicalKeyPath(path);
        data.SourcePath = manifest->SourcePath().string();
        data.SourceHash = manifest->SourceHash;
        data.Directory = manifest->SourcePath().parent_path().string();
        importFlags = AssimpFlags(manifest->Import);
    } else {
        data.ManifestKey = CanonicalKeyPath(path);
        data.SourcePath = path;
        data.Directory = std::filesystem::path(path).parent_path().string();
    }

    data.Importer = std::make_unique<Assimp::Importer>();
    data.Scene = data.Importer->ReadFile(data.SourcePath, importFlags);
    if (!data.Scene || (data.Scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !data.Scene->mRootNode) {
        LOG_ERROR("Assimp error while loading {}: {}", data.SourcePath,
                  data.Importer->GetErrorString());
        data.Importer.reset();
        data.Scene = nullptr;
        return data;
    }

    const BindingResolver resolver =
        manifest ? BindingResolver::Build(manifest->Materials)
                 : BindingResolver{};

    std::unordered_set<std::string> seenMeshKeys;
    std::unordered_set<std::string> seenTexKeys;
    std::unordered_set<std::string> visitingMaterials;

    std::function<u32(const aiNode *, const std::string &, u32, b8)> walk =
        [&](const aiNode *node, const std::string &parentPath, u32 nodeIndex,
            b8 isRoot) -> u32 {
        const u32 outIndex = static_cast<u32>(data.Nodes.size());
        data.Nodes.emplace_back();

        const std::string nodePath = NodePathFor(node, parentPath, nodeIndex);
        PreparedModelNode nodeInfo;
        nodeInfo.LocalTransform = ConvertAssimpMatrix(node->mTransformation);
        nodeInfo.NodePath = nodePath;
        nodeInfo.Name = NodeName(node, nodeIndex);
        nodeInfo.IsRoot = isRoot;
        nodeInfo.Slots.reserve(node->mNumMeshes);

        for (u32 i = 0; i < node->mNumMeshes; ++i) {
            const aiMesh *mesh = data.Scene->mMeshes[node->mMeshes[i]];
            PreparedNodeSlot slot;
            slot.NodePath = nodePath;
            slot.SlotIndex = i;

            if (isManifest) {
                slot.MeshKey = data.ManifestKey + "#mesh:" + data.SourceHash +
                               ":" + nodePath + "|" + std::to_string(i);

                const std::string sourceMaterial =
                    SourceMaterialName(data.Scene, mesh->mMaterialIndex);
                const ModelMaterialBinding *binding =
                    resolver.Find(nodePath, i, sourceMaterial);
                if (binding) {
                    const std::filesystem::path matPath =
                        ResolveAssetPath(manifestPath, binding->Material);
                    const std::string matKey = CanonicalKeyPath(matPath);
                    slot.UsesManifestMaterial = true;
                    slot.MaterialKey = matKey;
                    slot.MaterialPath = matPath;
                    CollectMaterialManifestCpu(matPath, data.ManifestMaterials,
                                               visitingMaterials,
                                               data.TextureTasks, seenTexKeys,
                                               materialPool, texturePool);

                    // If manifest material was not already cached and failed to
                    // parse, prepare legacy fallback material too.
                    if (!materialPool.Contains(matKey) &&
                        data.ManifestMaterials.count(matKey) == 0) {
                        slot.HasLegacyFallback = true;
                        slot.LegacyMaterialKey = CollectLegacyMaterialCpu(
                            mesh, data.Scene, data.Directory,
                            data.ManifestKey + "#fallback",
                            data.LegacyMaterials, data.TextureTasks,
                            seenTexKeys, materialPool, texturePool);
                    }
                } else {
                    slot.HasLegacyFallback = true;
                    slot.LegacyMaterialKey = CollectLegacyMaterialCpu(
                        mesh, data.Scene, data.Directory,
                        data.ManifestKey + "#fallback", data.LegacyMaterials,
                        data.TextureTasks, seenTexKeys, materialPool,
                        texturePool);
                }
            } else {
                slot.MeshKey = data.ManifestKey + "#mesh:" + nodePath + "|" +
                               std::to_string(i);
                slot.HasLegacyFallback = true;
                slot.LegacyMaterialKey = CollectLegacyMaterialCpu(
                    mesh, data.Scene, data.Directory, data.ManifestKey,
                    data.LegacyMaterials, data.TextureTasks, seenTexKeys,
                    materialPool, texturePool);
            }

            if (!meshPool.Contains(slot.MeshKey) &&
                seenMeshKeys.insert(slot.MeshKey).second) {
                data.MeshTasks.push_back(MeshBuildTask{
                    .MeshKey = slot.MeshKey,
                    .SourceMesh = mesh,
                });
            }

            nodeInfo.Slots.push_back(std::move(slot));
        }

        nodeInfo.ChildIndices.reserve(node->mNumChildren);
        data.Nodes[outIndex] = std::move(nodeInfo);

        for (u32 i = 0; i < node->mNumChildren; ++i) {
            const u32 childIdx = walk(node->mChildren[i], nodePath, i, false);
            data.Nodes[outIndex].ChildIndices.push_back(childIdx);
        }
        return outIndex;
    };

    walk(data.Scene->mRootNode, "", 0, true);
    data.Valid = true;
    return data;
}

void PrepareModelStage2Cpu(PreparedModelData &data, JobSystem *jobSystem) {
    if (!data.Valid) {
        return;
    }

    const u32 meshCount = static_cast<u32>(data.MeshTasks.size());
    const u32 texCount = static_cast<u32>(data.TextureTasks.size());
    data.BuiltMeshes.resize(meshCount);
    data.DecodedTextures.resize(texCount);

    const b8 useJobs = (jobSystem != nullptr) && (meshCount + texCount > 1u);
    if (useJobs) {
        JobHandle meshJob;
        JobHandle texJob;
        if (meshCount > 0) {
            meshJob = jobSystem->ParallelFor(
                meshCount, 1u, [&data](u32 begin, u32 end) {
                    for (u32 i = begin; i < end; ++i) {
                        data.BuiltMeshes[i] = {
                            data.MeshTasks[i].MeshKey,
                            ExtractAndOptimizeMeshCpu(
                                data.MeshTasks[i].SourceMesh),
                        };
                    }
                });
        }
        if (texCount > 0) {
            texJob = jobSystem->ParallelFor(
                texCount, 1u, [&data](u32 begin, u32 end) {
                    for (u32 i = begin; i < end; ++i) {
                        data.DecodedTextures[i] =
                            DecodeTextureRequestCpu(data.TextureTasks[i]);
                    }
                });
        }
        if (meshJob.IsValid()) {
            meshJob.Wait();
        }
        if (texJob.IsValid()) {
            texJob.Wait();
        }
    } else {
        for (u32 i = 0; i < meshCount; ++i) {
            data.BuiltMeshes[i] = {
                data.MeshTasks[i].MeshKey,
                ExtractAndOptimizeMeshCpu(data.MeshTasks[i].SourceMesh),
            };
        }
        for (u32 i = 0; i < texCount; ++i) {
            data.DecodedTextures[i] =
                DecodeTextureRequestCpu(data.TextureTasks[i]);
        }
    }

    // Assimp scene is no longer needed once vertices and embedded textures are
    // extracted — release it immediately on the worker thread.
    data.MeshTasks.clear();
    data.TextureTasks.clear();
    data.Scene = nullptr;
    data.Importer.reset();
}

/* ── Main-Thread Async Upload Queue State ───────────────────────────────── */

struct CompletedAsyncItem {
    enum class Kind { Model, Texture };

    Kind Type{Kind::Model};
    b8 AlreadyCached{false};
    std::string CachedKey;

    std::shared_ptr<PreparedModelData> ModelData;
    std::function<void(Asset<Model>)> OnModelReady;

    std::shared_ptr<DecodedImage> TextureData;
    std::function<void(Asset<Texture>)> OnTextureReady;
};

std::mutex gAsyncMutex;
std::deque<CompletedAsyncItem> gCompletedAsyncQueue;
std::vector<JobHandle> gPendingAsyncHandles;
} // namespace

AssetPool<Texture> AssetLoader::sTexturePool;
AssetPool<Material> AssetLoader::sMaterialPool;
AssetPool<Mesh> AssetLoader::sMeshPool;
AssetPool<Shader> AssetLoader::sShaderPool;
AssetPool<Model> AssetLoader::sModelPool;
AssetPool<Pipeline> AssetLoader::sGraphicsPipelinePool;
AssetPool<ComputePipeline> AssetLoader::sComputePipelinePool;

namespace {
Asset<Texture> CommitDecodedTexture(const DecodedImage &img,
                                    AssetPool<Texture> &texturePool) {
    if (img.Key.empty()) {
        return Asset<Texture>();
    }
    if (texturePool.Contains(img.Key)) {
        return texturePool.Get(img.Key);
    }
    if (img.FileMissing) {
        return Asset<Texture>();
    }
    if (img.HasPixels()) {
        return texturePool.Add(
            img.Key, std::make_shared<Texture>(img.Data(), img.Width,
                                               img.Height, img.Format,
                                               img.MipLevels, img.DebugName));
    }
    if (img.IsEmbedded) {
        return Asset<Texture>();
    }

    // Match Texture(filePath, format) magenta 1x1 fallback when file exists
    // on disk but stb_image failed to decode it.
    static constexpr u8 kFallbackPixel[4] = {255, 0, 255, 255};
    return texturePool.Add(
        img.Key, std::make_shared<Texture>(kFallbackPixel, 1u, 1u, img.Format,
                                           1u, img.DebugName));
}
} // namespace

void AssetLoader::ClearPools() {
    {
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gCompletedAsyncQueue.clear();
        gPendingAsyncHandles.clear();
    }
    sModelPool.Clear();
    sMaterialPool.Clear();
    sMeshPool.Clear();
    sTexturePool.Clear();
    sGraphicsPipelinePool.Clear();
    sComputePipelinePool.Clear();
    sShaderPool.Clear();
}

std::string AssetLoader::CanonicalKey(const std::filesystem::path &path) {
    return CanonicalKeyPath(path);
}

std::string AssetLoader::CanonicalKey(const std::string &path) {
    return CanonicalKeyPath(std::filesystem::path(path));
}

Asset<Model> AssetLoader::LoadModel(const std::string &path) {
    if (ClassifyAsset(path) == AssetKind::ModelManifest) {
        return LoadManifestModel(path);
    }
    return LoadLegacyModel(path);
}

Asset<Model> AssetLoader::LoadManifestModel(const std::string &manifestPath) {
    const std::string key = CanonicalKey(manifestPath);
    if (sModelPool.Contains(key)) {
        return sModelPool.Get(key);
    }

    PreparedModelData prepared = PrepareModelStage1Cpu(
        manifestPath, sMeshPool, sMaterialPool, sTexturePool);
    if (!prepared.Valid) {
        return Asset<Model>();
    }
    PrepareModelStage2Cpu(prepared, GetAssetJobSystem());

    // Stage 3 (Main Thread): Commit decoded textures, optimized meshes,
    // materials, and Model node hierarchy. Pin temporary strong refs so weak
    // AssetPool entries remain alive until the Model binds them.
    std::vector<Asset<Texture>> pinnedTextures;
    pinnedTextures.reserve(prepared.DecodedTextures.size());
    for (const DecodedImage &img : prepared.DecodedTextures) {
        Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
        if (tex.IsValid()) {
            pinnedTextures.push_back(std::move(tex));
        }
    }

    const Asset<Pipeline> defaultPipeline = GetOrCreateDefaultPbrPipeline();
    std::vector<Asset<Mesh>> pinnedMeshes;
    pinnedMeshes.reserve(prepared.BuiltMeshes.size());
    for (const auto &[meshKey, meshData] : prepared.BuiltMeshes) {
        if (!sMeshPool.Contains(meshKey)) {
            pinnedMeshes.push_back(sMeshPool.Add(
                meshKey,
                std::make_shared<Mesh>(meshData, defaultPipeline.Get())));
        }
    }

    // Commit legacy fallback materials (if any) into sMaterialPool.
    std::vector<Asset<Material>> pinnedLegacy;
    for (const auto &[matKey, legacyMat] : prepared.LegacyMaterials) {
        if (sMaterialPool.Contains(matKey)) {
            continue;
        }
        Asset<Material> mat = CreatePbrMaterial(matKey, legacyMat.Name);
        if (!mat.IsValid()) {
            continue;
        }
        mat->SetMaterialSettings(legacyMat.Settings);
        for (const auto &texRef : legacyMat.Textures) {
            if (!texRef.ExternalPath.empty()) {
                mat->SetTexturePath(texRef.Binding, texRef.ExternalPath);
            }
            Asset<Texture> tex = sTexturePool.Get(texRef.TextureKey);
            if (!tex.IsValid() && !texRef.ExternalPath.empty()) {
                tex = LoadTextureInternal(texRef.ExternalPath, texRef.IsSrgb);
            }
            if (tex.IsValid()) {
                mat->SetTexture(texRef.Binding, tex);
            }
        }
        pinnedLegacy.push_back(std::move(mat));
    }

    u32 nodeCounter = 0;
    std::function<Asset<Model>(u32)> buildModel =
        [&](u32 nodeIdx) -> Asset<Model> {
        const PreparedModelNode &nodeInfo = prepared.Nodes[nodeIdx];
        auto model = std::shared_ptr<Model>(new Model());
        model->mLocalTransform = nodeInfo.LocalTransform;
        model->mManifestPath = prepared.ManifestKey;
        model->mSourcePath = prepared.SourcePath;
        model->mNodePath = nodeInfo.NodePath;
        model->mName = nodeInfo.Name;

        model->mMeshes.reserve(nodeInfo.Slots.size());
        model->mMaterials.reserve(nodeInfo.Slots.size());
        for (const PreparedNodeSlot &slot : nodeInfo.Slots) {
            Asset<Material> material;
            if (slot.UsesManifestMaterial) {
                // All textures are already committed in sTexturePool, so
                // LoadMaterial only performs lightweight manifest assembly.
                material = LoadMaterial(slot.MaterialPath.string());
                if (!material.IsValid()) {
                    LOG_WARNING("Could not load material {} for mesh {}",
                                slot.MaterialPath.string(), slot.NodePath);
                }
            }
            if (!material.IsValid() && slot.HasLegacyFallback) {
                LOG_WARNING("No material manifest for mesh {} slot {}; using "
                            "embedded source material.",
                            slot.NodePath, slot.SlotIndex);
                material = sMaterialPool.Get(slot.LegacyMaterialKey);
            }

            Asset<Mesh> meshAsset = sMeshPool.Get(slot.MeshKey);
            model->mMeshes.push_back(meshAsset);
            model->mMaterials.push_back(material);
        }

        model->mChildren.reserve(nodeInfo.ChildIndices.size());
        for (u32 childIdx : nodeInfo.ChildIndices) {
            model->mChildren.push_back(buildModel(childIdx));
        }

        const std::string poolKey =
            nodeInfo.IsRoot ? prepared.ManifestKey
                            : prepared.ManifestKey +
                                  "#node:" + std::to_string(nodeCounter++);
        return sModelPool.Add(poolKey, model);
    };

    return prepared.Nodes.empty() ? Asset<Model>() : buildModel(0);
}

Asset<Model> AssetLoader::LoadLegacyModel(const std::string &path) {
    const std::string key = CanonicalKey(path);
    if (sModelPool.Contains(key)) {
        return sModelPool.Get(key);
    }

    PreparedModelData prepared =
        PrepareModelStage1Cpu(path, sMeshPool, sMaterialPool, sTexturePool);
    if (!prepared.Valid) {
        return Asset<Model>();
    }
    PrepareModelStage2Cpu(prepared, GetAssetJobSystem());

    std::vector<Asset<Texture>> pinnedTextures;
    pinnedTextures.reserve(prepared.DecodedTextures.size());
    for (const DecodedImage &img : prepared.DecodedTextures) {
        Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
        if (tex.IsValid()) {
            pinnedTextures.push_back(std::move(tex));
        }
    }

    const Asset<Pipeline> defaultPipeline = GetOrCreateDefaultPbrPipeline();
    std::vector<Asset<Mesh>> pinnedMeshes;
    pinnedMeshes.reserve(prepared.BuiltMeshes.size());
    for (const auto &[meshKey, meshData] : prepared.BuiltMeshes) {
        if (!sMeshPool.Contains(meshKey)) {
            pinnedMeshes.push_back(sMeshPool.Add(
                meshKey,
                std::make_shared<Mesh>(meshData, defaultPipeline.Get())));
        }
    }

    std::vector<Asset<Material>> pinnedLegacy;
    for (const auto &[matKey, legacyMat] : prepared.LegacyMaterials) {
        if (sMaterialPool.Contains(matKey)) {
            continue;
        }
        Asset<Material> mat = CreatePbrMaterial(matKey, legacyMat.Name);
        if (!mat.IsValid()) {
            continue;
        }
        mat->SetMaterialSettings(legacyMat.Settings);
        for (const auto &texRef : legacyMat.Textures) {
            if (!texRef.ExternalPath.empty()) {
                mat->SetTexturePath(texRef.Binding, texRef.ExternalPath);
            }
            Asset<Texture> tex = sTexturePool.Get(texRef.TextureKey);
            if (!tex.IsValid() && !texRef.ExternalPath.empty()) {
                tex = LoadTextureInternal(texRef.ExternalPath, texRef.IsSrgb);
            }
            if (tex.IsValid()) {
                mat->SetTexture(texRef.Binding, tex);
            }
        }
        pinnedLegacy.push_back(std::move(mat));
    }

    u32 nodeCounter = 0;
    std::function<Asset<Model>(u32)> buildModel =
        [&](u32 nodeIdx) -> Asset<Model> {
        const PreparedModelNode &nodeInfo = prepared.Nodes[nodeIdx];
        auto model = std::shared_ptr<Model>(new Model());
        model->mLocalTransform = nodeInfo.LocalTransform;
        model->mManifestPath.clear();
        model->mSourcePath = prepared.SourcePath;
        model->mNodePath = nodeInfo.NodePath;
        model->mName = nodeInfo.Name;

        model->mMeshes.reserve(nodeInfo.Slots.size());
        model->mMaterials.reserve(nodeInfo.Slots.size());
        for (const PreparedNodeSlot &slot : nodeInfo.Slots) {
            Asset<Material> material =
                sMaterialPool.Get(slot.LegacyMaterialKey);
            Asset<Mesh> meshAsset = sMeshPool.Get(slot.MeshKey);
            model->mMeshes.push_back(meshAsset);
            model->mMaterials.push_back(material);
        }

        model->mChildren.reserve(nodeInfo.ChildIndices.size());
        for (u32 childIdx : nodeInfo.ChildIndices) {
            model->mChildren.push_back(buildModel(childIdx));
        }

        const std::string poolKey =
            nodeInfo.IsRoot ? prepared.ManifestKey
                            : prepared.ManifestKey +
                                  "#node:" + std::to_string(nodeCounter++);
        return sModelPool.Add(poolKey, model);
    };

    return prepared.Nodes.empty() ? Asset<Model>() : buildModel(0);
}

std::vector<Asset<Model>>
AssetLoader::PreloadModels(std::span<const std::string> paths) {
    std::vector<Asset<Model>> loadedModels;
    if (paths.empty()) {
        return loadedModels;
    }

    // Deduplicate and collect already-cached models so callers receive strong
    // refs keeping weak AssetPool entries alive.
    std::vector<std::string> uniquePaths;
    std::unordered_set<std::string> seenModelKeys;
    uniquePaths.reserve(paths.size());
    for (const std::string &path : paths) {
        if (path.empty()) {
            continue;
        }
        const std::string key = CanonicalKey(path);
        if (!seenModelKeys.insert(key).second) {
            continue;
        }
        if (sModelPool.Contains(key)) {
            Asset<Model> existing = sModelPool.Get(key);
            if (existing.IsValid()) {
                loadedModels.push_back(std::move(existing));
            }
            continue;
        }
        uniquePaths.push_back(path);
    }

    if (uniquePaths.empty()) {
        return loadedModels;
    }

    if (uniquePaths.size() == 1u) {
        Asset<Model> single = LoadModel(uniquePaths[0]);
        if (single.IsValid()) {
            loadedModels.push_back(std::move(single));
        }
        return loadedModels;
    }

    JobSystem *jobSystem = GetAssetJobSystem();
    const u32 modelCount = static_cast<u32>(uniquePaths.size());
    std::vector<PreparedModelData> preparedModels(modelCount);

    // Stage 1: Parse manifests & run Assimp::Importer::ReadFile in parallel
    // across all uncached models.
    if (jobSystem) {
        JobHandle stage1 =
            jobSystem->ParallelFor(modelCount, 1u, [&](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) {
                    preparedModels[i] = PrepareModelStage1Cpu(
                        uniquePaths[i], sMeshPool, sMaterialPool, sTexturePool);
                }
            });
        stage1.Wait();
    } else {
        for (u32 i = 0; i < modelCount; ++i) {
            preparedModels[i] = PrepareModelStage1Cpu(
                uniquePaths[i], sMeshPool, sMaterialPool, sTexturePool);
        }
    }

    // Cross-model deduplication of mesh optimization & texture decode jobs so
    // shared textures/meshes across different models are processed once.
    std::vector<MeshBuildTask> allMeshTasks;
    std::unordered_set<std::string> seenMeshKeys;
    std::vector<TextureDecodeRequest> allTextureTasks;
    std::unordered_set<std::string> seenTexKeys;

    for (const PreparedModelData &model : preparedModels) {
        if (!model.Valid) {
            continue;
        }
        for (const MeshBuildTask &mt : model.MeshTasks) {
            if (!sMeshPool.Contains(mt.MeshKey) &&
                seenMeshKeys.insert(mt.MeshKey).second) {
                allMeshTasks.push_back(mt);
            }
        }
        for (const TextureDecodeRequest &tr : model.TextureTasks) {
            if (!sTexturePool.Contains(tr.Key) &&
                seenTexKeys.insert(tr.Key).second) {
                allTextureTasks.push_back(tr);
            }
        }
    }

    // Stage 2: Fan out all meshoptimizer builds & stb_image decodes across the
    // JobSystem concurrently.
    const u32 totalMeshes = static_cast<u32>(allMeshTasks.size());
    const u32 totalTextures = static_cast<u32>(allTextureTasks.size());
    std::vector<std::pair<std::string, PreparedMeshData>> builtMeshes(
        totalMeshes);
    std::vector<DecodedImage> decodedTextures(totalTextures);

    if (jobSystem && (totalMeshes + totalTextures > 1u)) {
        JobHandle meshJob;
        JobHandle texJob;
        if (totalMeshes > 0) {
            meshJob = jobSystem->ParallelFor(
                totalMeshes, 1u, [&](u32 begin, u32 end) {
                    for (u32 i = begin; i < end; ++i) {
                        builtMeshes[i] = {
                            allMeshTasks[i].MeshKey,
                            ExtractAndOptimizeMeshCpu(
                                allMeshTasks[i].SourceMesh),
                        };
                    }
                });
        }
        if (totalTextures > 0) {
            texJob = jobSystem->ParallelFor(
                totalTextures, 1u, [&](u32 begin, u32 end) {
                    for (u32 i = begin; i < end; ++i) {
                        decodedTextures[i] =
                            DecodeTextureRequestCpu(allTextureTasks[i]);
                    }
                });
        }
        if (meshJob.IsValid()) {
            meshJob.Wait();
        }
        if (texJob.IsValid()) {
            texJob.Wait();
        }
    } else {
        for (u32 i = 0; i < totalMeshes; ++i) {
            builtMeshes[i] = {
                allMeshTasks[i].MeshKey,
                ExtractAndOptimizeMeshCpu(allMeshTasks[i].SourceMesh),
            };
        }
        for (u32 i = 0; i < totalTextures; ++i) {
            decodedTextures[i] = DecodeTextureRequestCpu(allTextureTasks[i]);
        }
    }

    // Release all Assimp importers now that mesh & embedded texture data have
    // been extracted.
    for (PreparedModelData &model : preparedModels) {
        model.MeshTasks.clear();
        model.TextureTasks.clear();
        model.Scene = nullptr;
        model.Importer.reset();
    }

    // Stage 3 (Main Thread): Upload textures, meshes, materials, and models.
    // Hold temporary strong refs to newly committed textures/meshes so weak
    // pool entries stay alive until all models finish binding them.
    std::vector<Asset<Texture>> pinnedTextures;
    pinnedTextures.reserve(decodedTextures.size());
    for (const DecodedImage &img : decodedTextures) {
        Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
        if (tex.IsValid()) {
            pinnedTextures.push_back(std::move(tex));
        }
    }

    const Asset<Pipeline> defaultPipeline = GetOrCreateDefaultPbrPipeline();
    std::vector<Asset<Mesh>> pinnedMeshes;
    pinnedMeshes.reserve(builtMeshes.size());
    for (const auto &[meshKey, meshData] : builtMeshes) {
        if (!sMeshPool.Contains(meshKey)) {
            pinnedMeshes.push_back(sMeshPool.Add(
                meshKey,
                std::make_shared<Mesh>(meshData, defaultPipeline.Get())));
        }
    }

    for (const PreparedModelData &prepared : preparedModels) {
        if (!prepared.Valid || prepared.Nodes.empty() ||
            sModelPool.Contains(prepared.ManifestKey)) {
            continue;
        }

        std::vector<Asset<Material>> pinnedLegacy;
        for (const auto &[matKey, legacyMat] : prepared.LegacyMaterials) {
            if (sMaterialPool.Contains(matKey)) {
                continue;
            }
            Asset<Material> mat = CreatePbrMaterial(matKey, legacyMat.Name);
            if (!mat.IsValid()) {
                continue;
            }
            mat->SetMaterialSettings(legacyMat.Settings);
            for (const auto &texRef : legacyMat.Textures) {
                if (!texRef.ExternalPath.empty()) {
                    mat->SetTexturePath(texRef.Binding, texRef.ExternalPath);
                }
                Asset<Texture> tex = sTexturePool.Get(texRef.TextureKey);
                if (!tex.IsValid() && !texRef.ExternalPath.empty()) {
                    tex =
                        LoadTextureInternal(texRef.ExternalPath, texRef.IsSrgb);
                }
                if (tex.IsValid()) {
                    mat->SetTexture(texRef.Binding, tex);
                }
            }
            pinnedLegacy.push_back(std::move(mat));
        }

        u32 nodeCounter = 0;
        std::function<Asset<Model>(u32)> buildModel =
            [&](u32 nodeIdx) -> Asset<Model> {
            const PreparedModelNode &nodeInfo = prepared.Nodes[nodeIdx];
            auto model = std::shared_ptr<Model>(new Model());
            model->mLocalTransform = nodeInfo.LocalTransform;
            model->mManifestPath =
                prepared.IsLegacy ? std::string{} : prepared.ManifestKey;
            model->mSourcePath = prepared.SourcePath;
            model->mNodePath = nodeInfo.NodePath;
            model->mName = nodeInfo.Name;

            model->mMeshes.reserve(nodeInfo.Slots.size());
            model->mMaterials.reserve(nodeInfo.Slots.size());
            for (const PreparedNodeSlot &slot : nodeInfo.Slots) {
                Asset<Material> material;
                if (slot.UsesManifestMaterial) {
                    material = LoadMaterial(slot.MaterialPath.string());
                    if (!material.IsValid()) {
                        LOG_WARNING("Could not load material {} for mesh {}",
                                    slot.MaterialPath.string(), slot.NodePath);
                    }
                }
                if (!material.IsValid() && slot.HasLegacyFallback) {
                    if (!prepared.IsLegacy) {
                        LOG_WARNING("No material manifest for mesh {} slot {}; "
                                    "using embedded source material.",
                                    slot.NodePath, slot.SlotIndex);
                    }
                    material = sMaterialPool.Get(slot.LegacyMaterialKey);
                }

                Asset<Mesh> meshAsset = sMeshPool.Get(slot.MeshKey);
                model->mMeshes.push_back(meshAsset);
                model->mMaterials.push_back(material);
            }

            model->mChildren.reserve(nodeInfo.ChildIndices.size());
            for (u32 childIdx : nodeInfo.ChildIndices) {
                model->mChildren.push_back(buildModel(childIdx));
            }

            const std::string poolKey =
                nodeInfo.IsRoot ? prepared.ManifestKey
                                : prepared.ManifestKey +
                                      "#node:" + std::to_string(nodeCounter++);
            return sModelPool.Add(poolKey, model);
        };

        Asset<Model> committed = buildModel(0);
        if (committed.IsValid()) {
            loadedModels.push_back(std::move(committed));
        }
    }

    return loadedModels;
}

std::vector<Asset<Material>>
AssetLoader::PreloadMaterials(std::span<const std::string> manifestPaths) {
    std::vector<Asset<Material>> loadedMaterials;
    if (manifestPaths.empty()) {
        return loadedMaterials;
    }

    std::vector<std::filesystem::path> uniquePaths;
    std::unordered_set<std::string> seenKeys;
    for (const std::string &path : manifestPaths) {
        if (path.empty()) {
            continue;
        }
        const std::string key = CanonicalKey(path);
        if (!seenKeys.insert(key).second) {
            continue;
        }
        if (sMaterialPool.Contains(key)) {
            Asset<Material> existing = sMaterialPool.Get(key);
            if (existing.IsValid()) {
                loadedMaterials.push_back(std::move(existing));
            }
            continue;
        }
        uniquePaths.emplace_back(path);
    }
    if (uniquePaths.empty()) {
        return loadedMaterials;
    }

    // Parse all referenced material manifests and collect deduplicated texture
    // decode requests.
    std::unordered_map<std::string, PreparedMaterialData> preparedMap;
    std::unordered_set<std::string> visiting;
    std::vector<TextureDecodeRequest> texRequests;
    std::unordered_set<std::string> seenTexKeys;
    for (const auto &matPath : uniquePaths) {
        CollectMaterialManifestCpu(matPath, preparedMap, visiting, texRequests,
                                   seenTexKeys, sMaterialPool, sTexturePool);
    }

    const u32 texCount = static_cast<u32>(texRequests.size());
    std::vector<DecodedImage> decoded(texCount);
    JobSystem *jobSystem = GetAssetJobSystem();
    if (jobSystem && texCount > 1u) {
        JobHandle texJob =
            jobSystem->ParallelFor(texCount, 1u, [&](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) {
                    decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
                }
            });
        texJob.Wait();
    } else {
        for (u32 i = 0; i < texCount; ++i) {
            decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
        }
    }

    std::vector<Asset<Texture>> pinnedTextures;
    pinnedTextures.reserve(decoded.size());
    for (const DecodedImage &img : decoded) {
        Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
        if (tex.IsValid()) {
            pinnedTextures.push_back(std::move(tex));
        }
    }

    loadedMaterials.reserve(loadedMaterials.size() + uniquePaths.size());
    for (const auto &matPath : uniquePaths) {
        Asset<Material> mat = LoadMaterial(matPath.string());
        if (mat.IsValid()) {
            loadedMaterials.push_back(std::move(mat));
        }
    }

    return loadedMaterials;
}

JobHandle
AssetLoader::LoadModelAsync(const std::string &path,
                            std::function<void(Asset<Model>)> onComplete) {
    const std::string key = CanonicalKey(path);
    if (sModelPool.Contains(key)) {
        CompletedAsyncItem item;
        item.Type = CompletedAsyncItem::Kind::Model;
        item.AlreadyCached = true;
        item.CachedKey = key;
        item.OnModelReady = std::move(onComplete);
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gCompletedAsyncQueue.push_back(std::move(item));
        return JobHandle{};
    }

    JobSystem *jobSystem = GetAssetJobSystem();
    auto prepareAndEnqueue = [path, jobSystem,
                              cb = std::move(onComplete)]() mutable {
        auto prepared =
            std::make_shared<PreparedModelData>(PrepareModelStage1Cpu(
                path, sMeshPool, sMaterialPool, sTexturePool));
        if (prepared->Valid) {
            PrepareModelStage2Cpu(*prepared, jobSystem);
        }

        CompletedAsyncItem item;
        item.Type = CompletedAsyncItem::Kind::Model;
        item.ModelData = std::move(prepared);
        item.OnModelReady = std::move(cb);

        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gCompletedAsyncQueue.push_back(std::move(item));
    };

    if (!jobSystem) {
        prepareAndEnqueue();
        return JobHandle{};
    }

    JobHandle handle = jobSystem->Submit(std::move(prepareAndEnqueue));
    {
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gPendingAsyncHandles.push_back(handle);
    }
    return handle;
}

JobHandle
AssetLoader::LoadTextureAsync(const std::string &path, b8 srgb,
                              std::function<void(Asset<Texture>)> onComplete) {
    const std::filesystem::path fsPath(path);
    const std::string key = MakeTextureKey(fsPath, srgb);
    if (sTexturePool.Contains(key)) {
        CompletedAsyncItem item;
        item.Type = CompletedAsyncItem::Kind::Texture;
        item.AlreadyCached = true;
        item.CachedKey = key;
        item.OnTextureReady = std::move(onComplete);
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gCompletedAsyncQueue.push_back(std::move(item));
        return JobHandle{};
    }

    JobSystem *jobSystem = GetAssetJobSystem();
    auto decodeAndEnqueue = [fsPath, key, srgb,
                             cb = std::move(onComplete)]() mutable {
        TextureDecodeRequest req{
            .Key = key,
            .FilePath = fsPath,
            .IsSrgb = srgb,
        };
        auto decoded =
            std::make_shared<DecodedImage>(DecodeTextureRequestCpu(req));

        CompletedAsyncItem item;
        item.Type = CompletedAsyncItem::Kind::Texture;
        item.TextureData = std::move(decoded);
        item.OnTextureReady = std::move(cb);

        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gCompletedAsyncQueue.push_back(std::move(item));
    };

    if (!jobSystem) {
        decodeAndEnqueue();
        return JobHandle{};
    }

    JobHandle handle = jobSystem->Submit(std::move(decodeAndEnqueue));
    {
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        gPendingAsyncHandles.push_back(handle);
    }
    return handle;
}

u32 AssetLoader::ProcessCompletedAsyncLoads(u32 maxUploadsPerFrame) {
    std::vector<CompletedAsyncItem> readyBatch;
    {
        std::lock_guard<std::mutex> lock(gAsyncMutex);
        // Prune finished handles.
        gPendingAsyncHandles.erase(
            std::remove_if(gPendingAsyncHandles.begin(),
                           gPendingAsyncHandles.end(),
                           [](const JobHandle &h) { return h.IsComplete(); }),
            gPendingAsyncHandles.end());

        while (!gCompletedAsyncQueue.empty()) {
            if (maxUploadsPerFrame > 0 &&
                readyBatch.size() >= maxUploadsPerFrame) {
                break;
            }
            readyBatch.push_back(std::move(gCompletedAsyncQueue.front()));
            gCompletedAsyncQueue.pop_front();
        }
    }

    u32 processed = 0;
    for (CompletedAsyncItem &item : readyBatch) {
        ++processed;
        if (item.Type == CompletedAsyncItem::Kind::Texture) {
            Asset<Texture> texture;
            if (item.AlreadyCached) {
                texture = sTexturePool.Get(item.CachedKey);
            } else if (item.TextureData) {
                texture = CommitDecodedTexture(*item.TextureData, sTexturePool);
            }
            if (item.OnTextureReady) {
                item.OnTextureReady(texture);
            }
            continue;
        }

        // Model commit on main thread.
        Asset<Model> result;
        if (item.AlreadyCached) {
            result = sModelPool.Get(item.CachedKey);
        } else if (item.ModelData && item.ModelData->Valid) {
            const PreparedModelData &prepared = *item.ModelData;
            if (sModelPool.Contains(prepared.ManifestKey)) {
                result = sModelPool.Get(prepared.ManifestKey);
            } else {
                std::vector<Asset<Texture>> pinnedTextures;
                pinnedTextures.reserve(prepared.DecodedTextures.size());
                for (const DecodedImage &img : prepared.DecodedTextures) {
                    Asset<Texture> tex =
                        CommitDecodedTexture(img, sTexturePool);
                    if (tex.IsValid()) {
                        pinnedTextures.push_back(std::move(tex));
                    }
                }

                const Asset<Pipeline> defaultPipeline =
                    GetOrCreateDefaultPbrPipeline();
                std::vector<Asset<Mesh>> pinnedMeshes;
                pinnedMeshes.reserve(prepared.BuiltMeshes.size());
                for (const auto &[meshKey, meshData] : prepared.BuiltMeshes) {
                    if (!sMeshPool.Contains(meshKey)) {
                        pinnedMeshes.push_back(sMeshPool.Add(
                            meshKey, std::make_shared<Mesh>(
                                         meshData, defaultPipeline.Get())));
                    }
                }

                std::vector<Asset<Material>> pinnedLegacy;
                for (const auto &[matKey, legacyMat] :
                     prepared.LegacyMaterials) {
                    if (sMaterialPool.Contains(matKey)) {
                        continue;
                    }
                    Asset<Material> mat =
                        CreatePbrMaterial(matKey, legacyMat.Name);
                    if (!mat.IsValid()) {
                        continue;
                    }
                    mat->SetMaterialSettings(legacyMat.Settings);
                    for (const auto &texRef : legacyMat.Textures) {
                        if (!texRef.ExternalPath.empty()) {
                            mat->SetTexturePath(texRef.Binding,
                                                texRef.ExternalPath);
                        }
                        Asset<Texture> tex =
                            sTexturePool.Get(texRef.TextureKey);
                        if (!tex.IsValid() && !texRef.ExternalPath.empty()) {
                            tex = LoadTextureInternal(texRef.ExternalPath,
                                                      texRef.IsSrgb);
                        }
                        if (tex.IsValid()) {
                            mat->SetTexture(texRef.Binding, tex);
                        }
                    }
                    pinnedLegacy.push_back(std::move(mat));
                }

                u32 nodeCounter = 0;
                std::function<Asset<Model>(u32)> buildModel =
                    [&](u32 nodeIdx) -> Asset<Model> {
                    const PreparedModelNode &nodeInfo = prepared.Nodes[nodeIdx];
                    auto model = std::shared_ptr<Model>(new Model());
                    model->mLocalTransform = nodeInfo.LocalTransform;
                    model->mManifestPath = prepared.IsLegacy
                                               ? std::string{}
                                               : prepared.ManifestKey;
                    model->mSourcePath = prepared.SourcePath;
                    model->mNodePath = nodeInfo.NodePath;
                    model->mName = nodeInfo.Name;

                    model->mMeshes.reserve(nodeInfo.Slots.size());
                    model->mMaterials.reserve(nodeInfo.Slots.size());
                    for (const PreparedNodeSlot &slot : nodeInfo.Slots) {
                        Asset<Material> material;
                        if (slot.UsesManifestMaterial) {
                            material = LoadMaterial(slot.MaterialPath.string());
                            if (!material.IsValid()) {
                                LOG_WARNING(
                                    "Could not load material {} for mesh {}",
                                    slot.MaterialPath.string(), slot.NodePath);
                            }
                        }
                        if (!material.IsValid() && slot.HasLegacyFallback) {
                            material =
                                sMaterialPool.Get(slot.LegacyMaterialKey);
                        }

                        Asset<Mesh> meshAsset = sMeshPool.Get(slot.MeshKey);
                        model->mMeshes.push_back(meshAsset);
                        model->mMaterials.push_back(material);
                    }

                    model->mChildren.reserve(nodeInfo.ChildIndices.size());
                    for (u32 childIdx : nodeInfo.ChildIndices) {
                        model->mChildren.push_back(buildModel(childIdx));
                    }

                    const std::string poolKey =
                        nodeInfo.IsRoot
                            ? prepared.ManifestKey
                            : prepared.ManifestKey +
                                  "#node:" + std::to_string(nodeCounter++);
                    return sModelPool.Add(poolKey, model);
                };

                if (!prepared.Nodes.empty()) {
                    result = buildModel(0);
                }
            }
        }

        if (item.OnModelReady) {
            item.OnModelReady(result);
        }
    }

    return processed;
}

void AssetLoader::WaitAndFlushAsyncLoads() {
    while (true) {
        std::vector<JobHandle> pending;
        {
            std::lock_guard<std::mutex> lock(gAsyncMutex);
            pending = std::move(gPendingAsyncHandles);
            gPendingAsyncHandles.clear();
        }
        if (pending.empty()) {
            break;
        }
        for (const JobHandle &h : pending) {
            h.Wait();
        }
    }
    ProcessCompletedAsyncLoads(0);
}

b8 AssetLoader::IsColorTextureBinding(const std::string &binding) {
    return binding == "uAlbedoMap" || binding == "uEmissionMap";
}

Asset<Material> AssetLoader::LoadMaterial(const std::string &manifestPath) {
    if (ClassifyAsset(manifestPath) == AssetKind::MaterialInstance) {
        return LoadMaterialInstanceInternal(manifestPath);
    }
    return LoadMaterialManifestInternal(manifestPath);
}

Asset<Material> AssetLoader::LoadMaterialManifestInternal(
    const std::filesystem::path &manifestPath) {
    const std::string key = CanonicalKey(manifestPath);
    if (sMaterialPool.Contains(key)) {
        return sMaterialPool.Get(key);
    }

    const std::optional<MaterialManifest> manifest =
        LoadMaterialManifest(manifestPath);
    if (!manifest) {
        return Asset<Material>();
    }

    // Parallel-decode all uncached textures referenced by this material.
    std::vector<TextureDecodeRequest> texRequests;
    std::unordered_set<std::string> seenTexKeys;
    for (const auto &binding : manifest->Textures) {
        const std::filesystem::path texturePath =
            ResolveAssetPath(manifestPath, binding.Path);
        const b8 isSrgb = IsColorTextureBinding(binding.Binding);
        const std::string texKey = MakeTextureKey(texturePath, isSrgb);
        AddUniqueTextureRequest(
            TextureDecodeRequest{
                .Key = texKey,
                .FilePath = texturePath,
                .IsSrgb = isSrgb,
            },
            texRequests, seenTexKeys, sTexturePool);
    }

    std::vector<Asset<Texture>> pinnedTextures;
    if (texRequests.size() > 1u) {
        const u32 count = static_cast<u32>(texRequests.size());
        std::vector<DecodedImage> decoded(count);
        if (JobSystem *js = GetAssetJobSystem()) {
            JobHandle h = js->ParallelFor(count, 1u, [&](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) {
                    decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
                }
            });
            h.Wait();
        } else {
            for (u32 i = 0; i < count; ++i) {
                decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
            }
        }
        pinnedTextures.reserve(count);
        for (const DecodedImage &img : decoded) {
            Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
            if (tex.IsValid()) {
                pinnedTextures.push_back(std::move(tex));
            }
        }
    }

    Asset<Material> material = CreatePbrMaterial(key, manifest->Name);
    if (!material.IsValid()) {
        return material;
    }

    material->mManifestPath = key;
    material->mName = manifest->Name;
    material->mIsInstance = false;

    if (manifest->Pipeline != "pbr") {
        LOG_WARNING("Material {} requests unsupported pipeline '{}'; using "
                    "the built-in PBR pipeline.",
                    manifestPath.string(), manifest->Pipeline);
    }

    material->SetMaterialSettings(manifest->Settings);

    for (const auto &binding : manifest->Textures) {
        const std::filesystem::path texturePath =
            ResolveAssetPath(manifestPath, binding.Path);
        material->SetTexturePath(binding.Binding, texturePath.generic_string());
        Asset<Texture> texture = LoadTextureInternal(
            texturePath, IsColorTextureBinding(binding.Binding));
        if (texture.IsValid()) {
            material->SetTexture(binding.Binding, texture);
        }
    }

    return material;
}

Asset<Material> AssetLoader::LoadMaterialInstanceInternal(
    const std::filesystem::path &manifestPath) {
    const std::string key = CanonicalKey(manifestPath);
    if (sMaterialPool.Contains(key)) {
        return sMaterialPool.Get(key);
    }

    thread_local std::unordered_set<std::string> activeInstanceLoads;
    if (!activeInstanceLoads.insert(key).second) {
        LOG_ERROR("Cyclic material instance chain detected at {}.",
                  manifestPath.string());
        return Asset<Material>();
    }
    struct ActiveLoadGuard {
        std::unordered_set<std::string> &Set;
        const std::string &Key;
        ~ActiveLoadGuard() { Set.erase(Key); }
    } loadGuard{activeInstanceLoads, key};

    const std::optional<MaterialInstanceManifest> instance =
        LoadMaterialInstanceManifest(manifestPath);
    if (!instance) {
        return Asset<Material>();
    }

    Asset<Material> base = LoadMaterial(instance->BasePath().string());
    if (!base.IsValid()) {
        LOG_ERROR("Material instance {} references an invalid base material.",
                  manifestPath.string());
        return Asset<Material>();
    }

    // Parallel-decode all uncached override textures for this instance.
    std::vector<TextureDecodeRequest> texRequests;
    std::unordered_set<std::string> seenTexKeys;
    for (const auto &binding : instance->Textures) {
        const std::filesystem::path texturePath =
            ResolveAssetPath(manifestPath, binding.Path);
        const b8 isSrgb = IsColorTextureBinding(binding.Binding);
        const std::string texKey = MakeTextureKey(texturePath, isSrgb);
        AddUniqueTextureRequest(
            TextureDecodeRequest{
                .Key = texKey,
                .FilePath = texturePath,
                .IsSrgb = isSrgb,
            },
            texRequests, seenTexKeys, sTexturePool);
    }

    std::vector<Asset<Texture>> pinnedTextures;
    if (texRequests.size() > 1u) {
        const u32 count = static_cast<u32>(texRequests.size());
        std::vector<DecodedImage> decoded(count);
        if (JobSystem *js = GetAssetJobSystem()) {
            JobHandle h = js->ParallelFor(count, 1u, [&](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) {
                    decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
                }
            });
            h.Wait();
        } else {
            for (u32 i = 0; i < count; ++i) {
                decoded[i] = DecodeTextureRequestCpu(texRequests[i]);
            }
        }
        pinnedTextures.reserve(count);
        for (const DecodedImage &img : decoded) {
            Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
            if (tex.IsValid()) {
                pinnedTextures.push_back(std::move(tex));
            }
        }
    }

    auto material = std::make_shared<Material>(base->GetPipeline(), 0);
    material->SetUnique(true);
    material->mIsInstance = true;
    material->mManifestPath = key;
    material->mBaseManifestPath = instance->BasePath().generic_string();
    material->mName = instance->Name;

    material->SetMaterialSettings(ApplyMaterialSettingsOverride(
        base->GetMaterialSettings(), instance->Settings));
    for (const auto &[binding, texture] : base->GetBoundTextures()) {
        material->SetTexture(binding, texture);
    }
    material->mBoundTexturePaths = base->GetBoundTexturePaths();

    for (const auto &binding : instance->Textures) {
        const std::filesystem::path texturePath =
            ResolveAssetPath(manifestPath, binding.Path);
        material->SetTexturePath(binding.Binding, texturePath.generic_string());
        Asset<Texture> texture = LoadTextureInternal(
            texturePath, IsColorTextureBinding(binding.Binding));
        if (texture.IsValid()) {
            material->SetTexture(binding.Binding, texture);
        }
    }

    return sMaterialPool.Add(key, material);
}

Asset<Texture> AssetLoader::LoadTexture(const std::string &path, b8 srgb) {
    return LoadTextureInternal(path, srgb);
}

Asset<Texture>
AssetLoader::LoadTextureInternal(const std::filesystem::path &path, b8 srgb) {
    const std::string key = MakeTextureKey(path, srgb);
    if (sTexturePool.Contains(key)) {
        return sTexturePool.Get(key);
    }

    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        LOG_ERROR("Texture does not exist: {}", path.string());
        return Asset<Texture>();
    }

    const ImageFormat format =
        srgb ? ImageFormat::R8G8B8A8_SRGB : ImageFormat::R8G8B8A8_UNORM;
    return sTexturePool.Add(key,
                            std::make_shared<Texture>(path.string(), format));
}

Asset<Shader> AssetLoader::LoadShader(const std::string &path,
                                      ShaderStage stage) {
    if (sShaderPool.Contains(path)) {
        return sShaderPool.Get(path);
    }

    Shader *shader = Shader::Create(path, stage);
    return sShaderPool.Add(path, std::shared_ptr<Shader>(shader));
}

Asset<Pipeline>
AssetLoader::LoadPipeline(const std::string &path,
                          const std::shared_ptr<Pipeline> &pipeline) {
    if (sGraphicsPipelinePool.Contains(path)) {
        return sGraphicsPipelinePool.Get(path);
    }

    if (!pipeline) {
        return Asset<Pipeline>();
    }

    return sGraphicsPipelinePool.Add(path, pipeline);
}

Asset<ComputePipeline>
AssetLoader::LoadPipeline(const std::string &path,
                          const std::shared_ptr<ComputePipeline> &pipeline) {
    if (sComputePipelinePool.Contains(path)) {
        return sComputePipelinePool.Get(path);
    }

    if (!pipeline) {
        return Asset<ComputePipeline>();
    }

    return sComputePipelinePool.Add(path, pipeline);
}

Asset<Material> AssetLoader::DuplicateMaterial(const Asset<Material> &source) {
    if (!source.IsValid()) {
        LOG_WARNING("Trying to duplicate an invalid material.");
        return Asset<Material>();
    }

    auto clone = std::make_shared<Material>(source->GetPipeline(), 0);
    clone->SetUnique(true);
    clone->SetBaseManifestPath(source->BaseManifestPath());
    clone->SetMaterialSettings(source->GetMaterialSettings());
    for (const auto &[binding, texture] : source->GetBoundTextures()) {
        clone->SetTexture(binding, texture);
    }
    clone->mBoundTexturePaths = source->GetBoundTexturePaths();

    static u32 cloneCounter{0};
    return sMaterialPool.Add("MaterialClone_" + std::to_string(cloneCounter++),
                             clone);
}

Asset<Model> AssetLoader::CloneModelShell(const Asset<Model> &source) {
    if (!source.IsValid()) {
        return Asset<Model>();
    }

    std::shared_ptr<Model> shell(new Model());
    shell->mMeshes = source->Meshes();
    shell->mMaterials = source->Materials();
    shell->mLocalTransform = source->mLocalTransform;
    shell->mManifestPath = source->mManifestPath;
    shell->mSourcePath = source->mSourcePath;
    shell->mNodePath = source->mNodePath;
    shell->mName = source->mName;
    shell->mIsShell = true;

    for (const auto &child : source->Children()) {
        Asset<Model> clonedChild = CloneModelShell(child);
        if (clonedChild.IsValid()) {
            shell->mChildren.push_back(clonedChild);
        }
    }

    static u32 shellCounter{0};
    return sModelPool.Add("ModelShell_" + std::to_string(shellCounter++),
                          shell);
}

Asset<Model> AssetLoader::ReloadModel(const std::string &manifestPath) {
    const std::string key = CanonicalKey(manifestPath);
    Asset<Model> existing = sModelPool.Get(key);

    PreparedModelData prepared = PrepareModelStage1Cpu(
        manifestPath, sMeshPool, sMaterialPool, sTexturePool);
    if (!prepared.Valid) {
        return existing;
    }
    PrepareModelStage2Cpu(prepared, GetAssetJobSystem());

    std::vector<Asset<Texture>> pinnedTextures;
    pinnedTextures.reserve(prepared.DecodedTextures.size());
    for (const DecodedImage &img : prepared.DecodedTextures) {
        Asset<Texture> tex = CommitDecodedTexture(img, sTexturePool);
        if (tex.IsValid()) {
            pinnedTextures.push_back(std::move(tex));
        }
    }

    const Asset<Pipeline> defaultPipeline = GetOrCreateDefaultPbrPipeline();
    std::vector<Asset<Mesh>> pinnedMeshes;
    pinnedMeshes.reserve(prepared.BuiltMeshes.size());
    for (const auto &[meshKey, meshData] : prepared.BuiltMeshes) {
        if (!sMeshPool.Contains(meshKey)) {
            pinnedMeshes.push_back(sMeshPool.Add(
                meshKey,
                std::make_shared<Mesh>(meshData, defaultPipeline.Get())));
        }
    }

    std::vector<Asset<Material>> pinnedLegacy;
    for (const auto &[matKey, legacyMat] : prepared.LegacyMaterials) {
        if (sMaterialPool.Contains(matKey)) {
            continue;
        }
        Asset<Material> mat = CreatePbrMaterial(matKey, legacyMat.Name);
        if (!mat.IsValid()) {
            continue;
        }
        mat->SetMaterialSettings(legacyMat.Settings);
        for (const auto &texRef : legacyMat.Textures) {
            if (!texRef.ExternalPath.empty()) {
                mat->SetTexturePath(texRef.Binding, texRef.ExternalPath);
            }
            Asset<Texture> tex = sTexturePool.Get(texRef.TextureKey);
            if (!tex.IsValid() && !texRef.ExternalPath.empty()) {
                tex = LoadTextureInternal(texRef.ExternalPath, texRef.IsSrgb);
            }
            if (tex.IsValid()) {
                mat->SetTexture(texRef.Binding, tex);
            }
        }
        pinnedLegacy.push_back(std::move(mat));
    }

    AssetPool<Model> temporaryPool;
    AssetPool<Model> &targetPool =
        existing.IsValid() ? temporaryPool : sModelPool;
    u32 nodeCounter = 0;

    std::function<Asset<Model>(u32)> buildModel =
        [&](u32 nodeIdx) -> Asset<Model> {
        const PreparedModelNode &nodeInfo = prepared.Nodes[nodeIdx];
        auto model = std::shared_ptr<Model>(new Model());
        model->mLocalTransform = nodeInfo.LocalTransform;
        model->mManifestPath = prepared.ManifestKey;
        model->mSourcePath = prepared.SourcePath;
        model->mNodePath = nodeInfo.NodePath;
        model->mName = nodeInfo.Name;

        model->mMeshes.reserve(nodeInfo.Slots.size());
        model->mMaterials.reserve(nodeInfo.Slots.size());
        for (const PreparedNodeSlot &slot : nodeInfo.Slots) {
            Asset<Material> material;
            if (slot.UsesManifestMaterial) {
                material = LoadMaterial(slot.MaterialPath.string());
                if (!material.IsValid()) {
                    LOG_WARNING("Could not load material {} for mesh {}",
                                slot.MaterialPath.string(), slot.NodePath);
                }
            }
            if (!material.IsValid() && slot.HasLegacyFallback) {
                LOG_WARNING("No material manifest for mesh {} slot {}; using "
                            "embedded source material.",
                            slot.NodePath, slot.SlotIndex);
                material = sMaterialPool.Get(slot.LegacyMaterialKey);
            }

            Asset<Mesh> meshAsset = sMeshPool.Get(slot.MeshKey);
            model->mMeshes.push_back(meshAsset);
            model->mMaterials.push_back(material);
        }

        model->mChildren.reserve(nodeInfo.ChildIndices.size());
        for (u32 childIdx : nodeInfo.ChildIndices) {
            model->mChildren.push_back(buildModel(childIdx));
        }

        const std::string poolKey =
            nodeInfo.IsRoot ? prepared.ManifestKey
                            : prepared.ManifestKey +
                                  "#node:" + std::to_string(nodeCounter++);
        return targetPool.Add(poolKey, model);
    };

    Asset<Model> fresh =
        prepared.Nodes.empty() ? Asset<Model>() : buildModel(0);
    if (!existing.IsValid()) {
        return fresh;
    }
    if (!fresh.IsValid()) {
        return existing;
    }

    existing->mMeshes = fresh->mMeshes;
    existing->mMaterials = fresh->mMaterials;
    existing->mChildren = fresh->mChildren;
    existing->mLocalTransform = fresh->mLocalTransform;
    existing->mManifestPath = fresh->mManifestPath;
    existing->mSourcePath = fresh->mSourcePath;
    existing->mNodePath = fresh->mNodePath;
    existing->mName = fresh->mName;

    return existing;
}

Asset<Material> AssetLoader::CreatePbrMaterial(const std::string &assetKey,
                                               const std::string &name) {
    if (sMaterialPool.Contains(assetKey)) {
        return sMaterialPool.Get(assetKey);
    }

    const Asset<Pipeline> pipeline = GetOrCreateDefaultPbrPipeline();
    if (!pipeline.IsValid()) {
        LOG_ERROR("Could not create the default PBR pipeline.");
        return Asset<Material>();
    }

    Asset<Material> materialAsset =
        sMaterialPool.Add(assetKey, std::make_shared<Material>(pipeline, 0));
    materialAsset->mName = name;
    SetDefaultTextures(materialAsset);
    return materialAsset;
}

Asset<Pipeline> AssetLoader::GetOrCreateDefaultPbrPipeline() {
    const std::string pipelineKey = "SnowEngine/assets/pipelines/pbr.pipeline";
    if (sGraphicsPipelinePool.Contains(pipelineKey)) {
        return sGraphicsPipelinePool.Get(pipelineKey);
    }

    Asset<Shader> taskShader = LoadShader(
        "SnowEngine/assets/shaders/meshletCuller.task", ShaderStage::Task);
    Asset<Shader> meshShader =
        LoadShader("SnowEngine/assets/shaders/default.mesh", ShaderStage::Mesh);
    Asset<Shader> fragmentShader = LoadShader(
        "SnowEngine/assets/shaders/gBuffers.frag", ShaderStage::Fragment);

    PipelineDynamicInfo dynamicInfo{
        .ColorAttachmentFormats =
            {
                ImageFormat::R8G8B8A8_SRGB,
                ImageFormat::R16G16_SFLOAT,
                ImageFormat::R16G16_SFLOAT,
                ImageFormat::R8G8B8A8_UNORM,
                ImageFormat::R11G11B10_UFLOAT,
            },
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    PipelineSettings settings{};
    settings.DepthTest = DepthTest::GreaterEqual;

    return sGraphicsPipelinePool.Add(
        pipelineKey, std::shared_ptr<Pipeline>(Pipeline::CreateDynamic(
                         {taskShader, meshShader, fragmentShader}, dynamicInfo,
                         settings, "GPassPipeline")));
}

Asset<Texture> AssetLoader::GetDefaultTexture(const std::string &binding) {
    const DefaultTexture *defaultTexture = nullptr;
    for (const auto &texture : kDefaultTextures) {
        if (binding == texture.binding) {
            defaultTexture = &texture;
            break;
        }
    }

    if (!defaultTexture) {
        return Asset<Texture>();
    }

    const std::string texturePath =
        std::string("default") + defaultTexture->binding;
    if (sTexturePool.Contains(texturePath)) {
        return sTexturePool.Get(texturePath);
    }

    constexpr u32 width = 32;
    constexpr u32 height = 32;
    std::vector<u8> pixelData(width * height * 4);
    for (u32 i = 0; i < width * height; i++) {
        for (u32 c = 0; c < 4; c++) {
            pixelData[i * 4 + c] = defaultTexture->rgba[c];
        }
    }

    return sTexturePool.Add(
        texturePath, std::make_shared<Texture>(pixelData.data(), width, height,
                                               ImageFormat::R8G8B8A8_UNORM));
}

void AssetLoader::SetDefaultTextures(Asset<Material> &materialAsset) {
    static constexpr const char *kBindings[] = {
        "uAlbedoMap",           "uNormalMap",   "uMetallicRoughnessMap",
        "uAmbientOcclusionMap", "uEmissionMap",
    };

    for (const char *binding : kBindings) {
        materialAsset->SetTexture(binding, GetDefaultTexture(binding));
    }
}

void AssetLoader::LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                          const aiMaterial *material) {
    MaterialSettings materialSettings = materialAsset->GetMaterialSettings();
    ReadAssimpMaterialSettings(material, materialSettings);
    materialAsset->SetMaterialSettings(materialSettings);
}
} // namespace SnowEngine
