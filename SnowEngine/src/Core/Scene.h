#pragma once

#include <entt/entt.hpp>
#include <functional>

#include "Core/Entity.hpp"

namespace SnowEngine {
class Scene {
public:
    Scene() = default;
    ~Scene() = default;

    Entity CreateEntity();
    void RemoveEntity(Entity entity);

    Entity GetEntity(entt::entity handle) { return Entity(handle, mRegistry); }
    bool IsValid(entt::entity handle) const { return mRegistry.valid(handle); }

    template <typename... TComponent, typename Func> void ForEach(Func func) {
        mRegistry.view<TComponent...>().each(
            [&](const auto entityHandle, TComponent &...components) {
                Entity entity(entityHandle, mRegistry);
                func(entity, components...);
            });
    }

    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnCreate(TReceiver *receiver) {
        mRegistry.on_construct<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnUpdate(TReceiver *receiver) {
        mRegistry.on_update<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnRemove(TReceiver *receiver) {
        mRegistry.on_destroy<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    template <typename TComponent, typename TReceiver>
    void GlobalDisconnect(TReceiver *receiver) {
        mRegistry.on_construct<TComponent>().disconnect(receiver);
        mRegistry.on_update<TComponent>().disconnect(receiver);
        mRegistry.on_destroy<TComponent>().disconnect(receiver);
    }

private:
    template <typename TReceiver, auto Candidate>
    static void GlobalAdapter(TReceiver *receiver, entt::registry &registry,
                              entt::entity handle) {
        Entity entity(handle, registry);
        std::invoke(Candidate, receiver, entity);
    }

    entt::registry mRegistry;
};
} // namespace SnowEngine