# ECS & Scene

SnowEngine models world state with an Entity-Component-System built on **EnTT** (`SnowEngine/src/Core/Scene.h`, `Entity.hpp`, `Components.h`, `TransformPropagationSystem.h`, and `ICamera.h`).

## `Scene` & `Entity` Model

- **`Scene`** owns an `entt::registry` alongside a persistent `u64 → entt::entity` UUID lookup map (`mUuidMap`).
- Every entity created via `CreateEntity()` or `CreateEntityWithUUID(u64)` receives a non-zero 64-bit `UUIDComponent` used for cross-session persistence in `.snow/project.yaml` and parent/child resolution.
- **`Entity`** is a lightweight non-owning handle `(entt::entity, entt::registry*)` offering typed `AddComponent`, `HasComponent`, `GetComponent`, `ModifyComponent` (via `registry->patch`), `RemoveComponent`, and per-entity lifecycle callbacks.
- **`Scene::Clone()`** deep-copies all entities (preserving UUIDs), components, and parent/child relationships to isolate runtime `EngineMode::Play` state from the authored edit snapshot.
- **Signals**: `GlobalOnCreate`, `GlobalOnUpdate`, and `GlobalOnRemove` wrap EnTT's `on_construct`/`on_update`/`on_destroy` hooks (used by `LightManager` to synchronize GPU light buffers automatically).

### Intrusive Scene Hierarchy

Parent/child relationships are stored directly in `RelationshipComponent` as an intrusive doubly-linked sibling tree (`Parent`, `FirstChild`, `NextSibling`, `PrevSibling`):

- `Scene::SetParent(child, parent)` guards against self-parenting and cycles (`IsAncestorOf`, depth limit `4096`), unlinks from the previous parent, and prepends `child` to `parent`'s child list.
- `Scene::RemoveEntity(entity, destroyChildren = true)` safely collects children before recursively destroying or unparenting them and purging UUIDs from `mUuidMap`.

## Core Components

| Component | Key Fields | Role |
| :--- | :--- | :--- |
| **`UUIDComponent`** | `u64 Id` | Stable 64-bit persistent identity across saves and clones. |
| **`TagComponent`** | `std::string Tag`, `b8 Visible` | Human-readable label and scene visibility flag checked by `GpuScene`. |
| **`RelationshipComponent`** | `Parent`, `FirstChild`, `NextSibling`, `PrevSibling` | Intrusive scene graph hierarchy links. |
| **`TransformComponent`** | `vec3 Position`, `quat Rotation`, `vec3 Scale` | Local transform (`T * R * S`) with an internal intrinsic `X→Y→Z` Euler hint cache to avoid inspector gimbal-flip jitter. |
| **`WorldTransformComponent`** | `mat4 Current`, `Previous`, `InverseTranspose`, `u64 Version`, `b8 HasPrevious` | Derived world-space matrices, previous-frame matrix for G-Buffer motion vectors, normal matrix, and monotonic change counter. |
| **`ModelComponent`** | `Asset<Model> Model`, `std::string Path`, `std::vector<ModelMaterialOverride> MaterialOverrides` | References a pooled `.model.yaml` asset and optional per-node/per-slot material overrides. |
| **`DirectionalLightComponent`** | `DirectionalLight Light` (`Direction`, `Color`, `Intensity`, `ShadowMapIndex`) | Infinite directional light synced with `LightManager` (direction driven by world transform). |
| **`PointLightComponent`** | `PointLight Light` (`Position`, `Color`, `Radius`, `Intensity`, `Falloff`) | Local omnidirectional light synced with `LightManager` and clustered light culling. |
| **`SpotLightComponent`** | `SpotLight Light` (`Position`, `Direction`, `Color`, `InnerCutoff`, `OuterCutoff`, `Intensity`, `Radius`, `Falloff`) | Cone light synced with `LightManager` and clustered light culling. |

## `TransformPropagationSystem`

`TransformPropagationSystem` runs automatically at the start of `UpdatePhase::PostUpdate` (and immediately upon `Application::SetActiveScene`) using a two-phase design that requires no EnTT update hooks:

```mermaid
flowchart LR
    P1["Phase 1 (Main Thread)\nEnsure WorldTransformComponent exists\nCollect root entities"] --> Branch{"roots.size() >= 64?"}
    Branch -- "Yes" --> Par["Phase 2 (Parallel)\nJobSystem::ParallelFor\n(batch size 32)"]
    Branch -- "No" --> Seq["Phase 2 (Serial)\nTop-down subtree walk"]
    Par --> Ver["Roll Previous -> Current\nIf changed: recompute InverseTranspose\n& increment Version++"]
    Seq --> Ver
```

1. **Main-Thread Setup**: Ensures every entity with `TransformComponent` has a `WorldTransformComponent` (so EnTT pools never reallocate during traversal) and gathers root entities (including transform-less roots that parent transformed children).
2. **Disjoint Subtree Traversal**: Walks each root's subtree top-down (`kMaxHierarchyDepth = 512`), fanning out across `JobSystem::ParallelFor` when `roots.size() >= 64`.
3. **Dirty Tracking & Motion Rollover**: Always rolls `Previous = HasPrevious ? Current : newWorld` so stationary objects produce zero motion vectors on the following frame. `InverseTranspose` is recomputed and `Version++` is incremented **only** when `newWorld != Current` (or on first initialization), giving downstream systems (`LightManager`, `GpuScene`, `RayTracing`) an $O(1)$ movement check.

## `ICamera` & Vulkan Frustum Planes

`ICamera` (`ICamera.h/.cpp`) defines the abstract camera interface (`GetViewMatrix`, `GetProjectionMatrix`, clip planes, FOV, aspect ratio, position, direction) implemented by `Api::EditorCamera` and custom host cameras.

`ICamera::ComputeFrustumPlanes(viewProj)` extracts six normalized Gribb-Hartmann world-space frustum planes (`vec4(normal, d)`) tailored to Vulkan's `[0, 1]` depth range (`GLM_FORCE_DEPTH_ZERO_TO_ONE`):

- **Left / Right**: `row3 + row0` / `row3 - row0`
- **Bottom / Top**: `row3 + row1` / `row3 - row1`
- **Near / Far**: `row2` / `row3 - row2`

These planes feed both entity-level frustum culling in `gpuCull.comp` and meshlet-level culling in `meshletCuller.task`.
