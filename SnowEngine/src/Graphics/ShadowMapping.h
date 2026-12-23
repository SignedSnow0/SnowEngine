#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/DrawBufferSet.hpp"
#include "Graphics/Lights.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class ICamera;
class Scene;
class CommandBuffer;
class Pipeline;
class DescriptorSet;
class Image;
class ImageSampler;
class GpuScene;
class GpuCulling;
struct Camera;

/**
 * @brief Per-cascade shadow mapping uniform data in std140 layout.
 */
struct CascadeData {
    mat4 lightSpaceMatrices[4]; ///< Light-space view-projection per cascade.
    /**
     * Per-cascade parameters. All four floats describe one cascade, which
     * keeps the struct std140-compatible (a float[4] would have a 16-byte
     * stride in the shader and no longer match sizeof(CascadeData)).
     *
     * x = far split depth in view space (negative, metres)
     * y = orthographic width covered by the cascade (2 * radius, metres)
     * z = light-space depth range (zFar - zNear, metres)
     * w = shadow map resolution (texels per axis)
     */
    vec4 cascadeParams[4];
};
static_assert(sizeof(mat4) == 64 && sizeof(vec4) == 16,
              "GLM types must stay tightly packed for std140 layouts");
static_assert(sizeof(CascadeData) == 320,
              "CascadeData must match the std140 layout in pbrDeferred.comp");

/**
 * @brief Cascaded shadow mapping for directional lights.
 */
class ShadowMapping {
public:
    /**
     * @brief Constructs the shadow mapping subsystem.
     *
     * @param resolution The shadow map resolution per cascade.
     * @param cascadeCount The number of shadow cascades.
     */
    ShadowMapping(u32 resolution, u32 cascadeCount);

    /**
     * @brief Renders every shadow cascade.
     *
     * When @p gpuCulling and @p gpuScene are non-null, each cascade records
     * its own frustum cull against the shared GPU scene and draws the
     * compacted indirect command list. Otherwise the CPU builds a full
     * per-cascade draw list (debug fallback).
     */
    void Render(const std::shared_ptr<CommandBuffer> &commandBuffer,
                const std::shared_ptr<Scene> &scene,
                const std::shared_ptr<ICamera> &camera,
                const DirectionalLight &light, Image *shadowMap,
                GpuScene *gpuScene = nullptr, GpuCulling *gpuCulling = nullptr);

    /**
     * @brief Gets the sampler used to read the shadow maps.
     *
     * @return ImageSampler* The shadow map sampler.
     */
    ImageSampler *GetShadowSampler() const;
    /**
     * @brief Gets the shadow map resolution.
     *
     * @return u32 The resolution per cascade in texels.
     */
    u32 GetResolution() const { return mResolution; }
    /**
     * @brief Gets the number of shadow cascades.
     *
     * @return u32 The cascade count.
     */
    u32 GetCascadeCount() const { return mCascadeCount; }
    /**
     * @brief Gets the current cascade matrices and parameters.
     *
     * @return CascadeData The cascade data.
     */
    CascadeData GetCascadeData() const { return mCascadeData; }
    /**
     * @brief Gets the cascade split distribution lambda.
     *
     * @return f32 The split lambda.
     */
    f32 GetSplitLambda() const { return mSplitLambda; }
    /**
     * @brief Sets the cascade split distribution lambda.
     *
     * @param lambda The split lambda in [0, 1].
     */
    void SetSplitLambda(f32 lambda) { mSplitLambda = lambda; }

private:
    std::vector<f32>
    GetCascadeSplitDepths(const std::shared_ptr<ICamera> &camera);
    std::vector<vec3>
    GetFrustumCornersWorldSpace(const std::shared_ptr<ICamera> &camera,
                                f32 nearPlane, f32 farPlane);
    CascadeData GetCascadeData(const std::shared_ptr<ICamera> &camera,
                               const DirectionalLight &light,
                               const vec3 &sceneCenter, f32 sceneRadius);
    b8 ComputeSceneBounds(const std::shared_ptr<Scene> &scene,
                          vec3 &sceneCenter, f32 &sceneRadius) const;
    void EnsureCapacity(u32 frameIndex, u32 imageCount, u32 drawCount);
    void EnsureResources(u32 imageCount);

    std::unique_ptr<Pipeline> mShadowPipeline;
    std::unique_ptr<Pipeline> mShadowAlphaMaskPipeline;

    std::vector<std::vector<std::unique_ptr<UniformBuffer<TaskCameraData>>>>
        mTaskCameraBuffers;
    DrawBufferSet<MeshDrawInstance, MeshTasksIndirectCommand>
        mShadowDrawBuffers;
    DrawBufferSet<MeshDrawInstance, MeshTasksIndirectCommand>
        mShadowAlphaMaskDrawBuffers;
    std::vector<std::shared_ptr<DescriptorSet>> mDescriptorSets;
    std::vector<std::shared_ptr<DescriptorSet>> mAlphaMaskDescriptorSets;
    u32 mInstanceDescriptorImageCount{0};

    u32 mCascadeCount;
    u32 mResolution;
    f32 mSplitLambda{0.95f};

    CascadeData mCascadeData;
};
} // namespace SnowEngine