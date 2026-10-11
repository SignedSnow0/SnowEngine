#pragma once

#include <string>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"

class aiNode;
struct aiScene;
class aiMesh;
struct aiMaterial;
struct aiScene;
enum aiTextureType;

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
 * To avoid reusing already loaded assets, the AssetLoader
 * uses AssetPools to query already imported assets and return an instance of
 * the already loaded asset if it exists. If the asset does not exist, it will
 * be imported and added to the AssetPool.
 *
 */
class AssetLoader {
public:
    AssetLoader() = delete;

    static Asset<Model> LoadModel(const std::string &path);
    static Asset<Shader> LoadShader(const std::string &path, ShaderStage stage);
    static Asset<Pipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<Pipeline> &pipeline = nullptr);
    static Asset<ComputePipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<ComputePipeline> &pipeline = nullptr);

    // Creates an independent copy of a material with its own GPU slot, so
    // editing it does not affect other meshes using the source material.
    // Returns an invalid asset if the source is invalid or the material
    // budget (MaterialManager::MaxMaterials) is exhausted.
    static Asset<Material> DuplicateMaterial(const Asset<Material> &source);

    // Creates a recursive shallow copy of a model: meshes/materials are
    // shared with the source, but the materials vectors are independent, so
    // per-entity material overrides can be applied without affecting other
    // entities loading the same model file.
    static Asset<Model> CloneModelShell(const Asset<Model> &source);

private:
    static Asset<Model> ProcessNode(aiNode *node, const aiScene *scene,
                                    const std::string &directory);
    static Asset<Mesh> ImportMesh(aiMesh *mesh, const aiScene *scene,
                                  const std::string &directory,
                                  Asset<Pipeline> pipeline);
    static Asset<Material> ImportMaterial(aiMesh *mesh, const aiScene *scene,
                                          const std::string &directory);
    static b8 LoadTextureInMaterial(Asset<Material> &materialAsset,
                                    const aiTextureType type,
                                    const aiScene *scene,
                                    const aiMaterial *material,
                                    const std::string &directory,
                                    const std::string &binding);
    static Asset<Material> CreatePbrMaterial(const std::string &materialName);
    static Asset<Material>
    CreateBlinnPhongMaterial(const std::string &materialName);
    static void SetDefaultTextures(Asset<Material> &materialAsset);
    static void LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                        const aiMaterial *material);

    static AssetPool<Texture> sTexturePool;
    static AssetPool<Material> sMaterialPool;
    static AssetPool<Mesh> sMeshPool;
    static AssetPool<Shader> sShaderPool;
    static AssetPool<Model> sModelPool;
    static AssetPool<Pipeline> sGraphicsPipelinePool;
    static AssetPool<ComputePipeline> sComputePipelinePool;
};
} // namespace SnowEngine