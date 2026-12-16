#include "LightManager.h"

#include "Core/Application.h"
#include "Core/Components.h"
#include "Core/Scene.h"
#include "Graphics/Renderer/DescriptorSet.h"

namespace SnowEngine {
LightManager::LightManager()
    : mDirectionalLights(StorageBuffer<DirectionalLight>::Create(1024)),
      mPointLights(StorageBuffer<PointLight>::Create(1024)),
      mSpotLights(StorageBuffer<SpotLight>::Create(1024)) {}

void LightManager::ChangeScene(const std::shared_ptr<Scene> &scene) {
    if (mScene) {
        mScene->GlobalDisconnect<TransformComponent>(this);
        mScene->GlobalDisconnect<DirectionalLightComponent>(this);
        mScene->GlobalDisconnect<PointLightComponent>(this);
        mScene->GlobalDisconnect<SpotLightComponent>(this);
    }

    mScene = scene.get();

    mDirectionalLightEntities.clear();
    mPointLightEntities.clear();
    mSpotLightEntities.clear();

    // Reuse the allocations instead of recreating them: descriptor sets hold
    // references to these buffers, and a scene can change while frames that
    // still use them are in flight. Recreating would destroy VkBuffers that a
    // submitted command buffer may still be reading.
    mDirectionalLights->Clear();
    mPointLights->Clear();
    mSpotLights->Clear();

    mGeneration++;

    if (!scene) {
        return;
    }

    scene->GlobalDisconnect<TransformComponent>(this);
    scene->GlobalDisconnect<DirectionalLightComponent>(this);
    scene->GlobalDisconnect<PointLightComponent>(this);
    scene->GlobalDisconnect<SpotLightComponent>(this);

    scene->GlobalOnUpdate<TransformComponent,
                          &LightManager::OnTransformModified>(this);
    scene->GlobalOnUpdate<DirectionalLightComponent,
                          &LightManager::OnDirectionalLightModified>(this);
    scene->GlobalOnUpdate<PointLightComponent,
                          &LightManager::OnPointLightModified>(this);
    scene->GlobalOnUpdate<SpotLightComponent,
                          &LightManager::OnSpotLightModified>(this);

    scene->GlobalOnCreate<DirectionalLightComponent,
                          &LightManager::OnDirectionalLightCreated>(this);
    scene->GlobalOnCreate<PointLightComponent,
                          &LightManager::OnPointLightCreated>(this);
    scene
        ->GlobalOnCreate<SpotLightComponent, &LightManager::OnSpotLightCreated>(
            this);

    scene->GlobalOnRemove<DirectionalLightComponent,
                          &LightManager::OnDirectionalLightRemoved>(this);
    scene->GlobalOnRemove<PointLightComponent,
                          &LightManager::OnPointLightRemoved>(this);
    scene
        ->GlobalOnRemove<SpotLightComponent, &LightManager::OnSpotLightRemoved>(
            this);

    // Re-register any lights already present in the scene (e.g. when switching
    // between scenes in a multi-scene project).
    scene->ForEach<DirectionalLightComponent>(
        [this](Entity entity, DirectionalLightComponent &lightComponent) {
            lightComponent.Index = mDirectionalLights->GetCount();
            mDirectionalLights->PushBack(&lightComponent.Light);
            mDirectionalLightEntities[lightComponent.Index] =
                entity.GetHandle();
        });
    scene->ForEach<PointLightComponent>(
        [this](Entity entity, PointLightComponent &lightComponent) {
            lightComponent.Index = mPointLights->GetCount();
            mPointLights->PushBack(&lightComponent.Light);
            mPointLightEntities[lightComponent.Index] = entity.GetHandle();
        });
    scene->ForEach<SpotLightComponent>(
        [this](Entity entity, SpotLightComponent &lightComponent) {
            lightComponent.Index = mSpotLights->GetCount();
            mSpotLights->PushBack(&lightComponent.Light);
            mSpotLightEntities[lightComponent.Index] = entity.GetHandle();
        });
}

void LightManager::BindToDescriptorSet(
    const std::shared_ptr<DescriptorSet> &descriptorSet, u32 frameIndex,
    const std::string &directionalLightBinding,
    const std::string &pointLightBinding, const std::string &spotLightBinding) {
    descriptorSet->BindStorageBuffer(directionalLightBinding,
                                     mDirectionalLights.get(), frameIndex);
    descriptorSet->BindStorageBuffer(pointLightBinding, mPointLights.get(),
                                     frameIndex);
    descriptorSet->BindStorageBuffer(spotLightBinding, mSpotLights.get(),
                                     frameIndex);
}

u32 LightManager::GetDirectionalLightCount() const {
    return mDirectionalLights->GetCount();
}

u32 LightManager::GetPointLightCount() const {
    return mPointLights->GetCount();
}

u32 LightManager::GetSpotLightCount() const { return mSpotLights->GetCount(); }

DirectionalLightComponent
LightManager::AddDirectionalLight(const DirectionalLight &light) {
    DirectionalLightComponent lightComponent{mDirectionalLights->GetCount()};
    lightComponent.Light = light;

    mDirectionalLights->PushBack(&light);

    return lightComponent;
};

PointLightComponent LightManager::AddPointLight(const PointLight &light) {
    PointLightComponent lightComponent{mPointLights->GetCount()};
    lightComponent.Light = light;

    mPointLights->PushBack(&light);

    return lightComponent;
}

SpotLightComponent LightManager::AddSpotLight(const SpotLight &light) {
    SpotLightComponent lightComponent{mSpotLights->GetCount()};
    lightComponent.Light = light;

    mSpotLights->PushBack(&light);

    return lightComponent;
}

void LightManager::UpdateDirectionalLight(
    const DirectionalLightComponent &light) {
    mDirectionalLights->Update(&light.Light, light.Index);
}

void LightManager::UpdatePointLight(const PointLightComponent &light) {
    mPointLights->Update(&light.Light, light.Index);
}

void LightManager::UpdateSpotLight(const SpotLightComponent &light) {
    mSpotLights->Update(&light.Light, light.Index);
}

void LightManager::RemoveDirectionalLight(
    const DirectionalLightComponent &lightComponent) {
    u32 removedIndex = lightComponent.Index;
    u32 lastIndex = mDirectionalLights->GetCount() - 1;

    mDirectionalLights->Remove(removedIndex);

    if (removedIndex == lastIndex) {
        mDirectionalLightEntities.erase(removedIndex);
        return;
    }

    auto it = mDirectionalLightEntities.find(lastIndex);
    if (it != mDirectionalLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mDirectionalLightEntities.erase(it);
        mDirectionalLightEntities[removedIndex] = movedHandle;

        Entity movedEntity = mScene->GetEntity(movedHandle);
        movedEntity.GetComponent<DirectionalLightComponent>().Index =
            removedIndex;
    }
}

void LightManager::RemovePointLight(const PointLightComponent &lightComponent) {
    u32 removedIndex = lightComponent.Index;
    u32 lastIndex = mPointLights->GetCount() - 1;

    mPointLights->Remove(removedIndex);

    if (removedIndex == lastIndex) {
        mPointLightEntities.erase(removedIndex);
        return;
    }

    auto it = mPointLightEntities.find(lastIndex);
    if (it != mPointLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mPointLightEntities.erase(it);
        mPointLightEntities[removedIndex] = movedHandle;

        Entity movedEntity = mScene->GetEntity(movedHandle);
        movedEntity.GetComponent<PointLightComponent>().Index = removedIndex;
    }
}

void LightManager::RemoveSpotLight(const SpotLightComponent &lightComponent) {
    u32 removedIndex = lightComponent.Index;
    u32 lastIndex = mSpotLights->GetCount() - 1;

    mSpotLights->Remove(removedIndex);

    if (removedIndex == lastIndex) {
        mSpotLightEntities.erase(removedIndex);
        return;
    }

    auto it = mSpotLightEntities.find(lastIndex);
    if (it != mSpotLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mSpotLightEntities.erase(it);
        mSpotLightEntities[removedIndex] = movedHandle;

        Entity movedEntity = mScene->GetEntity(movedHandle);
        movedEntity.GetComponent<SpotLightComponent>().Index = removedIndex;
    }
}

void LightManager::OnDirectionalLightCreated(Entity entity) {
    DirectionalLightComponent &lightComponent =
        entity.GetComponent<DirectionalLightComponent>();

    mDirectionalLightEntities[lightComponent.Index] = entity.GetHandle();
}

void LightManager::OnPointLightCreated(Entity entity) {
    PointLightComponent &lightComponent =
        entity.GetComponent<PointLightComponent>();

    mPointLightEntities[lightComponent.Index] = entity.GetHandle();
}

void LightManager::OnSpotLightCreated(Entity entity) {
    SpotLightComponent &lightComponent =
        entity.GetComponent<SpotLightComponent>();

    mSpotLightEntities[lightComponent.Index] = entity.GetHandle();
}

void LightManager::OnDirectionalLightRemoved(Entity entity) {
    DirectionalLightComponent &lightComponent =
        entity.GetComponent<DirectionalLightComponent>();

    RemoveDirectionalLight(lightComponent);
}

void LightManager::OnPointLightRemoved(Entity entity) {
    PointLightComponent &lightComponent =
        entity.GetComponent<PointLightComponent>();

    RemovePointLight(lightComponent);
}

void LightManager::OnSpotLightRemoved(Entity entity) {
    SpotLightComponent &lightComponent =
        entity.GetComponent<SpotLightComponent>();

    RemoveSpotLight(lightComponent);
}

void LightManager::OnTransformModified(Entity entity) {
    if (entity.HasComponent<DirectionalLightComponent>()) {
        const auto &transform = entity.GetComponent<TransformComponent>();
        auto &lightComponent = entity.GetComponent<DirectionalLightComponent>();
        lightComponent.Light.Direction = transform.Direction();

        UpdateDirectionalLight(lightComponent);
    } else if (entity.HasComponent<PointLightComponent>()) {
        const auto &transform = entity.GetComponent<TransformComponent>();
        auto &lightComponent = entity.GetComponent<PointLightComponent>();
        lightComponent.Light.Position = transform.Position;

        u32 maxScale = std::max(transform.Scale.x,
                                std::max(transform.Scale.y, transform.Scale.z));
        lightComponent.Light.Radius = maxScale;

        UpdatePointLight(lightComponent);
    } else if (entity.HasComponent<SpotLightComponent>()) {
        const auto &transform = entity.GetComponent<TransformComponent>();
        auto &lightComponent = entity.GetComponent<SpotLightComponent>();
        lightComponent.Light.Position = transform.Position;
        lightComponent.Light.Direction = transform.Direction();

        u32 maxScale = std::max(transform.Scale.x,
                                std::max(transform.Scale.y, transform.Scale.z));
        lightComponent.Light.Radius = maxScale;

        UpdateSpotLight(lightComponent);
    }
}

void LightManager::OnDirectionalLightModified(Entity entity) {
    DirectionalLightComponent &lightComponent =
        entity.GetComponent<DirectionalLightComponent>();

    mDirectionalLights->Update(&lightComponent.Light, lightComponent.Index);
}

void LightManager::OnPointLightModified(Entity entity) {
    PointLightComponent &lightComponent =
        entity.GetComponent<PointLightComponent>();

    mPointLights->Update(&lightComponent.Light, lightComponent.Index);
}

void LightManager::OnSpotLightModified(Entity entity) {
    SpotLightComponent &lightComponent =
        entity.GetComponent<SpotLightComponent>();

    mSpotLights->Update(&lightComponent.Light, lightComponent.Index);
}
} // namespace SnowEngine