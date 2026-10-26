#pragma once

#include <entt/entt.hpp>
#include <memory>
#include <unordered_map>

#include "Graphics/Lights.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class Scene;
class Entity;
class DescriptorSet;
struct DirectionalLightComponent;
struct PointLightComponent;
struct SpotLightComponent;

class LightManager {
public:
    LightManager();

    void ChangeScene(const std::shared_ptr<Scene> &scene);
    void
    BindToDescriptorSet(const std::shared_ptr<DescriptorSet> &descriptorSet,
                        u32 frameIndex,
                        const std::string &directionalLightBinding,
                        const std::string &pointLightBinding,
                        const std::string &spotLightBinding);

    u32 GetDirectionalLightCount() const;
    u32 GetPointLightCount() const;
    u32 GetSpotLightCount() const;

    /**
     * @brief Bumped whenever ChangeScene recreates the light buffers.
     *
     * Lets consumers that bound the buffers once know when the bound
     * descriptors have gone stale.
     * TODO: Directly use the event
     */
    u32 GetGeneration() const { return mGeneration; }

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

private:
    void OnDirectionalLightCreated(Entity entity);
    void OnPointLightCreated(Entity entity);
    void OnSpotLightCreated(Entity entity);

    void OnDirectionalLightRemoved(Entity entity);
    void OnPointLightRemoved(Entity entity);
    void OnSpotLightRemoved(Entity entity);

    void OnTransformModified(Entity entity);
    void OnDirectionalLightModified(Entity entity);
    void OnPointLightModified(Entity entity);
    void OnSpotLightModified(Entity entity);

    std::unordered_map<u32, entt::entity> mDirectionalLightEntities;
    std::unordered_map<u32, entt::entity> mPointLightEntities;
    std::unordered_map<u32, entt::entity> mSpotLightEntities;

    Scene *mScene{nullptr};

    std::unique_ptr<StorageBuffer<DirectionalLight>> mDirectionalLights;
    std::unique_ptr<StorageBuffer<PointLight>> mPointLights;
    std::unique_ptr<StorageBuffer<SpotLight>> mSpotLights;
    u32 mGeneration{0};
};
} // namespace SnowEngine