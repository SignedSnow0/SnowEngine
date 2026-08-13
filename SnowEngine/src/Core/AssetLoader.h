#pragma once

#include <cstdint>
#include <string>

#include "AssetPool.hpp"
#include "Graphics/Model.h"

class aiNode;
struct aiScene;
class aiMesh;

namespace SnowEngine {
class AssetLoader {
public:
    AssetLoader() = delete;

    static Asset<Model> LoadModel(const std::string &path);
    static Asset<VkShader> LoadShader(const std::string &path,
                                      VkShaderStageFlagBits stage);

private:
    static Asset<Model> ProcessNode(aiNode *node, const aiScene *scene,
                                    const std::string &directory);
    static Asset<Mesh> ImportMesh(aiMesh *mesh, const aiScene *scene,
                                  const std::string &directory);
    static Asset<Material> ImportMaterial(aiMesh *mesh, const aiScene *scene,
                                          const std::string &directory);

    static AssetPool<Texture> mTexturePool;
    static AssetPool<Material> mMaterialPool;
    static AssetPool<Mesh> mMeshPool;
    static AssetPool<VkShader> mShaderPool;
    static AssetPool<Model> mModelPool;
};
} // namespace SnowEngine