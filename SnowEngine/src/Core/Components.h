#pragma once

#include <entt/entt.hpp>
#include <string>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Lights.h"

namespace SnowEngine {
class Model;

/** Stable 64-bit identifier persisted across saves and Scene::Clone(). */
struct UUIDComponent {
    u64 Id{0};
};

struct TagComponent {
    std::string Tag;
    b8 Visible{true};
};

/** Intrusive parent-child hierarchy links maintained by Scene::SetParent /
 *  Scene::Unparent and traversed top-down by TransformPropagationSystem. */
struct RelationshipComponent {
    entt::entity Parent{entt::null};
    entt::entity FirstChild{entt::null};
    entt::entity NextSibling{entt::null};
    entt::entity PrevSibling{entt::null};
};

/** Local-space transform using a unit quaternion for gimbal-free Physics,
 *  Animation, and hierarchical composition. Editor UI and YAML interact via
 *  GetEulerDegrees() / SetEulerDegrees(). */
struct TransformComponent {
    vec3 Position{0.0f, 0.0f, 0.0f};
    quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
    vec3 Scale{1.0f, 1.0f, 1.0f};

    static quat FromEulerDegrees(const vec3 &eulerDeg);
    static vec3 ToEulerDegrees(const quat &q);

    void SetEulerDegrees(const vec3 &eulerDeg);
    vec3 GetEulerDegrees() const;

    mat4 LocalMatrix() const;
    mat4 Model() const { return LocalMatrix(); }
    vec3 Direction() const;

private:
    // Cached UI Euler angles matching Rotation when last authored via
    // SetEulerDegrees(), preventing branch flips during inspector slider drags.
    vec3 mEulerHint{0.0f, 0.0f, 0.0f};
    quat mEulerHintQuat{1.0f, 0.0f, 0.0f, 0.0f};
};

/** Computed world-space transform maintained once per frame by
 *  TransformPropagationSystem in UpdatePhase::PostUpdate. Read directly by
 *  GpuScene, ShadowMapping, RayTracing, LightManager, Physics, and Audio. */
struct WorldTransformComponent {
    mat4 Current{1.0f};
    mat4 Previous{1.0f};
    mat4 InverseTranspose{1.0f};
    u64 Version{0};
    b8 HasPrevious{false};

    vec3 WorldPosition() const { return vec3(Current[3]); }
    vec3 WorldForward() const;
};

/** Per-entity material override. `Material` points at a material manifest or
 *  material instance manifest. */
struct ModelMaterialOverride {
    std::string Node;
    u32 Slot{0};
    std::string Material;
};

struct ModelComponent {
    ModelComponent(Asset<Model> model, const std::string &path)
        : Model(model), Path(path) {}

    Asset<Model> Model;
    std::string Path;
    std::vector<ModelMaterialOverride> MaterialOverrides;
};

struct DirectionalLightComponent {
    DirectionalLightComponent() : Index(static_cast<u32>(-1)) {}

    DirectionalLight Light;

private:
    DirectionalLightComponent(u32 index) : Index(index) {}

    u32 Index;
    u64 SyncedTransformVersion{0};

    friend class LightManager;
};

struct PointLightComponent {
    PointLightComponent() : Index(static_cast<u32>(-1)) {}

    PointLight Light;

private:
    PointLightComponent(u32 index) : Index(index) {}

    u32 Index;
    u64 SyncedTransformVersion{0};

    friend class LightManager;
};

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
