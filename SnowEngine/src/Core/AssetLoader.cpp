#include "AssetLoader.h"

#include <filesystem>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include "Core/Logger.h"
#include "Graphics/Texture.h"

namespace SnowEngine {

static std::map<uint32_t, Texture *> sTextureCache;

void ClearTextureCache() { sTextureCache.clear(); }

void FillTextureCache(const std::string &directory, const aiScene *scene) {
    LOG_INFO("Filling texture cache for directory: {} with {} materials",
             directory, scene->mNumMaterials);
    for (uint32_t i = 0; i < scene->mNumMaterials; i++) {
        aiMaterial *material = scene->mMaterials[i];
        aiString texturePath;

        if (aiGetMaterialTexture(material, aiTextureType_DIFFUSE, 0,
                                 &texturePath) == AI_SUCCESS ||
            aiGetMaterialTexture(material, aiTextureType_BASE_COLOR, 0,
                                 &texturePath) == AI_SUCCESS) {

            std::string pathStr = texturePath.C_Str();
            if (!pathStr.empty()) {
                std::string fullPath = directory + "/" + pathStr;
                sTextureCache[i] =
                    new Texture(Application::Get()->GraphicsCore(), fullPath);

                LOG_INFO(
                    "Loaded texture for material index {} (base color): {}", i,
                    fullPath);
            }
        }
    }
}

std::shared_ptr<Material> CreateMaterial(const aiMesh *mesh,
                                         const aiScene *scene) {
    aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];

    static std::shared_ptr<VkShader> vertexShader = std::make_shared<VkShader>(
        Application::Get()->GraphicsCore(),
        "SnowEngine/assets/shaders/default.vert", VK_SHADER_STAGE_VERTEX_BIT);
    static std::shared_ptr<VkShader> fragmentShader =
        std::make_shared<VkShader>(Application::Get()->GraphicsCore(),
                                   "SnowEngine/assets/shaders/default.frag",
                                   VK_SHADER_STAGE_FRAGMENT_BIT);

    static std::shared_ptr<VkGraphicsPipeline> pipeline =
        std::make_shared<VkGraphicsPipeline>(
            Application::Get()->GraphicsCore(),
            std::vector<std::shared_ptr<VkShader>>{vertexShader,
                                                   fragmentShader},
            Application::Get()->Surface()->Extent(),
            Application::Get()->RenderPass());
    uint32_t setIndex = 1;

    if (sTextureCache.find(mesh->mMaterialIndex) != sTextureCache.end()) {
        Texture *texture = sTextureCache[mesh->mMaterialIndex];

        std::shared_ptr<Material> newMaterial =
            std::make_shared<Material>(pipeline, setIndex);
        newMaterial->SetTexture("albedo", texture);

        return newMaterial;

    } else {
        LOG_WARNING("No texture found for material index: {}",
                    mesh->mMaterialIndex);
        return nullptr;
    }
}

std::shared_ptr<Model> AssetLoader::LoadModel(const std::string &path) {
    Assimp::Importer importer;

    const aiScene *scene = importer.ReadFile(
        path, aiProcess_Triangulate | aiProcess_FlipUVs |
                  aiProcess_CalcTangentSpace | aiProcess_PreTransformVertices);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error: {}", importer.GetErrorString());
        return nullptr;
    }

    std::string directory = std::filesystem::path(path).parent_path().string();
    FillTextureCache(directory, scene);

    return std::shared_ptr<Model>(ProcessNode(scene->mRootNode, scene));
}

Model *AssetLoader::ProcessNode(aiNode *node, const aiScene *scene) {
    Model *model = new Model();
    model->mChildren.reserve(node->mNumChildren);
    for (uint32_t i = 0; i < node->mNumChildren; i++) {
        model->mChildren.push_back(
            std::unique_ptr<Model>(ProcessNode(node->mChildren[i], scene)));
    }

    model->mMeshes.reserve(node->mNumMeshes);
    for (uint32_t i = 0; i < node->mNumMeshes; i++) {
        aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];

        std::shared_ptr<Mesh> newMesh = ProcessMesh(mesh, scene);
        std::shared_ptr<Material> newMaterial = CreateMaterial(mesh, scene);

        model->mMeshes.push_back(newMesh);
        model->mMaterials.push_back(newMaterial);
    }

    return model;
}

std::shared_ptr<Mesh> AssetLoader::ProcessMesh(aiMesh *mesh,
                                               const aiScene *scene) {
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

    return std::make_shared<Mesh>(
        vertices.data(), static_cast<uint32_t>(vertices.size()), indices.data(),
        static_cast<uint32_t>(indices.size()));
}
} // namespace SnowEngine