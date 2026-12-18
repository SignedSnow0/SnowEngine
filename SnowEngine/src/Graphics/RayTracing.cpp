#include "Graphics/RayTracing.h"

#include <algorithm>
#include <unordered_set>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Core/Scene.h"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
void RayTracing::OnSceneChanged(const std::shared_ptr<Scene> &scene) {
    if (Application::Get()) {
        Application::Get()->WaitGpuIdle();
    }

    mScene = scene;

    mTopLevelAccelerationStructure.reset();
    mBottomLevelAccelerationStructures.clear();
    mInstances.clear();
    ++mTlasGeneration;
}

void RayTracing::Update(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        u32 frameIndex) {
    if (!mScene) {
        return;
    }

    const size_t prevCount =
        mTopLevelAccelerationStructure ? mInstances.size() : 0;

    std::vector<AccelerationStructureInstance> newInstances;
    newInstances.reserve(mInstances.size());
    std::unordered_set<Asset<Mesh>> activeMeshes;

    mScene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            if (!model.Model.IsValid()) {
                return;
            }
            if (entity.HasComponent<TagComponent>() &&
                !entity.GetComponent<TagComponent>().Visible) {
                return;
            }
            const mat4 parentTransform =
                entity.HasComponent<WorldTransformComponent>()
                    ? entity.GetComponent<WorldTransformComponent>().Current
                    : transform.LocalMatrix();
            ModelVisitor::ForEachNodeWithTransform(
                model.Model, parentTransform,
                [&, this](const Asset<Model> &m, const mat4 &nodeWorld) {
                    const auto &meshes = m->Meshes();
                    const auto &materials = m->Materials();
                    const u32 count = static_cast<u32>(
                        std::min(meshes.size(), materials.size()));
                    for (u32 i = 0; i < count; ++i) {
                        const auto &mesh = meshes[i];
                        const auto &material = materials[i];
                        if (!mesh.IsValid() || !material.IsValid()) {
                            continue;
                        }
                        activeMeshes.insert(mesh);
                        if (!mBottomLevelAccelerationStructures.contains(mesh)) {
                            const u64 vertexAddress =
                                mesh->GetVertexDeviceAddress();
                            const u64 indexAddress =
                                mesh->GetIndexDeviceAddress();
                            if (vertexAddress == 0 ||
                                mesh->GetVertexCount() == 0) {
                                continue;
                            }
                            mBottomLevelAccelerationStructures[mesh] =
                                std::unique_ptr<
                                    BottomLevelAccelerationStructure>(
                                    BottomLevelAccelerationStructure::
                                        CreateFromAddresses(
                                            vertexAddress,
                                            mesh->GetVertexCount(),
                                            sizeof(Vertex), indexAddress,
                                            mesh->GetIndexCount()));
                        }

                        newInstances.push_back(AccelerationStructureInstance{
                            .Transform = nodeWorld,
                            .Blas =
                                mBottomLevelAccelerationStructures[mesh].get(),
                            .InstanceCustomIndex = material->GetMaterialIndex(),
                        });
                    }
                });
        });

    // Evict BLAS entries for meshes no longer present in the scene so removed
    // models do not leak BLAS and geometry VRAM forever.
    b8 hasUnusedBlas = false;
    for (const auto &[mesh, _] : mBottomLevelAccelerationStructures) {
        if (!activeMeshes.contains(mesh)) {
            hasUnusedBlas = true;
            break;
        }
    }

    if (newInstances.empty()) {
        mInstances.clear();
        if (mTopLevelAccelerationStructure || hasUnusedBlas) {
            if (Application::Get()) {
                Application::Get()->WaitGpuIdle();
            }
            mTopLevelAccelerationStructure.reset();
            mBottomLevelAccelerationStructures.clear();
            ++mTlasGeneration;
        }
        return;
    }

    b8 changed =
        (prevCount != newInstances.size()) || !mTopLevelAccelerationStructure;
    if (!changed) {
        for (size_t i = 0; i < newInstances.size(); ++i) {
            const auto &a = mInstances[i];
            const auto &b = newInstances[i];
            if (a.Blas != b.Blas ||
                a.InstanceCustomIndex != b.InstanceCustomIndex ||
                a.Mask != b.Mask || a.Flags != b.Flags ||
                a.Transform != b.Transform) {
                changed = true;
                break;
            }
        }
    }

    if (!changed && !hasUnusedBlas) {
        return;
    }

    const b8 needsRecreate =
        prevCount != newInstances.size() || !mTopLevelAccelerationStructure;
    // Only drain the GPU on structural changes (TLAS reallocation or BLAS
    // eviction). Pure transform/material updates refit inline in the frame's
    // command buffer with zero WaitGpuIdle stall!
    if (needsRecreate || hasUnusedBlas) {
        if (Application::Get()) {
            Application::Get()->WaitGpuIdle();
        }
    }

    if (hasUnusedBlas) {
        for (auto it = mBottomLevelAccelerationStructures.begin();
             it != mBottomLevelAccelerationStructures.end();) {
            if (!activeMeshes.contains(it->first)) {
                it = mBottomLevelAccelerationStructures.erase(it);
            } else {
                ++it;
            }
        }
    }

    if (!changed) {
        return;
    }

    mInstances = std::move(newInstances);
    if (needsRecreate) {
        mTopLevelAccelerationStructure =
            std::unique_ptr<TopLevelAccelerationStructure>(
                TopLevelAccelerationStructure::Create(
                    static_cast<u32>(mInstances.size())));
        ++mTlasGeneration;
    }

    if (commandBuffer) {
        mTopLevelAccelerationStructure->RecordUpdateInstances(
            commandBuffer, mInstances.data(),
            static_cast<u32>(mInstances.size()), frameIndex);
    } else {
        mTopLevelAccelerationStructure->UpdateInstances(
            mInstances.data(), static_cast<u32>(mInstances.size()));
    }
}
} // namespace SnowEngine