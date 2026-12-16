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

    template <typename TComponent, typename F>
    TComponent &ModifyComponent(F &&func) {
        return mRegistry.patch<TComponent>(mHandle, std::forward<F>(func));
    }

    template <typename TComponent> void NotifyComponentModified() {
        mRegistry.patch<TComponent>(mHandle);
    }

    template <typename TComponent> void ModifyComponent() {
        mRegistry.patch<TComponent>(mHandle);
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

    entt::entity GetHandle() const { return mHandle; }

    template <typename TComponent, typename F> void OnCreate(F &&callback) {
        mRegistry.on_construct<TComponent>().connect(
            [targetHandle = mHandle, &reg = mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    template <typename TComponent, typename F> void OnUpdate(F &&callback) {
        mRegistry.on_update<TComponent>().connect(
            [targetHandle = mHandle, &reg = mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    template <typename TComponent, typename F> void OnRemove(F &&callback) {
        mRegistry.on_destroy<TComponent>().connect(
            [targetHandle = mHandle, &reg = mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    bool operator==(const Entity &other) const {
        return mHandle == other.mHandle && &mRegistry == &other.mRegistry;
    }

private:
    Entity(entt::entity handle, entt::registry &registry)
        : mHandle(handle), mRegistry(registry) {}

    template <typename F>
    static void EntityAdapter(entt::entity targetHandle,
                              entt::registry &registry,
                              entt::entity currentHandle, F &callback) {
        if (targetHandle == currentHandle) {
            Entity entity(currentHandle, registry);
            callback(entity);
        }
    }

    entt::entity mHandle{entt::null};
    entt::registry &mRegistry;

    friend class Scene;
};
} // namespace SnowEngine