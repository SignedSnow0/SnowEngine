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
};
} // namespace SnowEngine