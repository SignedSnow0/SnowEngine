#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class Scene;

/**
 * @brief Mutually-exclusive pass bucket flags stored in GpuEntity::Flags.
 */
inline constexpr u32 kGpuEntityFlagOpaque = 1u << 0;
inline constexpr u32 kGpuEntityFlagOpaqueDoubleSided = 1u << 1;
inline constexpr u32 kGpuEntityFlagAlphaMask = 1u << 2;
inline constexpr u32 kGpuEntityFlagTransparent = 1u << 3;
inline constexpr u32 kGpuEntityFlagDoubleSided = 1u << 4;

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
     * entities, one per mesh, reading precomputed WorldTransformComponent
     * data from TransformPropagationSystem.
     *
     * @param scene The scene to traverse.
     * @return std::vector<GpuEntity> The flattened entity list.
     */
    static std::vector<GpuEntity>
    BuildEntities(const std::shared_ptr<Scene> &scene);

    /**
     * @brief Ensures the per-frame entity buffers can hold the given count.
     *
     * @param frameIndex The frame-in-flight index.
     * @param imageCount The number of images in flight.
     * @param entityCount The required entity capacity.
     */
    void EnsureCapacity(u32 frameIndex, u32 imageCount, u32 entityCount);

    /**
     * @brief Copies the entity list into the frame's slot and records the
     * count.
     *
     * @param frameIndex The frame-in-flight index.
     * @param entities The entity list to upload.
     */
    void Update(u32 frameIndex, const std::vector<GpuEntity> &entities);

    /**
     * @brief Gets the entity buffer of a frame.
     *
     * @param frameIndex The frame-in-flight index.
     * @return StorageBuffer<GpuEntity>* The entity buffer.
     */
    StorageBuffer<GpuEntity> *GetEntities(u32 frameIndex) const;
    /**
     * @brief Gets the number of entities uploaded this frame.
     *
     * @return u32 The entity count.
     */
    u32 GetEntityCount() const { return mEntityCount; }

private:
    std::vector<std::shared_ptr<StorageBuffer<GpuEntity>>> mEntities;
    u32 mEntityCount{0};
};
} // namespace SnowEngine
