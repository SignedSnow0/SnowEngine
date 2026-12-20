#pragma once

#include <entt/entt.hpp>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief A handle to an entity in the ECS.
 *
 * This class provides a convenient interface for interacting with entities in
 * the ECS. It allows adding, removing, and querying components, as well as
 * checking the validity of the entity.
 */
class Entity {
public:
    /**
     * @brief Construct an invalid Entity.
     *
     * Use Scene::CreateEntity() or Scene::GetEntity() to create a valid Entity.
     */
    explicit Entity() = default;

    /**
     * @brief Adds a component of type TComponent to the entity, forwarding the
     * provided arguments to the component's constructor.
     *
     * @tparam TComponent The type of the component to add.
     * @tparam TArgs The types of the arguments to forward to the component's
     * constructor.
     * @param args The arguments to forward to the component's constructor.
     * @return TComponent& A reference to the newly added component.
     */
    template <typename TComponent, typename... TArgs>
    TComponent &AddComponent(TArgs &&...args) {
        return mRegistry->emplace<TComponent>(mHandle,
                                              std::forward<TArgs>(args)...);
    }

    /**
     * @brief Checks if the entity has a component of type TComponent.
     *
     * @tparam TComponent The type of the component to check for.
     * @return true If the entity has the component.
     * @return false If the entity does not have the component.
     */
    template <typename... TComponent> b8 HasComponent() const {
        return mRegistry->all_of<TComponent...>(mHandle);
    }

    /**
     *@brief Get the Component object from the entity.
     *
     * @tparam TComponent The type of the component to retrieve.
     * @return TComponent& A reference to the component.
     *
     * @note This function assumes that the entity has the component. Use
     * HasComponent<TComponent>() to check for the component's existence before
     * calling this function to avoid undefined behavior.
     */
    template <typename TComponent> TComponent &GetComponent() const {
        return mRegistry->get<TComponent>(mHandle);
    }

    /**
     * @brief Modifies a component of type TComponent on the entity by applying
     * a provided function to it.
     *
     * Using this function instead of modifying a reference obtained from
     * GetComponent() ensures that the ECS is aware of the modification,
     * and calls any registered callbacks for component updates, same as
     * NotifyComponentModified().
     *
     * @tparam TComponent The type of the component to remove.
     * @tparam F The type of the function to apply to the component.
     * @param func The function to apply to the component.
     * @return TComponent& A reference to the modified component.
     */
    template <typename TComponent, typename F>
    TComponent &ModifyComponent(F &&func) {
        return mRegistry->patch<TComponent>(mHandle, std::forward<F>(func));
    }

    /**
     * @brief Notifies the ECS that a component of type TComponent on the entity
     * has been modified.
     *
     * @tparam TComponent The type of the component that has been modified.
     */
    template <typename TComponent> void NotifyComponentModified() {
        mRegistry->patch<TComponent>(mHandle);
    }

    /**
     * @brief Get multiple components from the entity.
     *
     * @tparam TComponent The types of the components to retrieve.
     * @param components The references to the components retrieved.
     */
    template <typename... TComponent>
    void GetComponents(TComponent &...components) const {
        mRegistry->get<TComponent...>(mHandle, components...);
    }

    /**
     * @brief Removes a component of type TComponent from the entity.
     *
     * @tparam TComponent The type of the component to remove.
     */
    template <typename... TComponent> void RemoveComponent() {
        mRegistry->remove<TComponent...>(mHandle);
    }

    /**
     * @brief Removes multiple components from the entity.
     *
     * @tparam TComponent The types of the components to remove.
     */
    template <typename... TComponent>
    void RemoveComponent(TComponent &...components) {
        mRegistry->remove<TComponent...>(mHandle);
    }

    /**
     * @brief Returns the unique identifier of the entity.
     *
     * @return u32 The unique identifier of the entity.
     */
    u32 GetId() const { return static_cast<u32>(mHandle); }

    /**
     * @brief Checks if the entity is valid (i.e., it exists in the ECS).
     *
     * @return true If the entity is valid.
     * @return false If the entity is not valid.
     */
    b8 IsValid() const {
        return mRegistry != nullptr && mRegistry->valid(mHandle);
    }

    /**
     * @brief Registers a callback function to be called when a component of
     * type TComponent is added to the entity.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam F The type of the callback function.
     * @param callback The callback function to register.
     */
    template <typename TComponent, typename F> void OnCreate(F &&callback) {
        mRegistry->on_construct<TComponent>().connect(
            [targetHandle = mHandle, &reg = *mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    /**
     * @brief Registers a callback function to be called when a component of
     * type TComponent is updated on the entity.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam F The type of the callback function.
     * @param callback The callback function to register.
     */
    template <typename TComponent, typename F> void OnUpdate(F &&callback) {
        mRegistry->on_update<TComponent>().connect(
            [targetHandle = mHandle, &reg = *mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    /**
     * @brief Registers a callback function to be called when a component of
     * type TComponent is removed from the entity.
     *
     * @tparam TComponent The type of the component to listen for.
     * @tparam F The type of the callback function.
     * @param callback The callback function to register.
     */
    template <typename TComponent, typename F> void OnRemove(F &&callback) {
        mRegistry->on_destroy<TComponent>().connect(
            [targetHandle = mHandle, &reg = *mRegistry,
             cb = std::forward<F>(callback)](
                entt::registry &, entt::entity entityHandle) mutable {
                EntityAdapter(targetHandle, reg, entityHandle, cb);
            });
    }

    /**
     * @brief Compares two entities for equality.
     *
     * @param other The other entity to compare with.
     * @return true If the entities are equal (i.e., they have the same handle
     * and registry).
     * @return false If the entities are not equal.
     */
    b8 operator==(const Entity &other) const {
        return mHandle == other.mHandle && mRegistry == other.mRegistry;
    }

private:
    Entity(entt::entity handle, entt::registry *registry)
        : mHandle(handle), mRegistry(registry) {}

    entt::entity GetHandle() const { return mHandle; }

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
    entt::registry *mRegistry{nullptr};

    friend class Scene;
    friend class TransformPropagationSystem;
};
} // namespace SnowEngine
