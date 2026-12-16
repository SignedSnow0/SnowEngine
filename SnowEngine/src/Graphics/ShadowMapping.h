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

struct CascadeData {
    mat4 lightSpaceMatrices[4];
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

class ShadowMapping {
public:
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
                GpuScene *gpuScene = nullptr,
                GpuCulling *gpuCulling = nullptr);

    ImageSampler *GetShadowSampler() const;
    u32 GetResolution() const { return mResolution; }
    u32 GetCascadeCount() const { return mCascadeCount; }
    CascadeData GetCascadeData() const { return mCascadeData; }
    f32 GetSplitLambda() const { return mSplitLambda; }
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
    void EnsureResources(u32 frameIndex, u32 imageCount);

    std::unique_ptr<Pipeline> mShadowPipeline;

    std::vector<std::vector<std::unique_ptr<UniformBuffer<TaskCameraData>>>>
        mTaskCameraBuffers;
    DrawBufferSet<MeshDrawInstance, MeshTasksIndirectCommand>
        mShadowDrawBuffers;
    std::vector<std::shared_ptr<DescriptorSet>> mDescriptorSets;
    u32 mInstanceDescriptorImageCount{0};

    u32 mCascadeCount;
    u32 mResolution;
    f32 mSplitLambda{0.95f};

    CascadeData mCascadeData;
};
} // namespace SnowEngine