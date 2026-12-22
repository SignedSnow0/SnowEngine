#include "Graphics/RayTracing.h"

#include <algorithm>
#include <unordered_set>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Core/Logger.h"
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
    mEmissiveTriangles.clear();
    mEmissiveTotalWeight = 0.0f;
    ++mTlasGeneration;
}

void RayTracing::Update(const std::shared_ptr<CommandBuffer> &commandBuffer,
                        u32 frameIndex) {
    if (!mScene) {
        mEmissiveTriangles.clear();
        mEmissiveTotalWeight = 0.0f;
        return;
    }

    mEmissiveTriangles.clear();
    mEmissiveTotalWeight = 0.0f;
    b8 emissiveLimitHit = false;
    constexpr vec3 kLuminance{0.2126f, 0.7152f, 0.0722f};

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

                        // Collect emissive geometry in world space for
                        // next-event estimation in the GI probe ray tracer.
                        const MaterialSettings &settings =
                            material->GetMaterialSettings();
                        const vec3 emission = glm::max(
                            settings.EmissiveColor * settings.EmissiveFactor,
                            vec3(0.0f));
                        const f32 luminance = glm::dot(emission, kLuminance);
                        if (luminance > 1e-6f) {
                            const auto &positions = mesh->GetCpuPositions();
                            const auto &indices = mesh->GetCpuIndices();
                            const u32 positionCount =
                                static_cast<u32>(positions.size());
                            const u32 indexCount =
                                static_cast<u32>(indices.size());
                            for (u32 t = 0; t + 2 < indexCount; t += 3) {
                                if (mEmissiveTriangles.size() >=
                                    kMaxEmissiveTriangles) {
                                    emissiveLimitHit = true;
                                    break;
                                }
                                const u32 i0 = indices[t];
                                const u32 i1 = indices[t + 1];
                                const u32 i2 = indices[t + 2];
                                if (i0 >= positionCount || i1 >= positionCount ||
                                    i2 >= positionCount) {
                                    continue;
                                }
                                const vec3 p0 = vec3(
                                    nodeWorld * vec4(positions[i0], 1.0f));
                                const vec3 p1 = vec3(
                                    nodeWorld * vec4(positions[i1], 1.0f));
                                const vec3 p2 = vec3(
                                    nodeWorld * vec4(positions[i2], 1.0f));
                                const f32 area = 0.5f * glm::length(
                                    glm::cross(p1 - p0, p2 - p0));
                                if (!(area > 1e-10f)) {
                                    continue;
                                }
                                mEmissiveTotalWeight += area * luminance;
                                mEmissiveTriangles.push_back(EmissiveTriangle{
                                    .V0Area = vec4(p0, area),
                                    .V1Cdf = vec4(p1, mEmissiveTotalWeight),
                                    .V2Pad = vec4(p2, 0.0f),
                                    .RadiancePad = vec4(emission, 0.0f),
                                });
                            }
                        }
                    }
                });
        });

    if (emissiveLimitHit && !mWarnedEmissiveLimit) {
        LOG_WARNING("RayTracing: emissive triangle limit ({}) reached; "
                    "remaining emissive geometry is not sampled by NEE.",
                    kMaxEmissiveTriangles);
        mWarnedEmissiveLimit = true;
    }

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