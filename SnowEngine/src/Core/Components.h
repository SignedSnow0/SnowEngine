#pragma once

#include <string>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Entity.hpp"
#include "Core/Types.h"
#include "Graphics/Lights.h"

namespace SnowEngine {
class Model;

/**
 * @brief Unique identifier for an entity, used for serialization and asset
 * references.
 */
struct UUIDComponent {
    u64 Id{0};
};

/**
 * @brief Human-readable name for an entity, used for debugging and editor
 * display.
 */
struct TagComponent {
    std::string Tag;
    b8 Visible{true};
};

/**
 * @brief Hierarchical relationship between entities, used for scene graph
 * traversal and transform propagation.
 */
struct RelationshipComponent {
    std::optional<Entity> Parent{};
    std::optional<Entity> FirstChild{};
    std::optional<Entity> NextSibling{};
    std::optional<Entity> PrevSibling{};
};

/**
 * @brief Local transform of an entity, used for rendering and physics.
 *
 * @note This transform is local to the entity's parent, and must be combined
 * with the parent's world transform to compute the entity's world transform.
 */
struct TransformComponent {
    vec3 Position{0.0f, 0.0f, 0.0f};
    quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
    vec3 Scale{1.0f, 1.0f, 1.0f};

    /**
     * @brief Converts Euler angles in degrees to a quaternion.
     *
     * @param eulerDeg The rotation as pitch, yaw, and roll in degrees.
     * @return quat The equivalent quaternion.
     */
    static quat FromEulerDegrees(const vec3 &eulerDeg);
    /**
     * @brief Converts a quaternion to Euler angles in degrees.
     *
     * @param q The quaternion to convert.
     * @return vec3 The rotation as pitch, yaw, and roll in degrees.
     */
    static vec3 ToEulerDegrees(const quat &q);

    /**
     * @brief Sets the rotation from Euler angles in degrees.
     *
     * @param eulerDeg The rotation as pitch, yaw, and roll in degrees.
     */
    void SetEulerDegrees(const vec3 &eulerDeg);
    /**
     * @brief Gets the rotation as Euler angles in degrees.
     *
     * @return vec3 The rotation as pitch, yaw, and roll in degrees.
     */
    vec3 GetEulerDegrees() const;

    /**
     * @brief Builds the local transformation matrix from position, rotation,
     * and scale.
     *
     * @return mat4 The local transform matrix.
     */
    mat4 LocalMatrix() const;
    /**
     * @brief Alias of LocalMatrix().
     *
     * @return mat4 The local transform matrix.
     */
    mat4 Model() const { return LocalMatrix(); }
    /**
     * @brief Gets the forward direction implied by the rotation.
     *
     * @return vec3 The normalized forward direction.
     */
    vec3 Direction() const;

private:
    vec3 mEulerHint{0.0f, 0.0f, 0.0f};
    quat mEulerHintQuat{1.0f, 0.0f, 0.0f, 0.0f};
};

/**
 * @brief World transform of an entity, used for rendering and physics.
 *
 * This transform is computed by combining the entity's local transform with its
 * parent's world transform. It is used for rendering and physics calculations.
 */
struct WorldTransformComponent {
    mat4 Current{1.0f};
    mat4 Previous{1.0f};
    mat4 InverseTranspose{1.0f};
    u64 Version{0};
    b8 HasPrevious{false};

    /**
     * @brief Gets the world-space position of the entity.
     *
     * @return vec3 The translation component of the world matrix.
     */
    vec3 WorldPosition() const { return vec3(Current[3]); }
    /**
     * @brief Gets the world-space forward direction of the entity.
     *
     * @return vec3 The normalized forward axis of the world matrix.
     */
    vec3 WorldForward() const;
};

/**
 * @brief Material override for a specific node in a model.
 *
 * This component allows to override the material of a specific
 * node in a model with a different material.
 */
struct ModelMaterialOverride {
    std::string Node;
    u32 Slot{0};
    std::string Material;
};

/**
 * @brief Model component for an entity, used for rendering and asset
 * management.
 *
 * This component holds a reference to a model asset and its associated material
 * overrides. It is used for rendering the model and managing its materials.
 */
struct ModelComponent {
    ModelComponent(Asset<Model> model, const std::string &path)
        : Model(model), Path(path) {}

    Asset<Model> Model;
    std::string Path;
    std::vector<ModelMaterialOverride> MaterialOverrides;
};

/**
 * @brief Directional light component for an entity, used for rendering and
 * lighting calculations.
 *
 * This component holds the properties of a directional light, such as its
 * direction, color, intensity, and shadow map index. It is used for rendering
 * and lighting calculations in the scene.
 */
struct DirectionalLightComponent {
    DirectionalLightComponent() : Index(static_cast<u32>(-1)) {}

    DirectionalLight Light;

private:
    DirectionalLightComponent(u32 index) : Index(index) {}

    u32 Index;
    u64 SyncedTransformVersion{0};

    friend class LightManager;
};

/**
 * @brief Point light component for an entity, used for rendering and lighting
 * calculations.
 *
 * This component holds the properties of a point light, such as its position,
 * color, radius, intensity, and falloff. It is used for rendering and lighting
 * calculations in the scene.
 */
struct PointLightComponent {
    PointLightComponent() : Index(static_cast<u32>(-1)) {}

    PointLight Light;

private:
    PointLightComponent(u32 index) : Index(index) {}

    u32 Index;
    u64 SyncedTransformVersion{0};

    friend class LightManager;
};

/**
 * @brief Spot light component for an entity, used for rendering and lighting
 * calculations.
 *
 * This component holds the properties of a spot light, such as its position,
 * direction, color, inner and outer cutoff angles, intensity, radius, and
 * falloff. It is used for rendering and lighting calculations in the scene.
 */
struct SpotLightComponent {
    SpotLightComponent() : Index(static_cast<u32>(-1)) {}

    SpotLight Light;

private:
    SpotLightComponent(u32 index) : Index(index) {}

    u32 Index;
    u64 SyncedTransformVersion{0};

    friend class LightManager;
};
} // namespace SnowEngine
