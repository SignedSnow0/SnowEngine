#pragma once

#include <cstdint>
#include <string>

#include "Core/AssetPool.hpp"
#include "Graphics/Material.h"
#include "Graphics/Model.h"

class aiNode;
struct aiScene;
class aiMesh;
struct aiMaterial;
enum aiTextureType;

namespace SnowEngine {
namespace Vulkan {
class VkGraphicsPipeline;
class VkShader;
} // namespace Vulkan

class AssetLoader {
public:
    AssetLoader() = delete;

    static Asset<Model> LoadModel(const std::string &path);
    static Asset<Vulkan::VkShader> LoadShader(const std::string &path,
                                              VkShaderStageFlagBits stage);

private:
    static Asset<Model> ProcessNode(aiNode *node, const aiScene *scene,
                                    const std::string &directory);
    static Asset<Mesh> ImportMesh(aiMesh *mesh, const aiScene *scene,
                                  const std::string &directory);
    static Asset<Material> ImportMaterial(aiMesh *mesh, const aiScene *scene,
                                          const std::string &directory);
    static void LoadTextureInMaterial(Asset<Material> &materialAsset,
                                      const aiTextureType type,
                                      const aiMaterial *material,
                                      const std::string &directory,
                                      const std::string &binding);
    static Asset<Material> CreatePbrMaterial(const std::string &materialName);
    static Asset<Material>
    CreateBlinnPhongMaterial(const std::string &materialName);

    static AssetPool<Texture> sTexturePool;
    static AssetPool<Material> sMaterialPool;
    static AssetPool<Mesh> sMeshPool;
    static AssetPool<Vulkan::VkShader> sShaderPool;
    static AssetPool<Model> sModelPool;
    static AssetPool<Vulkan::VkGraphicsPipeline> sGraphicsPipelinePool;
};
} // namespace SnowEngine