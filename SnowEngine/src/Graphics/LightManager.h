#pragma once

#include <entt/entt.hpp>
#include <memory>
#include <unordered_map>
#include <vector>

#include "Graphics/Lights.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine {
class Scene;
class Entity;
class DescriptorSet;
struct DirectionalLightComponent;
struct PointLightComponent;
struct SpotLightComponent;

class LightManager {
public:
    static constexpr u32 InitialLightCapacity = 256;
    static constexpr u64 LightPoolBlockSize = 2ull * 1024 * 1024;

    LightManager();
    ~LightManager();

    void ChangeScene(const std::shared_ptr<Scene> &scene);

    /** Synchronizes light world positions & directions from precomputed
     *  WorldTransformComponent versions (replacing EnTT on_update hooks so
     *  parented lights automatically inherit ancestor transforms). */
    void SyncWorldTransforms(Scene &scene);

    /** Uploads pending light changes into `frameIndex`'s per-frame GPU
     *  buffers (resizing that slot's buffers if needed without stalling
     *  in-flight frames). Must be called after `frameIndex`'s fence finishes. */
    void SyncFrame(u32 frameIndex);

    void
    BindToDescriptorSet(const std::shared_ptr<DescriptorSet> &descriptorSet,
                        u32 frameIndex,
                        const std::string &directionalLightBinding,
                        const std::string &pointLightBinding,
                        const std::string &spotLightBinding);

    u32 GetDirectionalLightCount() const {
        return static_cast<u32>(mDirectionalLightData.size());
    }
    u32 GetPointLightCount() const {
        return static_cast<u32>(mPointLightData.size());
    }
    u32 GetSpotLightCount() const {
        return static_cast<u32>(mSpotLightData.size());
    }

    /** Per-frame generation bumped whenever `frameIndex`'s light buffers are
     *  created or reallocated, telling descriptor sets when to rebind. */
    u64 GetGeneration(u32 frameIndex) const;

    DirectionalLightComponent
    AddDirectionalLight(const DirectionalLight &light);
    PointLightComponent AddPointLight(const PointLight &light);
    SpotLightComponent AddSpotLight(const SpotLight &light);

    void UpdateDirectionalLight(const DirectionalLightComponent &light);
    void UpdatePointLight(const PointLightComponent &light);
    void UpdateSpotLight(const SpotLightComponent &light);

    void
    RemoveDirectionalLight(const DirectionalLightComponent &lightComponent);
    void RemovePointLight(const PointLightComponent &lightComponent);
    void RemoveSpotLight(const SpotLightComponent &lightComponent);

    /** Registers an external (non-entity) directional light such as the sky
     *  sun light so swap-with-last removals keep its GPU slot index in sync. */
    void SetExternalDirectionalLight(DirectionalLightComponent *light) {
        mExternalDirectionalLight = light;
    }

private:
    void EnsureFrameBuffers(u32 frameCount);
    void MarkAllFramesDirty();

    void OnDirectionalLightCreated(Entity entity);
    void OnPointLightCreated(Entity entity);
    void OnSpotLightCreated(Entity entity);

    void OnDirectionalLightRemoved(Entity entity);
    void OnPointLightRemoved(Entity entity);
    void OnSpotLightRemoved(Entity entity);

    void OnDirectionalLightModified(Entity entity);
    void OnPointLightModified(Entity entity);
    void OnSpotLightModified(Entity entity);

    std::unordered_map<u32, entt::entity> mDirectionalLightEntities;
    std::unordered_map<u32, entt::entity> mPointLightEntities;
    std::unordered_map<u32, entt::entity> mSpotLightEntities;

    std::weak_ptr<Scene> mScene;

    std::shared_ptr<MemoryPool> mLightPool;
    std::vector<DirectionalLight> mDirectionalLightData;
    std::vector<PointLight> mPointLightData;
    std::vector<SpotLight> mSpotLightData;

    std::vector<std::unique_ptr<StorageBuffer<DirectionalLight>>>
        mDirectionalLights;
    std::vector<std::unique_ptr<StorageBuffer<PointLight>>> mPointLights;
    std::vector<std::unique_ptr<StorageBuffer<SpotLight>>> mSpotLights;
    std::vector<u8> mFrameDirty;
    std::vector<u64> mFrameGenerations;

    DirectionalLightComponent *mExternalDirectionalLight{nullptr};
};
} // namespace SnowEngine
