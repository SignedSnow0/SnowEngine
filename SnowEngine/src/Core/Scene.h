#pragma once

#include <entt/entt.hpp>
#include <functional>
#include <memory>
#include <unordered_map>

#include "Core/Entity.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Scene {
public:
    Scene() = default;
    ~Scene() = default;

    /** Creates an entity with an auto-generated 64-bit UUIDComponent. */
    Entity CreateEntity();

    /** Creates an entity with a specific UUID (used when deserializing or
     *  cloning a scene). Generates a fresh UUID if `uuid == 0`. */
    Entity CreateEntityWithUUID(u64 uuid);

    /** Destroys `entity`, unlinking it from any parent/siblings and optionally
     *  destroying its child hierarchy. */
    void RemoveEntity(Entity entity, b8 destroyChildren = true);

    /** Looks up a live entity by its 64-bit UUID, returning entt::null if
     *  not found. */
    entt::entity FindEntityByUUID(u64 uuid) const;

    /** Reparents `child` under `parent`, rejecting cycles and updating the
     *  intrusive RelationshipComponent linked lists. Passing entt::null as
     *  parent unparents `child`. */
    b8 SetParent(Entity child, Entity parent);
    void Unparent(Entity child);
    b8 IsAncestorOf(entt::entity candidateAncestor, entt::entity node) const;

    /** Deep-copies all entities, UUIDs, parent-child relationships, transforms,
     *  models, and lights into an independent Scene (used for Edit <-> Play
     *  mode snapshots). */
    std::shared_ptr<Scene> Clone() const;

    Entity GetEntity(entt::entity handle) { return Entity(handle, mRegistry); }
    bool IsValid(entt::entity handle) const { return mRegistry.valid(handle); }

    entt::registry &GetRegistry() { return mRegistry; }
    const entt::registry &GetRegistry() const { return mRegistry; }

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
    static u64 GenerateUUID();

    template <typename TReceiver, auto Candidate>
    static void GlobalAdapter(TReceiver *receiver, entt::registry &registry,
                              entt::entity handle) {
        Entity entity(handle, registry);
        std::invoke(Candidate, receiver, entity);
    }

    void UnlinkFromParent(entt::entity childHandle);

    entt::registry mRegistry;
    std::unordered_map<u64, entt::entity> mUuidMap;
};
} // namespace SnowEngine
