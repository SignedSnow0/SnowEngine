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
    mDirectionalLights = std::unique_ptr<StorageBuffer<DirectionalLight>>(
        StorageBuffer<DirectionalLight>::Create(1024));
    mPointLights = std::unique_ptr<StorageBuffer<PointLight>>(
        StorageBuffer<PointLight>::Create(1024));
    mSpotLights = std::unique_ptr<StorageBuffer<SpotLight>>(
        StorageBuffer<SpotLight>::Create(1024));

    scene->GlobalOnUpdate<DirectionalLightComponent,
                          &LightManager::OnDirectionalLightModified>(this);
    scene->GlobalOnUpdate<PointLightComponent,
                          &LightManager::OnPointLightModified>(this);
    scene->GlobalOnUpdate<SpotLightComponent,
                          &LightManager::OnSpotLightModified>(this);

    scene->GlobalOnRemove<DirectionalLightComponent,
                          &LightManager::OnDirectionalLightRemoved>(this);
    scene->GlobalOnRemove<PointLightComponent,
                          &LightManager::OnPointLightRemoved>(this);
    scene
        ->GlobalOnRemove<SpotLightComponent, &LightManager::OnSpotLightRemoved>(
            this);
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
    mDirectionalLights->Remove(lightComponent.Index);
}

void LightManager::RemovePointLight(const PointLightComponent &lightComponent) {
    mPointLights->Remove(lightComponent.Index);
}

void LightManager::RemoveSpotLight(const SpotLightComponent &lightComponent) {
    mSpotLights->Remove(lightComponent.Index);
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