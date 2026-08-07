#pragma once

#include <entt/entt.hpp>

namespace SnowEngine {
class Entity {
public:
    template <typename TComponent, typename... TArgs>
    TComponent &AddComponent(TArgs &&...args) {
        return mRegistry.emplace<TComponent>(mHandle,
                                             std::forward<TArgs>(args)...);
    }

    template <typename... TComponent> bool HasComponent() const {
        return mRegistry.all_of<TComponent...>(mHandle);
    }

    template <typename TComponent> TComponent &GetComponent() const {
        return mRegistry.get<TComponent>(mHandle);
    }

    template <typename... TComponent>
    void GetComponents(TComponent &...components) const {
        mRegistry.get<TComponent...>(mHandle, components...);
    }

    template <typename... TComponent> void RemoveComponent() {
        mRegistry.remove<TComponent...>(mHandle);
    }

    template <typename... TComponent>
    void RemoveComponent(TComponent &...components) {
        mRegistry.remove<TComponent...>(mHandle);
    }

    bool operator==(const Entity &other) const {
        return mHandle == other.mHandle && &mRegistry == &other.mRegistry;
    }

private:
    Entity(entt::entity handle, entt::registry &registry)
        : mHandle(handle), mRegistry(registry) {}

    entt::entity mHandle{entt::null};
    entt::registry &mRegistry;

    friend class Scene;
};
} // namespace SnowEngine