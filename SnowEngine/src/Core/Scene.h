#pragma once

#include <entt/entt.hpp>
#include <functional>
#include <memory>
#include <unordered_map>

#include "Core/Entity.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class TransformPropagationSystem;

/**
 * @brief Container of entities and components backed by an EnTT registry.
 *
 * The scene owns all entities, maintains a UUID lookup table for
 * serialization, and exposes helpers for creating, removing, querying, and
 * parenting entities, as well as cloning the whole scene.
 */
class Scene {
public:
    Scene() = default;
    /** @brief Destroys the scene and its entities. */
    ~Scene() = default;

    /**
     * @brief Create a Entity object that represents a new entity in the scene.
     *
     * @return Entity A new Entity object representing the newly created entity.
     */
    Entity CreateEntity();

    /**
     * @brief Create a Entity object that represents a new entity in the scene
     * with a specific UUID.
     *
     * @param uuid The UUID to assign to the new entity. If the UUID is 0 or
     * already exists, a new unique UUID will be generated.
     * @return Entity A new Entity object representing the newly created entity.
     */
    Entity CreateEntityWithUUID(u64 uuid);

    /**
     * @brief Remove an entity from the scene.
     *
     * @param entity The Entity object representing the entity to be removed.
     * @param destroyChildren If true, all child entities of the specified
     * entity will also be removed. If false, child entities will be unlinked
     * from the parent but not destroyed.
     */
    void RemoveEntity(Entity entity, b8 destroyChildren = true);

    /**
     * @brief Find an entity in the scene by its UUID.
     *
     * @param uuid The UUID of the entity to find.
     * @return Entity The Entity object representing the found entity, or an
     * invalid Entity if not found.
     */
    Entity FindEntityByUUID(u64 uuid) const;

    /**
     * @brief Set the parent of a child entity in the scene.
     *
     * @param child The Entity object representing the child entity.
     * @param parent The Entity object representing the parent entity. If the
     * parent is invalid, the child will be unparented.
     * @return true If the parent was successfully set.
     */
    b8 SetParent(Entity child, Entity parent);
    /**
     * @brief Unparent a child entity from its parent in the scene.
     *
     * @param child The Entity object representing the child entity to be
     * unparented.
     */
    void Unparent(Entity child);
    /**
     * @brief Check if a candidate ancestor entity is an ancestor of a given
     * node entity in the scene.
     *
     * @param candidateAncestor The Entity object representing the candidate
     * ancestor entity.
     * @param node The Entity object representing the node entity to check.
     * @return true If the candidate ancestor is indeed an ancestor of the node.
     */
    b8 IsAncestorOf(Entity candidateAncestor, Entity node) const;

    /**
     * @brief Create a deep copy of the scene, including all entities and their
     * components.
     *
     * @return std::shared_ptr<Scene> A shared pointer to the newly cloned
     * scene.
     */
    std::shared_ptr<Scene> Clone() const;

    /**
     * @brief Get an Entity object representing an entity in the scene by its
     * numeric identifier.
     *
     * @param entityId The numeric identifier of the entity.
     * @return Entity An Entity object representing the entity with the given
     * identifier.
     */
    Entity GetEntity(u32 entityId) {
        return Entity(static_cast<entt::entity>(entityId), &mRegistry);
    }

    /**
     * @brief Iterate over all entities in the scene that have the specified
     * components, applying a provided function to each entity and its
     * components.
     *
     * @tparam TComponent The types of the components to filter entities by.
     * @tparam Func The type of the function to apply to each entity and its
     * components.
     * @param func The function to apply to each entity and its components. It
     * should accept an Entity object followed by references to the specified
     * components.
     */
    template <typename... TComponent, typename Func> void ForEach(Func func) {
        mRegistry.view<TComponent...>().each(
            [&](const auto entityHandle, TComponent &...components) {
                Entity entity(entityHandle, &mRegistry);
                func(entity, components...);
            });
    }

    /**
     * @brief Register a global callback function to be called when a component
     * of type TComponent is added, updated, or removed from any entity in the
     * scene.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam Candidate The member function pointer of the receiver class to
     * call when the event occurs. It should have the signature:
     * void (ReceiverClass::*)(Entity)
     * @tparam TReceiver The type of the receiver class that will handle the
     * event.
     * @param receiver A pointer to the instance of the receiver class that will
     * handle the event.
     */
    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnCreate(TReceiver *receiver) {
        mRegistry.on_construct<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    /**
     * @brief Register a global callback function to be called when a component
     * of type TComponent is updated on any entity in the scene.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam Candidate The member function pointer of the receiver class to
     * call when the event occurs. It should have the signature:
     * void (ReceiverClass::*)(Entity)
     * @tparam TReceiver The type of the receiver class that will handle the
     * event.
     * @param receiver A pointer to the instance of the receiver class that will
     * handle the event.
     */
    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnUpdate(TReceiver *receiver) {
        mRegistry.on_update<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    /**
     * @brief Register a global callback function to be called when a component
     * of type TComponent is removed from any entity in the scene.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam Candidate The member function pointer of the receiver class to
     * call when the event occurs. It should have the signature:
     * void (ReceiverClass::*)(Entity)
     * @tparam TReceiver The type of the receiver class that will handle the
     * event.
     * @param receiver A pointer to the instance of the receiver class that will
     * handle the event.
     */
    template <typename TComponent, auto Candidate, typename TReceiver>
    void GlobalOnRemove(TReceiver *receiver) {
        mRegistry.on_destroy<TComponent>()
            .template connect<&Scene::GlobalAdapter<TReceiver, Candidate>>(
                receiver);
    }

    /**
     * @brief Removes a global callback function for a component of type
     * TComponent from all events (create, update, remove) in the scene.
     *
     * @tparam TComponent The type of the component to remove the callback from.
     * @tparam TReceiver The type of the receiver class that was handling the
     * events.
     * @param receiver A pointer to the instance of the receiver class that was
     * handling the events.
     */
    template <typename TComponent, typename TReceiver>
    void RemoveGlobalCallback(TReceiver *receiver) {
        mRegistry.on_construct<TComponent>().disconnect(receiver);
        mRegistry.on_update<TComponent>().disconnect(receiver);
        mRegistry.on_destroy<TComponent>().disconnect(receiver);
    }

private:
    static u64 GenerateUUID();

    template <typename TReceiver, auto Candidate>
    static void GlobalAdapter(TReceiver *receiver, entt::registry &registry,
                              entt::entity handle) {
        Entity entity(handle, &registry);
        std::invoke(Candidate, receiver, entity);
    }

    Entity GetEntity(entt::entity handle) { return Entity(handle, &mRegistry); }

    entt::registry &GetRegistry() { return mRegistry; }
    const entt::registry &GetRegistry() const { return mRegistry; }

    void UnlinkFromParent(Entity child);

    entt::registry mRegistry;
    std::unordered_map<u64, entt::entity> mUuidMap;

    friend class TransformPropagationSystem;
};
} // namespace SnowEngine
