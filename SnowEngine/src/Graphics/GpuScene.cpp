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
std::vector<GpuEntity>
GpuScene::BuildEntities(const std::shared_ptr<Scene> &scene) {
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

            mat4 currentRootModel;
            mat4 prevRootModel;
            mat4 rootInverseTranspose(1.0f);
            b8 hasWorld = entity.HasComponent<WorldTransformComponent>();
            if (hasWorld) {
                const auto &wtf = entity.GetComponent<WorldTransformComponent>();
                currentRootModel = wtf.Current;
                prevRootModel = wtf.Previous;
                rootInverseTranspose = wtf.InverseTranspose;
            } else {
                currentRootModel = transform.LocalMatrix();
                prevRootModel = currentRootModel;
                const f32 det = glm::determinant(mat3(currentRootModel));
                rootInverseTranspose =
                    std::abs(det) > 1e-12f
                        ? glm::transpose(glm::inverse(currentRootModel))
                        : mat4(1.0f);
            }

            // Walk the model tree accumulating each node's local transform so
            // multi-node glTF/FBX/OBJ models preserve child offsets/rotations.
            ModelVisitor::ForEachNodeWithTransform(
                model.Model, mat4(1.0f),
                [&](const Asset<Model> &node, const mat4 &nodeLocalToRoot) {
                    const auto &meshes = node->Meshes();
                    const auto &materials = node->Materials();
                    const u32 count = static_cast<u32>(
                        std::min(meshes.size(), materials.size()));
                    if (count == 0) {
                        return;
                    }

                    const b8 isIdentityNode = (nodeLocalToRoot == mat4(1.0f));
                    const mat4 nodeCurrentModel =
                        isIdentityNode ? currentRootModel
                                       : (currentRootModel * nodeLocalToRoot);
                    const mat4 nodePrevModel =
                        isIdentityNode ? prevRootModel
                                       : (prevRootModel * nodeLocalToRoot);
                    mat4 transposeInverse = rootInverseTranspose;
                    if (!isIdentityNode) {
                        const f32 det =
                            glm::determinant(mat3(nodeCurrentModel));
                        transposeInverse =
                            std::abs(det) > 1e-12f
                                ? glm::transpose(glm::inverse(nodeCurrentModel))
                                : mat4(1.0f);
                    }

                    for (u32 i = 0; i < count; ++i) {
                        const auto &mesh = meshes[i];
                        const auto &material = materials[i];
                        if (!mesh.IsValid() || !material.IsValid()) {
                            continue;
                        }

                        const MaterialSettings &matSettings =
                            material->GetMaterialSettings();
                        u32 entityFlags = 0u;
                        if (matSettings.AlphaMode == AlphaMode::Blend) {
                            entityFlags |= kGpuEntityFlagTransparent;
                        } else if (matSettings.AlphaMode == AlphaMode::Mask) {
                            entityFlags |= kGpuEntityFlagAlphaMask;
                        } else if (matSettings.DoubleSided) {
                            entityFlags |= kGpuEntityFlagOpaqueDoubleSided;
                        } else {
                            entityFlags |= kGpuEntityFlagOpaque;
                        }
                        if (matSettings.DoubleSided) {
                            entityFlags |= kGpuEntityFlagDoubleSided;
                        }

                        entities.push_back(GpuEntity{
                            .Model = nodeCurrentModel,
                            .TransposeInverseModel = transposeInverse,
                            .PrevModel = nodePrevModel,
                            .Bounds = mesh->GetBounds(),
                            .MeshletCount = mesh->GetMeshletCount(),
                            .MaterialIndex = material->GetMaterialIndex(),
                            .MeshIndex = mesh->GetMeshIndex(),
                            .Flags = entityFlags,
                        });
                    }
                });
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
