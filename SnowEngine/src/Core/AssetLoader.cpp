#include "AssetLoader.h"

#include <array>
#include <filesystem>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <stb_image.h>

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
struct DefaultTexture {
    std::string binding;
    u8 rgba[4];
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

b8 GetBlinnPhongMaterialTextureBinding(const aiTextureType type,
                                       std::string &outBinding) {
    switch (type) {
    case aiTextureType_DIFFUSE:
    case aiTextureType_BASE_COLOR:
        outBinding = "uAlbedoMap";
        return true;
    default:
        return false;
    }
}

AssetPool<Texture> AssetLoader::sTexturePool;
AssetPool<Material> AssetLoader::sMaterialPool;
AssetPool<Mesh> AssetLoader::sMeshPool;
AssetPool<Shader> AssetLoader::sShaderPool;
AssetPool<Model> AssetLoader::sModelPool;
AssetPool<Pipeline> AssetLoader::sGraphicsPipelinePool;
AssetPool<ComputePipeline> AssetLoader::sComputePipelinePool;

Asset<Model> AssetLoader::LoadModel(const std::string &path) {
    if (sModelPool.Contains(path)) {
        return sModelPool.Get(path);
    }

    Assimp::Importer importer;

    const aiScene *scene = importer.ReadFile(
        path, aiProcess_Triangulate | aiProcess_FlipUVs |
                  aiProcess_GenSmoothNormals | aiProcess_CalcTangentSpace);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE ||
        !scene->mRootNode) {
        LOG_ERROR("Assimp error: {}", importer.GetErrorString());
        return Asset<Model>();
    }

    std::string directory = std::filesystem::path(path).parent_path().string();
    return ProcessNode(scene->mRootNode, scene, directory);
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

Asset<Model> AssetLoader::ProcessNode(aiNode *node, const aiScene *scene,
                                      const std::string &directory) {
    Model *model = new Model();

    model->mChildren.reserve(node->mNumChildren);
    for (u32 i = 0; i < node->mNumChildren; i++) {
        auto childModel = ProcessNode(node->mChildren[i], scene, directory);
        model->mChildren.push_back(childModel);
    }

    model->mMeshes.reserve(node->mNumMeshes);
    for (u32 i = 0; i < node->mNumMeshes; i++) {
        aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];

        Asset<Material> materialAsset = ImportMaterial(mesh, scene, directory);
        Asset<Mesh> meshAsset =
            ImportMesh(mesh, scene, directory, materialAsset->GetPipeline());

        model->mMeshes.push_back(meshAsset);

        model->mMaterials.push_back(materialAsset);
    }

    std::string assetEntry = directory + "/" + node->mName.C_Str();
    return sModelPool.Add(assetEntry, std::shared_ptr<Model>(model));
}

Asset<Mesh> AssetLoader::ImportMesh(aiMesh *mesh, const aiScene *scene,
                                    const std::string &directory,
                                    Asset<Pipeline> pipeline) {
    std::string assetEntry = directory + "/" + mesh->mName.C_Str();
    if (sMeshPool.Contains(assetEntry)) {
        return sMeshPool.Get(assetEntry);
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
    return sMeshPool.Add(assetEntry, meshAsset);
}

Asset<Material> AssetLoader::ImportMaterial(aiMesh *mesh, const aiScene *scene,
                                            const std::string &directory) {
    aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];
    aiString materialName = material->GetName();
    if (materialName.length == 0) {
        materialName =
            aiString("Material_" + std::to_string(mesh->mMaterialIndex));
    }

    u32 shadingMode;
    material->Get(AI_MATKEY_SHADING_MODEL, shadingMode);

    Asset<Material> materialAsset = Asset<Material>();
    if (shadingMode == aiShadingMode_PBR_BRDF) {
        materialAsset = CreatePbrMaterial(materialName.C_Str());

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
                                  directory, binding);
        }
    } else {
        materialAsset = CreateBlinnPhongMaterial(materialName.C_Str());

        for (u32 i = 0; i <= AI_TEXTURE_TYPE_MAX; i++) {
            aiTextureType textureType = static_cast<aiTextureType>(i);
            if (material->GetTextureCount(textureType) == 0) {
                continue;
            }

            std::string binding;
            if (!GetBlinnPhongMaterialTextureBinding(textureType, binding)) {
                LOG_WARNING(
                    "Unsupported texture type for Blinn-Phong material: {}",
                    GetMaterialTextureBindingStr(textureType));
                continue;
            }

            LoadTextureInMaterial(materialAsset, textureType, scene, material,
                                  directory, binding);
        }
    }

    return materialAsset;
}

Asset<Material> AssetLoader::DuplicateMaterial(const Asset<Material> &source) {
    if (!source.IsValid()) {
        LOG_WARNING("Trying to duplicate an invalid material.");
        return Asset<Material>();
    }

    MaterialManager &manager = MaterialManager::Get();
    if ((source->IsPbr() &&
         manager.GetPbrMaterialCount() >= MaterialManager::MaxMaterials) ||
        (!source->IsPbr() &&
         manager.GetDefaultMaterialCount() >= MaterialManager::MaxMaterials)) {
        LOG_WARNING("Cannot duplicate material: material budget exhausted.");
        return Asset<Material>();
    }

    auto clone =
        std::make_shared<Material>(source->GetPipeline(), 0, source->IsPbr());
    clone->SetUnique(true);
    if (source->IsPbr()) {
        clone->SetMaterialSettings(source->GetMaterialSettings().Pbr);
    } else {
        clone->SetMaterialSettings(source->GetMaterialSettings().Default);
    }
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

b8 AssetLoader::LoadTextureInMaterial(Asset<Material> &materialAsset,
                                      const aiTextureType type,
                                      const aiScene *scene,
                                      const aiMaterial *material,
                                      const std::string &directory,
                                      const std::string &binding) {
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
                    directory + "/" + str.C_Str(),
                    std::make_shared<Texture>(image_data, width, height,
                                              ImageFormat::R8G8B8A8_UNORM));

                stbi_image_free(image_data);
            } else {
                texture = sTexturePool.Add(
                    directory + "/" + str.C_Str(),
                    std::make_shared<Texture>(
                        reinterpret_cast<u8 *>(embeddedTexture->pcData),
                        embeddedTexture->mWidth, embeddedTexture->mHeight,
                        ImageFormat::R8G8B8A8_UNORM));
            }
        } else {
            std::string texturePath = directory + "/" + str.C_Str();
            if (sTexturePool.Contains(texturePath)) {
                texture = sTexturePool.Get(texturePath);
            } else {
                texture = sTexturePool.Add(
                    texturePath, std::make_shared<Texture>(texturePath));
            }
        }

        materialAsset->SetTexture(binding, texture);

        return true;
    }

    return false;
}

Asset<Material>
AssetLoader::CreatePbrMaterial(const std::string &materialName) {
    Asset<Material> materialAsset;
    if (sMaterialPool.Contains(materialName)) {
        materialAsset = sMaterialPool.Get(materialName);
    } else {
        Asset<Shader> taskShader = Asset<Shader>();
        Asset<Shader> meshShader = Asset<Shader>();
        Asset<Shader> fragmentShader = Asset<Shader>();
        if (sShaderPool.Contains(
                "SnowEngine/assets/shaders/meshletCuller.task")) {
            taskShader =
                sShaderPool.Get("SnowEngine/assets/shaders/meshletCuller.task");
        } else {
            taskShader = sShaderPool.Add(
                "SnowEngine/assets/shaders/meshletCuller.task",
                std::shared_ptr<Shader>(Shader::Create(
                    "SnowEngine/assets/shaders/meshletCuller.task",
                    ShaderStage::Task)));
        }
        if (sShaderPool.Contains("SnowEngine/assets/shaders/default.mesh")) {
            meshShader =
                sShaderPool.Get("SnowEngine/assets/shaders/default.mesh");
        } else {
            meshShader =
                sShaderPool.Add("SnowEngine/assets/shaders/default.mesh",
                                std::shared_ptr<Shader>(Shader::Create(
                                    "SnowEngine/assets/shaders/default.mesh",
                                    ShaderStage::Mesh)));
        }
        if (sShaderPool.Contains("SnowEngine/assets/shaders/default.mesh")) {
            meshShader =
                sShaderPool.Get("SnowEngine/assets/shaders/default.mesh");
        } else {
            meshShader =
                sShaderPool.Add("SnowEngine/assets/shaders/default.mesh",
                                std::shared_ptr<Shader>(Shader::Create(
                                    "SnowEngine/assets/shaders/default.mesh",
                                    ShaderStage::Mesh)));
        }
        if (sShaderPool.Contains("SnowEngine/assets/shaders/pbr.frag")) {
            fragmentShader =
                sShaderPool.Get("SnowEngine/assets/shaders/pbr.frag");
        } else {
            fragmentShader =
                sShaderPool.Add("SnowEngine/assets/shaders/pbr.frag",
                                std::shared_ptr<Shader>(Shader::Create(
                                    "SnowEngine/assets/shaders/pbr.frag",
                                    ShaderStage::Fragment)));
        }

        Asset<Pipeline> pipeline = Asset<Pipeline>();
        if (sGraphicsPipelinePool.Contains(
                "SnowEngine/assets/pipelines/pbr.pipeline")) {
            pipeline = sGraphicsPipelinePool.Get(
                "SnowEngine/assets/pipelines/pbr.pipeline");
        } else {
            PipelineDynamicInfo dynamicInfo{
                .ColorAttachmentFormats = {ImageFormat::R16G16B16A16_SFLOAT},
                .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
            };

            pipeline = sGraphicsPipelinePool.Add(
                "SnowEngine/assets/pipelines/pbr.pipeline",
                std::shared_ptr<Pipeline>(Pipeline::CreateDynamic(
                    {taskShader, meshShader, fragmentShader}, dynamicInfo)));
        }

        materialAsset = sMaterialPool.Add(
            materialName, std::make_shared<Material>(pipeline, 0, true));

        SetDefaultTextures(materialAsset);
    }

    return materialAsset;
}

Asset<Material>
AssetLoader::CreateBlinnPhongMaterial(const std::string &materialName) {
    Asset<Material> materialAsset;
    if (sMaterialPool.Contains(materialName)) {
        materialAsset = sMaterialPool.Get(materialName);
    } else {
        Asset<Shader> taskShader = Asset<Shader>();
        Asset<Shader> meshShader = Asset<Shader>();
        Asset<Shader> fragmentShader = Asset<Shader>();
        if (sShaderPool.Contains(
                "SnowEngine/assets/shaders/meshletCuller.task")) {
            taskShader =
                sShaderPool.Get("SnowEngine/assets/shaders/meshletCuller.task");
        } else {
            taskShader = sShaderPool.Add(
                "SnowEngine/assets/shaders/meshletCuller.task",
                std::shared_ptr<Shader>(Shader::Create(
                    "SnowEngine/assets/shaders/meshletCuller.task",
                    ShaderStage::Task)));
        }
        if (sShaderPool.Contains("SnowEngine/assets/shaders/default.mesh")) {
            meshShader =
                sShaderPool.Get("SnowEngine/assets/shaders/default.mesh");
        } else {
            meshShader =
                sShaderPool.Add("SnowEngine/assets/shaders/default.mesh",
                                std::shared_ptr<Shader>(Shader::Create(
                                    "SnowEngine/assets/shaders/default.mesh",
                                    ShaderStage::Mesh)));
        }
        if (sShaderPool.Contains("SnowEngine/assets/shaders/default.frag")) {
            fragmentShader =
                sShaderPool.Get("SnowEngine/assets/shaders/default.frag");
        } else {
            fragmentShader =
                sShaderPool.Add("SnowEngine/assets/shaders/default.frag",
                                std::shared_ptr<Shader>(Shader::Create(
                                    "SnowEngine/assets/shaders/default.frag",
                                    ShaderStage::Fragment)));
        }

        Asset<Pipeline> pipeline = Asset<Pipeline>();
        if (sGraphicsPipelinePool.Contains(
                "SnowEngine/assets/pipelines/default.pipeline")) {
            pipeline = sGraphicsPipelinePool.Get(
                "SnowEngine/assets/pipelines/default.pipeline");
        } else {
            PipelineDynamicInfo dynamicInfo{
                .ColorAttachmentFormats = {ImageFormat::R16G16B16A16_SFLOAT},
                .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
            };

            pipeline = sGraphicsPipelinePool.Add(
                "SnowEngine/assets/pipelines/default.pipeline",
                std::shared_ptr<Pipeline>(Pipeline::CreateDynamic(
                    {taskShader, meshShader, fragmentShader}, dynamicInfo)));
        }

        materialAsset = sMaterialPool.Add(
            materialName, std::make_shared<Material>(pipeline, 0, false));

        SetDefaultTextures(materialAsset);
    }
    return materialAsset;
}

void AssetLoader::SetDefaultTextures(Asset<Material> &materialAsset) {
    const std::array<DefaultTexture, 5> defaultTextures = {{
        {"uAlbedoMap", {255, 255, 255, 255}},
        {"uNormalMap", {128, 128, 255, 255}},
        {"uMetallicRoughnessMap", {255, 255, 255, 255}},
        {"uAmbientOcclusionMap", {255, 255, 255, 255}},
        {"uEmissionMap", {0, 0, 0, 255}},
    }};

    for (const auto &defaultTexture : defaultTextures) {
        if (!materialAsset->IsPbr() && defaultTexture.binding != "uAlbedoMap" &&
            defaultTexture.binding != "uNormalMap") {
            continue;
        }

        std::string texturePath = "default" + defaultTexture.binding;

        Asset<Texture> texture = Asset<Texture>();
        if (sTexturePool.Contains(texturePath)) {
            texture = sTexturePool.Get(texturePath);
        } else {
            constexpr u32 width = 32;
            constexpr u32 height = 32;
            std::vector<u8> pixelData(width * height * 4);
            for (u32 i = 0; i < width * height; i++) {
                for (u32 c = 0; c < 4; c++) {
                    pixelData[i * 4 + c] = defaultTexture.rgba[c];
                }
            }

            texture = sTexturePool.Add(
                texturePath,
                std::make_shared<Texture>(pixelData.data(), width, height,
                                          ImageFormat::R8G8B8A8_UNORM));
        }

        materialAsset->SetTexture(defaultTexture.binding, texture);
    }
}

void AssetLoader::LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                          const aiMaterial *material) {
    PbrMaterialSettings materialSettings =
        materialAsset->GetMaterialSettings().Pbr;

    aiColor3D color3;
    aiColor4D color4;
    f32 flt;

    if (material->Get(AI_MATKEY_COLOR_DIFFUSE, color4) == AI_SUCCESS) {
        materialSettings.Color = {color4.r, color4.g, color4.b};
    }
    if (material->Get(AI_MATKEY_COLOR_EMISSIVE, color3) == AI_SUCCESS) {
        materialSettings.EmissiveColor = {color3.r, color3.g, color3.b};
    }
    if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, flt) == AI_SUCCESS) {
        materialSettings.RoughnessFactor = flt;
    }
    if (material->Get(AI_MATKEY_METALLIC_FACTOR, flt) == AI_SUCCESS) {
        materialSettings.MetallicFactor = flt;
    }
    if (material->Get(AI_MATKEY_EMISSIVE_INTENSITY, flt) == AI_SUCCESS) {
        materialSettings.EmissiveFactor = flt;
    }

    materialAsset->SetMaterialSettings(materialSettings);
}
} // namespace SnowEngine