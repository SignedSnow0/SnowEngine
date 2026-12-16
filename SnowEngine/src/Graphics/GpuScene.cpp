#include "Graphics/GpuScene.h"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>

#include "Core/Components.h"
#include "Core/Scene.h"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Model.h"

namespace SnowEngine {
std::vector<GpuEntity> GpuScene::BuildEntities(
    const std::shared_ptr<Scene> &scene,
    const std::unordered_map<u32, mat4> &prevModels) {
    std::vector<GpuEntity> entities;
    if (!scene) {
        return entities;
    }

    scene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            if (!model.Model.IsValid()) {
                return;
            }
            if (entity.HasComponent<TagComponent>() &&
                !entity.GetComponent<TagComponent>().Visible) {
                return;
            }
            const mat4 currentModel = transform.Model();
            const mat4 transposeInverse =
                glm::transpose(glm::inverse(currentModel));
            mat4 prevModel = currentModel;
            auto prevIt = prevModels.find(static_cast<u32>(entity.GetHandle()));
            if (prevIt != prevModels.end()) {
                prevModel = prevIt->second;
            }

            auto modelEntities = ModelVisitor::TraverseModel<GpuEntity>(
                model.Model, [&](const Asset<Model> &model) {
                    std::vector<GpuEntity> result;
                    for (u32 i{0}; i < model->Meshes().size(); i++) {
                        const auto &mesh = model->Meshes()[i];
                        const auto &material = model->Materials()[i];

                        GpuEntity data{
                            .Model = currentModel,
                            .TransposeInverseModel = transposeInverse,
                            .PrevModel = prevModel,
                            .Bounds = mesh->GetBounds(),
                            .MeshletCount = mesh->GetMeshletCount(),
                            .MaterialIndex = material->GetMaterialIndex(),
                            .MeshIndex = mesh->GetMeshIndex(),
                            .Flags = 0,
                        };
                        result.push_back(data);
                    }
                    return result;
                });

            entities.insert(entities.end(), modelEntities.begin(),
                            modelEntities.end());
        });

    return entities;
}

void GpuScene::EnsureCapacity(u32 frameIndex, u32 imageCount,
                              u32 entityCount) {
    if (mEntities.size() < imageCount) {
        mEntities.resize(imageCount);
    }
    if (frameIndex >= imageCount) {
        return;
    }

    if (!mEntities[frameIndex]) {
        static constexpr u32 kInitialCapacity = 256;
        mEntities[frameIndex] = std::shared_ptr<StorageBuffer<GpuEntity>>(
            StorageBuffer<GpuEntity>::Create(
                std::max(entityCount, kInitialCapacity),
                MeshManager::Get().GetFramePool(), "GpuSceneEntities"));
        return;
    }

    if (mEntities[frameIndex]->GetCapacity() < entityCount) {
        mEntities[frameIndex]->Resize(std::max(
            entityCount, mEntities[frameIndex]->GetCapacity() * 2));
    }
}

void GpuScene::Update(u32 frameIndex, const std::vector<GpuEntity> &entities) {
    mEntityCount = static_cast<u32>(entities.size());

    auto *buffer = GetEntities(frameIndex);
    if (!buffer || entities.empty()) {
        return;
    }

    buffer->Update(entities.data(), 0, mEntityCount);
}

StorageBuffer<GpuEntity> *GpuScene::GetEntities(u32 frameIndex) const {
    if (frameIndex >= mEntities.size()) {
        return nullptr;
    }
    return mEntities[frameIndex].get();
}
} // namespace SnowEngine
