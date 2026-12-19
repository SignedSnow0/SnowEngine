#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/Entity.hpp"
#include "Graphics/Lights.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine {
class Scene;
class DescriptorSet;
struct DirectionalLightComponent;
struct PointLightComponent;
struct SpotLightComponent;

/**
 * @brief Owns the per-scene light data, keeps GPU light buffers in sync, and
 * tracks light entities through their components.
 */
class LightManager {
public:
    /// Initial number of light slots per light type.
    static constexpr u32 InitialLightCapacity = 256;
    /// Size of each light buffer pool block in bytes.
    static constexpr u64 LightPoolBlockSize = 2ull * 1024 * 1024;

    /** @brief Creates an empty light manager with no scene attached. */
    LightManager();
    /** @brief Releases lights and GPU light resources. */
    ~LightManager();

    /**
     * @brief Switches the manager to a new scene and registers its light
     * component callbacks.
     *
     * @param scene The new active scene.
     */
    void ChangeScene(const std::shared_ptr<Scene> &scene);

    /** Synchronizes light world positions & directions from precomputed
     *  WorldTransformComponent versions (replacing EnTT on_update hooks so
     *  parented lights automatically inherit ancestor transforms). */
    void SyncWorldTransforms(Scene &scene);

    /**
     * Uploads pending light changes into `frameIndex`'s per-frame GPU
     * buffers (resizing that slot's buffers if needed without stalling
     * in-flight frames). Must be called after `frameIndex`'s fence finishes.
     */
    void SyncFrame(u32 frameIndex);

    /**
     * @brief Binds the light storage buffers to a descriptor set.
     *
     * @param descriptorSet The descriptor set to bind the buffers to.
     * @param frameIndex The frame-in-flight index.
     * @param directionalLightBinding The binding name for directional lights.
     * @param pointLightBinding The binding name for point lights.
     * @param spotLightBinding The binding name for spot lights.
     */
    void
    BindToDescriptorSet(const std::shared_ptr<DescriptorSet> &descriptorSet,
                        u32 frameIndex,
                        const std::string &directionalLightBinding,
                        const std::string &pointLightBinding,
                        const std::string &spotLightBinding);

    /**
     * @brief Gets the number of active directional lights.
     *
     * @return u32 The directional light count.
     */
    u32 GetDirectionalLightCount() const {
        return static_cast<u32>(mDirectionalLightData.size());
    }
    /**
     * @brief Gets the number of active point lights.
     *
     * @return u32 The point light count.
     */
    u32 GetPointLightCount() const {
        return static_cast<u32>(mPointLightData.size());
    }
    /**
     * @brief Gets the number of active spot lights.
     *
     * @return u32 The spot light count.
     */
    u32 GetSpotLightCount() const {
        return static_cast<u32>(mSpotLightData.size());
    }

    /** Per-frame generation bumped whenever `frameIndex`'s light buffers are
     *  created or reallocated, telling descriptor sets when to rebind. */
    u64 GetGeneration(u32 frameIndex) const;

    /**
     * @brief Adds a directional light.
     *
     * @param light The light parameters.
     * @return DirectionalLightComponent The component referencing the new
     * light.
     */
    DirectionalLightComponent
    AddDirectionalLight(const DirectionalLight &light);
    /**
     * @brief Adds a point light.
     *
     * @param light The light parameters.
     * @return PointLightComponent The component referencing the new light.
     */
    PointLightComponent AddPointLight(const PointLight &light);
    /**
     * @brief Adds a spot light.
     *
     * @param light The light parameters.
     * @return SpotLightComponent The component referencing the new light.
     */
    SpotLightComponent AddSpotLight(const SpotLight &light);

    /**
     * @brief Updates the GPU data of a directional light.
     *
     * @param light The updated light component.
     */
    void UpdateDirectionalLight(const DirectionalLightComponent &light);
    /**
     * @brief Updates the GPU data of a point light.
     *
     * @param light The updated light component.
     */
    void UpdatePointLight(const PointLightComponent &light);
    /**
     * @brief Updates the GPU data of a spot light.
     *
     * @param light The updated light component.
     */
    void UpdateSpotLight(const SpotLightComponent &light);

    /**
     * @brief Removes a directional light.
     *
     * @param lightComponent The light component to remove.
     */
    void
    RemoveDirectionalLight(const DirectionalLightComponent &lightComponent);
    /**
     * @brief Removes a point light.
     *
     * @param lightComponent The light component to remove.
     */
    void RemovePointLight(const PointLightComponent &lightComponent);
    /**
     * @brief Removes a spot light.
     *
     * @param lightComponent The light component to remove.
     */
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

    std::unordered_map<u32, Entity> mDirectionalLightEntities;
    std::unordered_map<u32, Entity> mPointLightEntities;
    std::unordered_map<u32, Entity> mSpotLightEntities;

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
