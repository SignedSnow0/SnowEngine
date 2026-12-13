#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class Scene;

/**
 * @brief A single renderable entity in the device-visible scene.
 *
 * One entry per (entity, mesh): a model hierarchy with N meshes produces N
 * entries. Layout must match GpuEntity in gpuCull.comp (std430).
 */
struct GpuEntity {
    mat4 Model;
    mat4 TransposeInverseModel;
    mat4 PrevModel;
    /** xyz = bounding sphere center in object space, w = radius. */
    vec4 Bounds{0.0f, 0.0f, 0.0f, 0.0f};
    u32 MeshletCount{0};
    u32 MaterialIndex{0};
    u32 MeshIndex{0};
    u32 Flags{0};
};
static_assert(sizeof(GpuEntity) == 224,
              "GpuEntity layout must match gpuCull.comp");

/**
 * @brief Per-frame-in-flight scene entity arrays for GPU-driven drawing.
 *
 * The CPU builds the entity list once per frame and every cull dispatch
 * (main view, shadow cascades, ...) reads the same buffer instead of
 * rebuilding its own draw data. Buffers come from the host-visible frame
 * pool and are written at record time, mirroring the DrawBufferSet pattern:
 * only the frame's own slot is ever touched by CPU or GPU.
 *
 * When occlusion culling or GPU-side transform updates arrive, these buffers
 * can move to device-local memory with dirty-only uploads without changing
 * any consumer.
 */
class GpuScene {
public:
    /**
     * @brief Traverses the scene and flattens every model hierarchy into
     *        entities, one per mesh, carrying per-frame transform data.
     */
    static std::vector<GpuEntity>
    BuildEntities(const std::shared_ptr<Scene> &scene,
                  const std::unordered_map<u32, mat4> &prevModels);

    void EnsureCapacity(u32 frameIndex, u32 imageCount, u32 entityCount);

    /** Copies the entity list into the frame's slot and records the count. */
    void Update(u32 frameIndex, const std::vector<GpuEntity> &entities);

    StorageBuffer<GpuEntity> *GetEntities(u32 frameIndex) const;
    u32 GetEntityCount() const { return mEntityCount; }

private:
    std::vector<std::shared_ptr<StorageBuffer<GpuEntity>>> mEntities;
    u32 mEntityCount{0};
};
} // namespace SnowEngine
