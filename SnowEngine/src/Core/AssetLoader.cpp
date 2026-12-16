#include "AssetLoader.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <unordered_map>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <stb_image.h>

#include "Assets/AssetManifest.h"
#include "Assets/MaterialManifest.h"
#include "Core/Application.h"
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

    const ModelMaterialBinding *Find(const std::string &nodePath,
                                     u32 meshIndex,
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
} // namespace

AssetPool<Texture> AssetLoader::sTexturePool;
AssetPool<Material> AssetLoader::sMaterialPool;
AssetPool<Mesh> AssetLoader::sMeshPool;
AssetPool<Shader> AssetLoader::sShaderPool;
AssetPool<Model> AssetLoader::sModelPool;
AssetPool<Pipeline> AssetLoader::sGraphicsPipelinePool;
AssetPool<ComputePipeline> AssetLoader::sComputePipelinePool;

std::string AssetLoader::CanonicalKey(const std::filesystem::path &path) {
    std::error_code ec;
    const std::filesystem::path canonical =
        std::filesystem::weakly_canonical(path, ec);
    if (ec) {
        return path.lexically_normal().generic_string();
    }
    return canonical.generic_string();
}

std::string AssetLoader::CanonicalKey(const std::string &path) {
    return CanonicalKey(std::filesystem::path(path));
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

    const std::optional<ModelManifest> manifest =
        LoadModelManifest(manifestPath);
    if (!manifest) {
        return Asset<Model>();
    }

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
        manifest->SourcePath().string(), AssimpFlags(manifest->Import));
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error while loading {}: {}",
                  manifest->SourcePath().string(), importer.GetErrorString());
        return Asset<Model>();
    }

    u32 nodeCounter = 0;
    return BuildNode(scene->mRootNode, scene,
                     manifest->SourcePath().parent_path().string(),
                     manifest->SourcePath().string(), key,
                     manifest->SourceHash, "", 0, manifest->ManifestPath,
                     manifest->Materials, sModelPool, nodeCounter, true);
}

Asset<Model> AssetLoader::LoadLegacyModel(const std::string &path) {
    const std::string key = CanonicalKey(path);
    if (sModelPool.Contains(key)) {
        return sModelPool.Get(key);
    }

    Assimp::Importer importer;
    const aiScene *scene =
        importer.ReadFile(path, aiProcess_Triangulate | aiProcess_FlipUVs |
                                    aiProcess_GenSmoothNormals |
                                    aiProcess_CalcTangentSpace);
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error: {}", importer.GetErrorString());
        return Asset<Model>();
    }

    return LoadLegacyModelFromScene(scene, path,
                                    std::filesystem::path(path)
                                        .parent_path()
                                        .string());
}

Asset<Model> AssetLoader::LoadLegacyModelFromScene(const aiScene *scene,
                                                   const std::string &path,
                                                   const std::string &directory) {
    const std::string key = CanonicalKey(path);
    u32 nodeCounter = 0;

    std::function<Asset<Model>(aiNode *, const std::string &, u32, b8)> build =
        [&](aiNode *node, const std::string &parentPath, u32 nodeIndex,
            b8 isRoot) -> Asset<Model> {
        auto model = std::shared_ptr<Model>(new Model());
        const std::string nodePath = NodePathFor(node, parentPath, nodeIndex);

        model->mManifestPath.clear();
        model->mSourcePath = path;
        model->mNodePath = nodePath;
        model->mName = NodeName(node, nodeIndex);

        model->mMeshes.reserve(node->mNumMeshes);
        for (u32 i = 0; i < node->mNumMeshes; ++i) {
            aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];
            Asset<Material> material =
                ImportLegacyMaterial(mesh, scene, directory, key);
            Asset<Mesh> meshAsset =
                ImportMesh(mesh, scene, directory,
                           key + "#mesh:" + nodePath + "|" + std::to_string(i),
                           material.IsValid() ? material->GetPipeline()
                                              : Asset<Pipeline>());
            model->mMeshes.push_back(meshAsset);
            model->mMaterials.push_back(material);
        }

        model->mChildren.reserve(node->mNumChildren);
        for (u32 i = 0; i < node->mNumChildren; ++i) {
            model->mChildren.push_back(build(node->mChildren[i], nodePath, i,
                                             false));
        }

        const std::string poolKey =
            isRoot ? key : key + "#node:" + std::to_string(nodeCounter++);
        return sModelPool.Add(poolKey, model);
    };

    return build(scene->mRootNode, "", 0, true);
}

Asset<Model> AssetLoader::BuildNode(
    aiNode *node, const aiScene *scene, const std::string &directory,
    const std::string &sourcePath, const std::string &manifestKey,
    const std::string &sourceHash, const std::string &parentPath,
    u32 nodeIndex, const std::filesystem::path &manifestPath,
    const std::vector<ModelMaterialBinding> &bindings, AssetPool<Model> &pool,
    u32 &nodeCounter, b8 isRoot) {
    auto model = std::shared_ptr<Model>(new Model());
    const std::string nodePath = NodePathFor(node, parentPath, nodeIndex);

    model->mManifestPath = manifestKey;
    model->mSourcePath = sourcePath;
    model->mNodePath = nodePath;
    model->mName = NodeName(node, nodeIndex);

    const BindingResolver resolver = BindingResolver::Build(bindings);

    model->mMeshes.reserve(node->mNumMeshes);
    model->mMaterials.reserve(node->mNumMeshes);
    for (u32 i = 0; i < node->mNumMeshes; ++i) {
        aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];
        const std::string sourceMaterial =
            SourceMaterialName(scene, mesh->mMaterialIndex);
        const ModelMaterialBinding *binding =
            resolver.Find(nodePath, i, sourceMaterial);

        Asset<Material> material;
        if (binding) {
            const std::filesystem::path materialPath =
                ResolveAssetPath(manifestPath, binding->Material);
            material = LoadMaterial(materialPath.string());
            if (!material.IsValid()) {
                LOG_WARNING("Could not load material {} for mesh {}",
                            materialPath.string(), nodePath);
            }
        }

        if (!material.IsValid()) {
            LOG_WARNING("No material manifest for mesh {} slot {}; using "
                        "embedded source material.",
                        nodePath, i);
            material = ImportLegacyMaterial(mesh, scene, directory,
                                            manifestKey + "#fallback");
        }

        const Asset<Pipeline> pipeline =
            material.IsValid() ? material->GetPipeline() : Asset<Pipeline>();
        Asset<Mesh> meshAsset = ImportMesh(
            mesh, scene, directory,
            manifestKey + "#mesh:" + sourceHash + ":" + nodePath + "|" +
                std::to_string(i),
            pipeline);

        model->mMeshes.push_back(meshAsset);
        model->mMaterials.push_back(material);
    }

    model->mChildren.reserve(node->mNumChildren);
    for (u32 i = 0; i < node->mNumChildren; ++i) {
        model->mChildren.push_back(BuildNode(
            node->mChildren[i], scene, directory, sourcePath, manifestKey,
            sourceHash, nodePath, i, manifestPath, bindings, pool, nodeCounter,
            false));
    }

    const std::string poolKey =
        isRoot ? manifestKey
               : manifestKey + "#node:" + std::to_string(nodeCounter++);
    return pool.Add(poolKey, model);
}

Asset<Mesh> AssetLoader::ImportMesh(aiMesh *mesh, const aiScene *scene,
                                    const std::string &directory,
                                    const std::string &assetKey,
                                    Asset<Pipeline> pipeline) {
    (void)scene;
    (void)directory;

    if (sMeshPool.Contains(assetKey)) {
        return sMeshPool.Get(assetKey);
    }

    std::vector<Vertex> vertices(mesh->mNumVertices);
    for (u32 i = 0; i < mesh->mNumVertices; i++) {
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
            vertex.Tangent = {mesh->mTangents[i].x, mesh->mTangents[i].y,
                              mesh->mTangents[i].z};
        } else {
            vertex.Tangent = {0.0f, 0.0f, 0.0f};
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
    indices.resize(mesh->mNumFaces * 3);
    for (u32 i = 0; i < mesh->mNumFaces; i++) {
        aiFace face = mesh->mFaces[i];
        for (u32 j = 0; j < face.mNumIndices; j++) {
            indices[i * 3 + j] = face.mIndices[j];
        }
    }

    auto meshAsset = std::make_shared<Mesh>(
        vertices.data(), static_cast<u32>(vertices.size()), indices.data(),
        static_cast<u32>(indices.size()), pipeline.Get());
    return sMeshPool.Add(assetKey, meshAsset);
}

Asset<Material> AssetLoader::ImportLegacyMaterial(aiMesh *mesh,
                                                  const aiScene *scene,
                                                  const std::string &directory,
                                                  const std::string &assetKey) {
    aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];
    aiString materialName = material->GetName();
    if (materialName.length == 0) {
        materialName =
            aiString("Material_" + std::to_string(mesh->mMaterialIndex));
    }

    const std::string materialKey =
        assetKey + "#material:" + materialName.C_Str();
    Asset<Material> materialAsset =
        CreatePbrMaterial(materialKey, materialName.C_Str());

    LoadPbrMaterialSettings(materialAsset, material);

    for (u32 i = 0; i <= AI_TEXTURE_TYPE_MAX; i++) {
        aiTextureType textureType = static_cast<aiTextureType>(i);
        if (material->GetTextureCount(textureType) == 0) {
            continue;
        }

        std::string binding;
        if (!GetPbrMaterialTextureBinding(textureType, binding)) {
            LOG_WARNING("Unsupported texture type for PBR material: {}",
                        GetMaterialTextureBindingStr(textureType));
            continue;
        }

        LoadTextureInMaterial(materialAsset, textureType, scene, material,
                              directory, binding, materialKey);
    }

    return materialAsset;
}

b8 AssetLoader::LoadTextureInMaterial(Asset<Material> &materialAsset,
                                      const aiTextureType type,
                                      const aiScene *scene,
                                      const aiMaterial *material,
                                      const std::string &directory,
                                      const std::string &binding,
                                      const std::string &assetKey) {
    aiString str;
    if (material->GetTexture(type, 0, &str) == AI_SUCCESS) {
        Asset<Texture> texture = Asset<Texture>();

        if (str.C_Str()[0] == '*') {
            i32 textureIndex = std::atoi(str.C_Str() + 1);
            auto embeddedTexture = scene->mTextures[textureIndex];

            i32 width, height, channels;

            if (embeddedTexture->mHeight == 0) {
                stbi_uc *image_data = nullptr;

                image_data = stbi_load_from_memory(
                    reinterpret_cast<u8 *>(embeddedTexture->pcData),
                    embeddedTexture->mWidth, &width, &height, &channels, 4);

                texture = sTexturePool.Add(
                    assetKey + "#texture:" + str.C_Str(),
                    std::make_shared<Texture>(image_data, width, height,
                                              ImageFormat::R8G8B8A8_UNORM));

                stbi_image_free(image_data);
            } else {
                texture = sTexturePool.Add(
                    assetKey + "#texture:" + str.C_Str(),
                    std::make_shared<Texture>(
                        reinterpret_cast<u8 *>(embeddedTexture->pcData),
                        embeddedTexture->mWidth, embeddedTexture->mHeight,
                        ImageFormat::R8G8B8A8_UNORM));
            }
        } else {
            std::string texturePath = directory + "/" + str.C_Str();
            texture = LoadTextureInternal(texturePath);
        }

        materialAsset->SetTexture(binding, texture);

        return true;
    }

    return false;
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
        Asset<Texture> texture = LoadTextureInternal(texturePath);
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

    auto material = std::make_shared<Material>(base->GetPipeline(), 0);
    material->SetUnique(true);
    material->mIsInstance = true;
    material->mManifestPath = key;
    material->mName = instance->Name;

    material->SetMaterialSettings(ApplyMaterialSettingsOverride(
        base->GetMaterialSettings(), instance->Settings));
    for (const auto &[binding, texture] : base->GetBoundTextures()) {
        material->SetTexture(binding, texture);
    }

    for (const auto &binding : instance->Textures) {
        const std::filesystem::path texturePath =
            ResolveAssetPath(manifestPath, binding.Path);
        Asset<Texture> texture = LoadTextureInternal(texturePath);
        if (texture.IsValid()) {
            material->SetTexture(binding.Binding, texture);
        }
    }

    return sMaterialPool.Add(key, material);
}

Asset<Texture> AssetLoader::LoadTexture(const std::string &path) {
    return LoadTextureInternal(path);
}

Asset<Texture> AssetLoader::LoadTextureInternal(
    const std::filesystem::path &path) {
    const std::string key = CanonicalKey(path);
    if (sTexturePool.Contains(key)) {
        return sTexturePool.Get(key);
    }

    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        LOG_ERROR("Texture does not exist: {}", path.string());
        return Asset<Texture>();
    }

    return sTexturePool.Add(key, std::make_shared<Texture>(path.string()));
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
    clone->SetMaterialSettings(source->GetMaterialSettings());
    for (const auto &[binding, texture] : source->GetBoundTextures()) {
        clone->SetTexture(binding, texture);
    }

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
    const std::optional<ModelManifest> manifest =
        LoadModelManifest(manifestPath);
    if (!manifest) {
        return Asset<Model>();
    }

    const std::string key = CanonicalKey(manifestPath);
    Asset<Model> existing = sModelPool.Get(key);

    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
        manifest->SourcePath().string(), AssimpFlags(manifest->Import));
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error while reloading {}: {}",
                  manifest->SourcePath().string(), importer.GetErrorString());
        return existing;
    }

    if (!existing.IsValid()) {
        u32 nodeCounter = 0;
        return BuildNode(scene->mRootNode, scene,
                         manifest->SourcePath().parent_path().string(),
                         manifest->SourcePath().string(), key,
                         manifest->SourceHash, "", 0, manifest->ManifestPath,
                         manifest->Materials, sModelPool, nodeCounter, true);
    }

    AssetPool<Model> temporaryPool;
    u32 nodeCounter = 0;
    Asset<Model> fresh = BuildNode(
        scene->mRootNode, scene,
        manifest->SourcePath().parent_path().string(),
        manifest->SourcePath().string(), key, manifest->SourceHash, "", 0,
        manifest->ManifestPath, manifest->Materials, temporaryPool,
        nodeCounter, true);

    if (!fresh.IsValid()) {
        return existing;
    }

    existing->mMeshes = fresh->mMeshes;
    existing->mMaterials = fresh->mMaterials;
    existing->mChildren = fresh->mChildren;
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

    Asset<Material> materialAsset = sMaterialPool.Add(
        assetKey, std::make_shared<Material>(pipeline, 0));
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
    Asset<Shader> meshShader = LoadShader(
        "SnowEngine/assets/shaders/default.mesh", ShaderStage::Mesh);
    Asset<Shader> fragmentShader = LoadShader(
        "SnowEngine/assets/shaders/gBuffers.frag", ShaderStage::Fragment);

    PipelineDynamicInfo dynamicInfo{
        .ColorAttachmentFormats =
            {
                ImageFormat::R16G16B16A16_SFLOAT,
                ImageFormat::R16G16B16A16_SFLOAT,
                ImageFormat::R16G16B16A16_SFLOAT,
                ImageFormat::R16G16B16A16_SFLOAT,
                ImageFormat::R16G16B16A16_SFLOAT,
            },
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    return sGraphicsPipelinePool.Add(
        pipelineKey,
        std::shared_ptr<Pipeline>(Pipeline::CreateDynamic(
            {taskShader, meshShader, fragmentShader}, dynamicInfo)));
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
        "uAlbedoMap", "uNormalMap", "uMetallicRoughnessMap",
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
