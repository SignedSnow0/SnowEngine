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

    template <typename... TComponent, typename Func> void ForEach(Func func) {
        mRegistry.view<TComponent...>().each(
            [&](const auto entityHandle, TComponent &...components) {
                Entity entity(entityHandle, mRegistry);
                func(entity, components...);
            });
    }

    template <typename TComponent, auto Candidate> void GlobalOnCreate() {
        mRegistry.on_construct<TComponent>()
            .template connect<&Scene::GlobalAdapter<Candidate>>();
    }

    template <typename TComponent, auto Candidate> void GlobalOnUpdate() {
        mRegistry.on_update<TComponent>()
            .template connect<&Scene::GlobalAdapter<Candidate>>();
    }

    template <typename TComponent, auto Candidate> void GlobalOnRemove() {
        mRegistry.on_destroy<TComponent>()
            .template connect<&Scene::GlobalAdapter<Candidate>>();
    }

private:
    template <auto Candidate>
    static void GlobalAdapter(entt::registry &registry, entt::entity handle) {
        Entity entity(handle, registry);
        std::invoke(Candidate, entity);
    }

    entt::registry mRegistry;
};
} // namespace SnowEngine