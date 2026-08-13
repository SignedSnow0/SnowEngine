#include "AssetLoader.h"

#include <filesystem>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include "Core/Logger.h"
#include "Graphics/Texture.h"

namespace SnowEngine {
AssetPool<Texture> AssetLoader::mTexturePool;
AssetPool<Material> AssetLoader::mMaterialPool;
AssetPool<Mesh> AssetLoader::mMeshPool;
AssetPool<VkShader> AssetLoader::mShaderPool;
AssetPool<Model> AssetLoader::mModelPool;

Asset<Model> AssetLoader::LoadModel(const std::string &path) {
    if (mModelPool.Contains(path)) {
        return mModelPool.Get(path);
    }

    Assimp::Importer importer;

    const aiScene *scene = importer.ReadFile(
        path, aiProcess_Triangulate | aiProcess_FlipUVs |
                  aiProcess_CalcTangentSpace | aiProcess_PreTransformVertices);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error: {}", importer.GetErrorString());
        return Asset<Model>();
    }

    std::string directory = std::filesystem::path(path).parent_path().string();
    return ProcessNode(scene->mRootNode, scene, directory);
}

Asset<VkShader> AssetLoader::LoadShader(const std::string &path,
                                        VkShaderStageFlagBits stage) {
    if (mShaderPool.Contains(path)) {
        return mShaderPool.Get(path);
    }

    std::shared_ptr<VkCore> graphics = Application::Get()->GraphicsCore();
    auto shader = std::make_shared<VkShader>(graphics, path, stage);
    return mShaderPool.Add(path, shader);
}

Asset<Model> AssetLoader::ProcessNode(aiNode *node, const aiScene *scene,
                                      const std::string &directory) {
    Model *model = new Model();

    model->mChildren.reserve(node->mNumChildren);
    for (uint32_t i = 0; i < node->mNumChildren; i++) {
        auto childModel = ProcessNode(node->mChildren[i], scene, directory);
        model->mChildren.push_back(childModel);
    }

    model->mMeshes.reserve(node->mNumMeshes);
    for (uint32_t i = 0; i < node->mNumMeshes; i++) {
        aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];

        Asset<Material> materialAsset = ImportMaterial(mesh, scene, directory);
        Asset<Mesh> meshAsset = ImportMesh(mesh, scene, directory);

        model->mMeshes.push_back(meshAsset);

        model->mMaterials.push_back(materialAsset);
    }

    std::string assetEntry = directory + "/" + node->mName.C_Str();
    return mModelPool.Add(assetEntry, std::shared_ptr<Model>(model));
}

Asset<Mesh> AssetLoader::ImportMesh(aiMesh *mesh, const aiScene *scene,
                                    const std::string &directory) {
    std::string assetEntry = directory + "/" + mesh->mName.C_Str();
    if (mMeshPool.Contains(assetEntry)) {
        return mMeshPool.Get(assetEntry);
    }

    LOG_INFO("Processing mesh {} with {} vertices and {} faces", assetEntry,
             mesh->mNumVertices, mesh->mNumFaces);

    std::vector<Vertex> vertices(mesh->mNumVertices);
    for (uint32_t i = 0; i < mesh->mNumVertices; i++) {
        Vertex vertex;
        vertex.Position = {mesh->mVertices[i].x, mesh->mVertices[i].y,
                           mesh->mVertices[i].z};
        vertex.Normal = {mesh->mNormals[i].x, mesh->mNormals[i].y,
                         mesh->mNormals[i].z};

        if (mesh->HasTextureCoords(0)) {
            vertex.UV = {mesh->mTextureCoords[0][i].x,
                         mesh->mTextureCoords[0][i].y};
        } else {
            vertex.UV = {0.0f, 0.0f};
        }

        vertices[i] = vertex;
    }

    std::vector<uint32_t> indices;
    indices.resize(mesh->mNumFaces * 3);
    for (uint32_t i = 0; i < mesh->mNumFaces; i++) {
        aiFace face = mesh->mFaces[i];
        for (uint32_t j = 0; j < face.mNumIndices; j++) {
            indices[i * 3 + j] = face.mIndices[j];
        }
    }

    auto meshAsset = std::make_shared<Mesh>(
        vertices.data(), static_cast<uint32_t>(vertices.size()), indices.data(),
        static_cast<uint32_t>(indices.size()));
    return mMeshPool.Add(assetEntry, meshAsset);
}

Asset<Material> AssetLoader::ImportMaterial(aiMesh *mesh, const aiScene *scene,
                                            const std::string &directory) {
    std::shared_ptr<VkCore> graphics = Application::Get()->GraphicsCore();

    aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];

    for (uint32_t i = 0; i < material->GetTextureCount(aiTextureType_DIFFUSE);
         i++) {
        aiString str;
        material->GetTexture(aiTextureType_DIFFUSE, i, &str);

        std::string texturePath = directory + "/" + str.C_Str();
        Asset<Texture> texture = Asset<Texture>();
        if (mTexturePool.Contains(texturePath)) {
            texture = mTexturePool.Get(texturePath);
        } else {
            texture = mTexturePool.Add(
                texturePath, std::make_shared<Texture>(graphics, texturePath));

            LOG_INFO("Added texture {}", texturePath);
        }

        Asset<Material> materialAsset = Asset<Material>();
        aiString materialName = material->GetName();
        if (mMaterialPool.Contains(materialName.C_Str())) {
            materialAsset = mMaterialPool.Get(materialName.C_Str());
        } else {
            Asset<VkShader> vertexShader = Asset<VkShader>();
            Asset<VkShader> fragmentShader = Asset<VkShader>();
            if (mShaderPool.Contains(
                    "SnowEngine/assets/shaders/default.vert")) {
                vertexShader =
                    mShaderPool.Get("SnowEngine/assets/shaders/default.vert");
            } else {
                vertexShader = mShaderPool.Add(
                    "SnowEngine/assets/shaders/default.vert",
                    std::make_shared<VkShader>(
                        graphics, "SnowEngine/assets/shaders/default.vert",
                        VK_SHADER_STAGE_VERTEX_BIT));
            }
            if (mShaderPool.Contains(
                    "SnowEngine/assets/shaders/default.frag")) {
                fragmentShader =
                    mShaderPool.Get("SnowEngine/assets/shaders/default.frag");
            } else {
                fragmentShader = mShaderPool.Add(
                    "SnowEngine/assets/shaders/default.frag",
                    std::make_shared<VkShader>(
                        graphics, "SnowEngine/assets/shaders/default.frag",
                        VK_SHADER_STAGE_FRAGMENT_BIT));
            }

            std::shared_ptr<VkGraphicsPipeline> pipeline =
                std::make_shared<VkGraphicsPipeline>(
                    graphics,
                    std::vector<VkShader *>{vertexShader.Get(),
                                            fragmentShader.Get()},
                    VkExtent2D{1920, 1080}, Application::Get()->RenderPass());

            materialAsset = mMaterialPool.Add(
                materialName.C_Str(), std::make_shared<Material>(pipeline, 1));

            LOG_INFO("Added material {}", materialName.C_Str());
        }

        materialAsset->SetTexture("albedo", texture);

        return materialAsset;
    }

    return Asset<Material>();
}
} // namespace SnowEngine