#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/AccelerationStructure.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class CommandBuffer;
class Scene;

/// TLAS instance visibility masks shared by ray-traced GI and mouse picking.
inline constexpr u32 kRtMaskOpaqueOrMask = 0x01u;
inline constexpr u32 kRtMaskTransparent = 0x02u;
inline constexpr u32 kRtMaskAll = kRtMaskOpaqueOrMask | kRtMaskTransparent;

/**
 * @brief Per-TLAS-instance metadata indexed by gl_RayQueryInstanceId so ray
 * queries can resolve mesh BDA vertex/index buffers, bindless textures, and
 * owning ECS entity IDs.
 */
struct RtInstanceInfo {
    u32 MeshIndex{0};
    u32 MaterialIndex{0};
    u32 Flags{0};
    u32 EntityId{0xFFFFFFFFu};
};
static_assert(sizeof(RtInstanceInfo) == 16);

/// Maximum number of emissive triangles uploaded for direct light sampling.
static constexpr u32 kMaxEmissiveTriangles = 65536;

/**
 * @brief One world-space emissive triangle used for next-event estimation.
 *
 * Packed as four vec4s so the C++ layout matches GLSL std430 exactly.
 */
struct EmissiveTriangle {
    vec4 V0Area{0.0f};      ///< xyz = world v0, w = world-space area.
    vec4 V1Cdf{0.0f};       ///< xyz = world v1, w = cumulative weight.
    vec4 V2Pad{0.0f};       ///< xyz = world v2, w = unused.
    vec4 RadiancePad{0.0f}; ///< rgb = emitted radiance, w = unused.
};
static_assert(sizeof(EmissiveTriangle) == 64);

/**
 * @brief Header preceding the emissive triangle array in the GPU buffer.
 */
struct EmissiveTriangleHeader {
    u32 Count{0};
    f32 TotalWeight{0.0f};
    u32 _Pad0{0};
    u32 _Pad1{0};
};
static_assert(sizeof(EmissiveTriangleHeader) == 16);

/**
 * @brief Builds and maintains the bottom- and top-level acceleration
 * structures used for ray-traced global illumination.
 */
class RayTracing {
public:
    RayTracing() = default;
    /** @brief Releases acceleration structure resources. */
    ~RayTracing() = default;

    /**
     * @brief Rebinds the ray tracing structures to a new scene.
     *
     * @param scene The new active scene.
     */
    void OnSceneChanged(const std::shared_ptr<Scene> &scene);

    /**
     * @brief Rebuilds dirty bottom-level acceleration structures and the
     * top-level acceleration structure.
     *
     * @param commandBuffer An optional command buffer used to record the
     * builds; when null, the builds are submitted immediately.
     * @param frameIndex The frame-in-flight index.
     */
    void Update(const std::shared_ptr<CommandBuffer> &commandBuffer = nullptr,
                u32 frameIndex = 0);

    /**
     * @brief Gets the top-level acceleration structure.
     *
     * @return const TopLevelAccelerationStructure* The TLAS, or nullptr if not
     * built yet.
     */
    const TopLevelAccelerationStructure *
    GetTopLevelAccelerationStructure() const {
        return mTopLevelAccelerationStructure.get();
    }

    /** Monotonic generation counter incremented whenever the TLAS object is
     *  created, recreated, or destroyed (prevents raw-pointer ABA hazards). */
    u64 GetTlasGeneration() const { return mTlasGeneration; }

    /** Gets the per-frame RtInstanceInfo storage buffer indexed by TLAS
     *  instance ID. */
    StorageBuffer<RtInstanceInfo> *GetInstanceInfoBuffer(u32 frameIndex);
    /** Generation counter bumped whenever `frameIndex`'s instance info buffer
     *  is allocated or reallocated. */
    u64 GetInstanceInfoGeneration(u32 frameIndex) const;

    /**
     * @brief Gets the world-space emissive triangles collected this frame.
     *
     * @return const std::vector<EmissiveTriangle>& The triangle list with
     * cumulative power CDF.
     */
    const std::vector<EmissiveTriangle> &GetEmissiveTriangles() const {
        return mEmissiveTriangles;
    }
    /**
     * @brief Gets the total CDF weight of the emissive triangle list.
     *
     * @return f32 The total weight (sum of area * luminance).
     */
    f32 GetEmissiveTotalWeight() const { return mEmissiveTotalWeight; }

private:
    void EnsureInstanceInfoBuffers(u32 frameCount, u32 requiredCount);

    std::shared_ptr<Scene> mScene;

    std::unordered_map<Asset<Mesh>,
                       std::unique_ptr<BottomLevelAccelerationStructure>>
        mBottomLevelAccelerationStructures;
    std::unique_ptr<TopLevelAccelerationStructure>
        mTopLevelAccelerationStructure;
    std::vector<AccelerationStructureInstance> mInstances;
    std::vector<RtInstanceInfo> mInstanceInfos;
    std::vector<std::unique_ptr<StorageBuffer<RtInstanceInfo>>>
        mInstanceInfoBuffers;
    std::vector<u64> mInstanceInfoGenerations;
    std::vector<u8> mInstanceInfoDirty;
    u64 mTlasGeneration{0};

    std::vector<EmissiveTriangle> mEmissiveTriangles;
    f32 mEmissiveTotalWeight{0.0f};
    b8 mWarnedEmissiveLimit{false};
};
} // namespace SnowEngine