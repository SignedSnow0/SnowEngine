#include "Graphics/RayTracing.h"

#include <algorithm>
#include <unordered_map>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Logger.h"
#include "Core/Scene.h"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
void RayTracing::OnSceneChanged(const std::shared_ptr<Scene> &scene) {
    Application::Get()->WaitGpuIdle();

    mScene = scene;

    mTopLevelAccelerationStructure.reset();
    mBottomLevelAccelerationStructures.clear();
    mInstances.clear();
}

void RayTracing::Update() {
    if (!mScene) {
        return;
    }

    u32 instanceCount = mTopLevelAccelerationStructure ? mInstances.size() : 0;

    mInstances.clear();
    mScene->ForEach<TransformComponent,
                    ModelComponent>([&](Entity entity,
                                        const TransformComponent &transform,
                                        const ModelComponent &model) {
        if (!model.Model.IsValid()) {
            return;
        }
        if (entity.HasComponent<TagComponent>() &&
            !entity.GetComponent<TagComponent>().Visible) {
            return;
        }
        mat4 parentTransform = transform.Model();
        auto instances = ModelVisitor::TraverseModel<
            AccelerationStructureInstance>(
            model.Model,
            [&, this](const Asset<Model> &m)
                -> std::vector<AccelerationStructureInstance> {
                std::vector<AccelerationStructureInstance> instances;
                const auto &meshes = m->Meshes();
                const auto &materials = m->Materials();
                const u32 count =
                    static_cast<u32>(std::min(meshes.size(), materials.size()));
                for (u32 i = 0; i < count; ++i) {
                    const auto &mesh = meshes[i];
                    const auto &material = materials[i];
                    if (!mBottomLevelAccelerationStructures.contains(mesh)) {
                        mBottomLevelAccelerationStructures[mesh] =
                            std::unique_ptr<BottomLevelAccelerationStructure>(
                                BottomLevelAccelerationStructure::Create(
                                    mesh->GetVertexBuffer().get(),
                                    mesh->GetIndexBuffer().get()));
                    }

                    instances.push_back(AccelerationStructureInstance{
                        .Transform = parentTransform,
                        .Blas = mBottomLevelAccelerationStructures[mesh].get(),
                        .InstanceCustomIndex = material->GetMaterialIndex(),
                    });
                }
                return instances;
            });

        mInstances.insert(mInstances.end(), instances.begin(), instances.end());
    });

    if (mInstances.empty()) {
        if (mTopLevelAccelerationStructure) {
            if (Application::Get()) {
                Application::Get()->WaitGpuIdle();
            }
            mTopLevelAccelerationStructure.reset();
        }
        return;
    }

    if (instanceCount != mInstances.size()) {
        if (mTopLevelAccelerationStructure && Application::Get()) {
            Application::Get()->WaitGpuIdle();
        }

        mTopLevelAccelerationStructure =
            std::unique_ptr<TopLevelAccelerationStructure>(
                TopLevelAccelerationStructure::Create(
                    static_cast<u32>(mInstances.size())));
    }

    // TODO: Update only if transforms has actually changed, not every frame
    mTopLevelAccelerationStructure->UpdateInstances(
        mInstances.data(), static_cast<u32>(mInstances.size()));
}
} // namespace SnowEngine