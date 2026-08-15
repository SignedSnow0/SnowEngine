#pragma once

#include <entt/entt.hpp>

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

private:
    entt::registry mRegistry;
};
} // namespace SnowEngine