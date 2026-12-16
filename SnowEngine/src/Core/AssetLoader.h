#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <assimp/material.h>

#include "Assets/ModelManifest.h"
#include "Core/AssetPool.hpp"
#include "Core/Types.h"

class aiNode;
struct aiScene;
class aiMesh;
struct aiMaterial;

namespace SnowEngine {
class Mesh;
class Material;
class Model;
class Shader;
class Texture;
class Pipeline;
class ComputePipeline;
enum class ShaderStage;

/**
 *@brief The AssetLoader is a collection of static methods used to import assets
 * that are expensive.
 *
 * Models are loaded through model manifests that point at the actual source
 * mesh. Materials are independent manifests (or instance manifests) resolved
 * from the model manifest. Raw model paths are still accepted for legacy
 * projects.
 */
class AssetLoader {
public:
    AssetLoader() = delete;

    static Asset<Model> LoadModel(const std::string &path);
    /** Rebuilds an already-loaded manifest model in place so entity references
     *  stay valid. Returns the existing asset, or loads it when not cached. */
    static Asset<Model> ReloadModel(const std::string &manifestPath);

    /** Loads a material manifest (.material.yaml) or material instance
     *  (.instance.yaml). */
    static Asset<Material> LoadMaterial(const std::string &manifestPath);
    static Asset<Texture> LoadTexture(const std::string &path);
    /** Shared 32x32 fallback texture for a PBR binding. */
    static Asset<Texture> GetDefaultTexture(const std::string &binding);

    static Asset<Shader> LoadShader(const std::string &path, ShaderStage stage);
    static Asset<Pipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<Pipeline> &pipeline = nullptr);
    static Asset<ComputePipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<ComputePipeline> &pipeline = nullptr);

    // Creates an independent copy of a material with its own GPU slot, so
    // editing it does not affect other meshes using the source material.
    // Returns an invalid asset if the source is invalid.
    static Asset<Material> DuplicateMaterial(const Asset<Material> &source);

    // Creates a recursive shallow copy of a model: meshes/materials are
    // shared with the source, but the materials vectors are independent, so
    // per-entity material overrides can be applied without affecting other
    // entities loading the same model file.
    static Asset<Model> CloneModelShell(const Asset<Model> &source);

private:
    static Asset<Model> LoadManifestModel(const std::string &manifestPath);
    static Asset<Model> LoadLegacyModel(const std::string &path);
    static Asset<Model> LoadLegacyModelFromScene(const aiScene *scene,
                                                 const std::string &path,
                                                 const std::string &directory);

    static Asset<Model> BuildNode(
        aiNode *node, const aiScene *scene, const std::string &directory,
        const std::string &sourcePath, const std::string &manifestKey,
        const std::string &sourceHash, const std::string &parentPath,
        u32 nodeIndex, const std::filesystem::path &manifestPath,
        const std::vector<ModelMaterialBinding> &bindings,
        AssetPool<Model> &modelPool, u32 &nodeCounter, b8 isRoot);

    static Asset<Mesh>
    ImportMesh(aiMesh *mesh, const aiScene *scene,
               const std::string &directory, const std::string &assetKey,
               Asset<Pipeline> pipeline);
    static Asset<Material> ImportLegacyMaterial(aiMesh *mesh,
                                               const aiScene *scene,
                                               const std::string &directory,
                                               const std::string &assetKey);
    static b8 LoadTextureInMaterial(Asset<Material> &materialAsset,
                                    const aiTextureType type,
                                    const aiScene *scene,
                                    const aiMaterial *material,
                                    const std::string &directory,
                                    const std::string &binding,
                                    const std::string &assetKey);
    static Asset<Material> CreatePbrMaterial(const std::string &assetKey,
                                             const std::string &name);
    static Asset<Pipeline> GetOrCreateDefaultPbrPipeline();
    static void SetDefaultTextures(Asset<Material> &materialAsset);
    static void LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                        const aiMaterial *material);

    static Asset<Material> LoadMaterialManifestInternal(
        const std::filesystem::path &manifestPath);
    static Asset<Material> LoadMaterialInstanceInternal(
        const std::filesystem::path &manifestPath);
    static Asset<Texture> LoadTextureInternal(const std::filesystem::path &path);
    static std::string CanonicalKey(const std::filesystem::path &path);
    static std::string CanonicalKey(const std::string &path);

    static AssetPool<Texture> sTexturePool;
    static AssetPool<Material> sMaterialPool;
    static AssetPool<Mesh> sMeshPool;
    static AssetPool<Shader> sShaderPool;
    static AssetPool<Model> sModelPool;
    static AssetPool<Pipeline> sGraphicsPipelinePool;
    static AssetPool<ComputePipeline> sComputePipelinePool;
};
} // namespace SnowEngine
