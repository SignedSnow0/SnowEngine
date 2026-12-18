#include "LightManager.h"

#include <algorithm>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Core/Scene.h"
#include "Graphics/Renderer/DescriptorSet.h"

namespace SnowEngine {
LightManager::LightManager() = default;

LightManager::~LightManager() {
    if (auto prevScene = mScene.lock()) {
        prevScene->GlobalDisconnect<DirectionalLightComponent>(this);
        prevScene->GlobalDisconnect<PointLightComponent>(this);
        prevScene->GlobalDisconnect<SpotLightComponent>(this);
    }
}

void LightManager::EnsureFrameBuffers(u32 frameCount) {
    if (frameCount == 0) {
        frameCount = 1;
    }

    if (!mLightPool) {
        mLightPool = MemoryPool::CreateDynamic(LightPoolBlockSize);
    }

    if (mDirectionalLights.size() < frameCount) {
        const u32 oldSize = static_cast<u32>(mDirectionalLights.size());
        mDirectionalLights.resize(frameCount);
        mPointLights.resize(frameCount);
        mSpotLights.resize(frameCount);
        mFrameDirty.resize(frameCount, 1);
        mFrameGenerations.resize(frameCount, 0);

        u32 dirCap = InitialLightCapacity;
        while (dirCap < mDirectionalLightData.size()) {
            dirCap *= 2;
        }
        u32 pointCap = InitialLightCapacity;
        while (pointCap < mPointLightData.size()) {
            pointCap *= 2;
        }
        u32 spotCap = InitialLightCapacity;
        while (spotCap < mSpotLightData.size()) {
            spotCap *= 2;
        }

        for (u32 i = oldSize; i < frameCount; ++i) {
            mDirectionalLights[i] =
                std::unique_ptr<StorageBuffer<DirectionalLight>>(
                    StorageBuffer<DirectionalLight>::Create(
                        dirCap, mLightPool.get(),
                        "DirectionalLights_" + std::to_string(i)));
            mPointLights[i] = std::unique_ptr<StorageBuffer<PointLight>>(
                StorageBuffer<PointLight>::Create(
                    pointCap, mLightPool.get(),
                    "PointLights_" + std::to_string(i)));
            mSpotLights[i] = std::unique_ptr<StorageBuffer<SpotLight>>(
                StorageBuffer<SpotLight>::Create(
                    spotCap, mLightPool.get(),
                    "SpotLights_" + std::to_string(i)));
            mFrameGenerations[i] = 1;
            mFrameDirty[i] = 1;
        }
    }
}

void LightManager::MarkAllFramesDirty() {
    for (u8 &dirty : mFrameDirty) {
        dirty = 1;
    }
}

u64 LightManager::GetGeneration(u32 frameIndex) const {
    if (mFrameGenerations.empty()) {
        return 0;
    }
    return mFrameGenerations[frameIndex % mFrameGenerations.size()];
}

void LightManager::SyncFrame(u32 frameIndex) {
    u32 imageCount = Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureFrameBuffers(imageCount);
    if (frameIndex >= mDirectionalLights.size()) {
        return;
    }

    b8 reallocated = false;

    if (mDirectionalLightData.size() >
        mDirectionalLights[frameIndex]->GetCapacity()) {
        u32 newCap = std::max(mDirectionalLights[frameIndex]->GetCapacity(),
                              InitialLightCapacity);
        while (newCap < mDirectionalLightData.size()) {
            newCap *= 2;
        }
        mDirectionalLights[frameIndex] =
            std::unique_ptr<StorageBuffer<DirectionalLight>>(
                StorageBuffer<DirectionalLight>::Create(
                    newCap, mLightPool.get(),
                    "DirectionalLights_" + std::to_string(frameIndex)));
        reallocated = true;
    }

    if (mPointLightData.size() > mPointLights[frameIndex]->GetCapacity()) {
        u32 newCap = std::max(mPointLights[frameIndex]->GetCapacity(),
                              InitialLightCapacity);
        while (newCap < mPointLightData.size()) {
            newCap *= 2;
        }
        mPointLights[frameIndex] = std::unique_ptr<StorageBuffer<PointLight>>(
            StorageBuffer<PointLight>::Create(
                newCap, mLightPool.get(),
                "PointLights_" + std::to_string(frameIndex)));
        reallocated = true;
    }

    if (mSpotLightData.size() > mSpotLights[frameIndex]->GetCapacity()) {
        u32 newCap = std::max(mSpotLights[frameIndex]->GetCapacity(),
                              InitialLightCapacity);
        while (newCap < mSpotLightData.size()) {
            newCap *= 2;
        }
        mSpotLights[frameIndex] = std::unique_ptr<StorageBuffer<SpotLight>>(
            StorageBuffer<SpotLight>::Create(
                newCap, mLightPool.get(),
                "SpotLights_" + std::to_string(frameIndex)));
        reallocated = true;
    }

    if (reallocated) {
        mFrameGenerations[frameIndex]++;
        mFrameDirty[frameIndex] = 1;
    }

    if (mFrameDirty[frameIndex]) {
        if (!mDirectionalLightData.empty()) {
            mDirectionalLights[frameIndex]->Update(
                mDirectionalLightData.data(), 0,
                static_cast<u32>(mDirectionalLightData.size()));
        }
        if (!mPointLightData.empty()) {
            mPointLights[frameIndex]->Update(
                mPointLightData.data(), 0,
                static_cast<u32>(mPointLightData.size()));
        }
        if (!mSpotLightData.empty()) {
            mSpotLights[frameIndex]->Update(
                mSpotLightData.data(), 0,
                static_cast<u32>(mSpotLightData.size()));
        }
        mFrameDirty[frameIndex] = 0;
    }
}

void LightManager::ChangeScene(const std::shared_ptr<Scene> &scene) {
    if (auto prevScene = mScene.lock()) {
        prevScene->GlobalDisconnect<DirectionalLightComponent>(this);
        prevScene->GlobalDisconnect<PointLightComponent>(this);
        prevScene->GlobalDisconnect<SpotLightComponent>(this);
    }

    mScene = scene;

    mDirectionalLightEntities.clear();
    mPointLightEntities.clear();
    mSpotLightEntities.clear();

    mDirectionalLightData.clear();
    mPointLightData.clear();
    mSpotLightData.clear();
    MarkAllFramesDirty();

    if (!scene) {
        return;
    }

    scene->GlobalDisconnect<DirectionalLightComponent>(this);
    scene->GlobalDisconnect<PointLightComponent>(this);
    scene->GlobalDisconnect<SpotLightComponent>(this);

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

    scene->ForEach<DirectionalLightComponent>(
        [this](Entity entity, DirectionalLightComponent &lightComponent) {
            lightComponent.Index =
                static_cast<u32>(mDirectionalLightData.size());
            mDirectionalLightData.push_back(lightComponent.Light);
            mDirectionalLightEntities[lightComponent.Index] =
                entity.GetHandle();
        });
    scene->ForEach<PointLightComponent>(
        [this](Entity entity, PointLightComponent &lightComponent) {
            lightComponent.Index = static_cast<u32>(mPointLightData.size());
            mPointLightData.push_back(lightComponent.Light);
            mPointLightEntities[lightComponent.Index] = entity.GetHandle();
        });
    scene->ForEach<SpotLightComponent>(
        [this](Entity entity, SpotLightComponent &lightComponent) {
            lightComponent.Index = static_cast<u32>(mSpotLightData.size());
            mSpotLightData.push_back(lightComponent.Light);
            mSpotLightEntities[lightComponent.Index] = entity.GetHandle();
        });

    MarkAllFramesDirty();
}

void LightManager::BindToDescriptorSet(
    const std::shared_ptr<DescriptorSet> &descriptorSet, u32 frameIndex,
    const std::string &directionalLightBinding,
    const std::string &pointLightBinding, const std::string &spotLightBinding) {
    u32 imageCount = Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureFrameBuffers(imageCount);
    const u32 slot = frameIndex % static_cast<u32>(mDirectionalLights.size());

    if (!directionalLightBinding.empty() &&
        descriptorSet->HasBinding(directionalLightBinding)) {
        descriptorSet->BindStorageBuffer(directionalLightBinding,
                                         mDirectionalLights[slot].get(),
                                         frameIndex);
    }
    if (!pointLightBinding.empty() &&
        descriptorSet->HasBinding(pointLightBinding)) {
        descriptorSet->BindStorageBuffer(pointLightBinding,
                                         mPointLights[slot].get(), frameIndex);
    }
    if (!spotLightBinding.empty() &&
        descriptorSet->HasBinding(spotLightBinding)) {
        descriptorSet->BindStorageBuffer(spotLightBinding,
                                         mSpotLights[slot].get(), frameIndex);
    }
}

DirectionalLightComponent
LightManager::AddDirectionalLight(const DirectionalLight &light) {
    DirectionalLightComponent lightComponent{
        static_cast<u32>(mDirectionalLightData.size())};
    lightComponent.Light = light;

    mDirectionalLightData.push_back(light);
    MarkAllFramesDirty();

    return lightComponent;
}

PointLightComponent LightManager::AddPointLight(const PointLight &light) {
    PointLightComponent lightComponent{static_cast<u32>(mPointLightData.size())};
    lightComponent.Light = light;

    mPointLightData.push_back(light);
    MarkAllFramesDirty();

    return lightComponent;
}

SpotLightComponent LightManager::AddSpotLight(const SpotLight &light) {
    SpotLightComponent lightComponent{static_cast<u32>(mSpotLightData.size())};
    lightComponent.Light = light;

    mSpotLightData.push_back(light);
    MarkAllFramesDirty();

    return lightComponent;
}

void LightManager::UpdateDirectionalLight(
    const DirectionalLightComponent &light) {
    if (light.Index >= mDirectionalLightData.size()) {
        return;
    }
    mDirectionalLightData[light.Index] = light.Light;
    MarkAllFramesDirty();
}

void LightManager::UpdatePointLight(const PointLightComponent &light) {
    if (light.Index >= mPointLightData.size()) {
        return;
    }
    mPointLightData[light.Index] = light.Light;
    MarkAllFramesDirty();
}

void LightManager::UpdateSpotLight(const SpotLightComponent &light) {
    if (light.Index >= mSpotLightData.size()) {
        return;
    }
    mSpotLightData[light.Index] = light.Light;
    MarkAllFramesDirty();
}

void LightManager::RemoveDirectionalLight(
    const DirectionalLightComponent &lightComponent) {
    const u32 count = static_cast<u32>(mDirectionalLightData.size());
    const u32 removedIndex = lightComponent.Index;
    if (count == 0 || removedIndex >= count) {
        return;
    }
    const u32 lastIndex = count - 1;

    if (removedIndex != lastIndex) {
        mDirectionalLightData[removedIndex] = mDirectionalLightData[lastIndex];
    }
    mDirectionalLightData.pop_back();
    MarkAllFramesDirty();

    if (removedIndex == lastIndex) {
        mDirectionalLightEntities.erase(removedIndex);
        if (mExternalDirectionalLight &&
            mExternalDirectionalLight->Index == removedIndex) {
            mExternalDirectionalLight->Index = static_cast<u32>(-1);
        }
        return;
    }

    auto it = mDirectionalLightEntities.find(lastIndex);
    if (it != mDirectionalLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mDirectionalLightEntities.erase(it);
        mDirectionalLightEntities[removedIndex] = movedHandle;

        if (auto scene = mScene.lock(); scene && scene->IsValid(movedHandle)) {
            Entity movedEntity = scene->GetEntity(movedHandle);
            movedEntity.GetComponent<DirectionalLightComponent>().Index =
                removedIndex;
        }
    } else if (mExternalDirectionalLight &&
               mExternalDirectionalLight->Index == lastIndex) {
        mExternalDirectionalLight->Index = removedIndex;
    }
}

void LightManager::RemovePointLight(const PointLightComponent &lightComponent) {
    const u32 count = static_cast<u32>(mPointLightData.size());
    const u32 removedIndex = lightComponent.Index;
    if (count == 0 || removedIndex >= count) {
        return;
    }
    const u32 lastIndex = count - 1;

    if (removedIndex != lastIndex) {
        mPointLightData[removedIndex] = mPointLightData[lastIndex];
    }
    mPointLightData.pop_back();
    MarkAllFramesDirty();

    if (removedIndex == lastIndex) {
        mPointLightEntities.erase(removedIndex);
        return;
    }

    auto it = mPointLightEntities.find(lastIndex);
    if (it != mPointLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mPointLightEntities.erase(it);
        mPointLightEntities[removedIndex] = movedHandle;

        if (auto scene = mScene.lock(); scene && scene->IsValid(movedHandle)) {
            Entity movedEntity = scene->GetEntity(movedHandle);
            movedEntity.GetComponent<PointLightComponent>().Index =
                removedIndex;
        }
    }
}

void LightManager::RemoveSpotLight(const SpotLightComponent &lightComponent) {
    const u32 count = static_cast<u32>(mSpotLightData.size());
    const u32 removedIndex = lightComponent.Index;
    if (count == 0 || removedIndex >= count) {
        return;
    }
    const u32 lastIndex = count - 1;

    if (removedIndex != lastIndex) {
        mSpotLightData[removedIndex] = mSpotLightData[lastIndex];
    }
    mSpotLightData.pop_back();
    MarkAllFramesDirty();

    if (removedIndex == lastIndex) {
        mSpotLightEntities.erase(removedIndex);
        return;
    }

    auto it = mSpotLightEntities.find(lastIndex);
    if (it != mSpotLightEntities.end()) {
        entt::entity movedHandle = it->second;
        mSpotLightEntities.erase(it);
        mSpotLightEntities[removedIndex] = movedHandle;

        if (auto scene = mScene.lock(); scene && scene->IsValid(movedHandle)) {
            Entity movedEntity = scene->GetEntity(movedHandle);
            movedEntity.GetComponent<SpotLightComponent>().Index = removedIndex;
        }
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

void LightManager::SyncWorldTransforms(Scene &scene) {
    scene.ForEach<WorldTransformComponent, DirectionalLightComponent>(
        [this](Entity entity, const WorldTransformComponent &wtf,
               DirectionalLightComponent &lightComp) {
            (void)entity;
            if (lightComp.SyncedTransformVersion == wtf.Version) {
                return;
            }
            lightComp.SyncedTransformVersion = wtf.Version;
            lightComp.Light.Direction = wtf.WorldForward();
            UpdateDirectionalLight(lightComp);
        });

    scene.ForEach<WorldTransformComponent, PointLightComponent>(
        [this](Entity entity, const WorldTransformComponent &wtf,
               PointLightComponent &lightComp) {
            (void)entity;
            if (lightComp.SyncedTransformVersion == wtf.Version) {
                return;
            }
            lightComp.SyncedTransformVersion = wtf.Version;
            lightComp.Light.Position = wtf.WorldPosition();
            UpdatePointLight(lightComp);
        });

    scene.ForEach<WorldTransformComponent, SpotLightComponent>(
        [this](Entity entity, const WorldTransformComponent &wtf,
               SpotLightComponent &lightComp) {
            (void)entity;
            if (lightComp.SyncedTransformVersion == wtf.Version) {
                return;
            }
            lightComp.SyncedTransformVersion = wtf.Version;
            lightComp.Light.Position = wtf.WorldPosition();
            lightComp.Light.Direction = wtf.WorldForward();
            UpdateSpotLight(lightComp);
        });
}

void LightManager::OnDirectionalLightModified(Entity entity) {
    DirectionalLightComponent &lightComponent =
        entity.GetComponent<DirectionalLightComponent>();

    UpdateDirectionalLight(lightComponent);
}

void LightManager::OnPointLightModified(Entity entity) {
    PointLightComponent &lightComponent =
        entity.GetComponent<PointLightComponent>();

    UpdatePointLight(lightComponent);
}

void LightManager::OnSpotLightModified(Entity entity) {
    SpotLightComponent &lightComponent =
        entity.GetComponent<SpotLightComponent>();

    UpdateSpotLight(lightComponent);
}
} // namespace SnowEngine
