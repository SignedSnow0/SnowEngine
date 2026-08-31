#pragma once

#include <memory>
#include <vector>

#include "Core/ICamera.h"
#include "Core/Scene.h"
#include "Core/Types.h"
#include "Graphics/Lights.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/RenderPass.h"

namespace SnowEngine {
struct Camera;

struct CascadeData {
    mat4 lightSpaceMatrices[4];
    vec4 splitDepths[4];
};

class ShadowMapping {
public:
    ShadowMapping(u32 resolution, u32 cascadeCount);

    void Render(const std::shared_ptr<CommandBuffer> &commandBuffer,
                const std::shared_ptr<Scene> &scene,
                const std::shared_ptr<ICamera> &camera,
                const DirectionalLight &light);

    const std::shared_ptr<Texture> &GetShadowMaps(u32 frameIndex) const {
        return mShadowMaps[frameIndex];
    }
    CascadeData GetCascadeData() const { return mCascadeData; }

private:
    std::vector<std::shared_ptr<Framebuffer>> mShadowFramebuffer;
    std::shared_ptr<RenderPass> mShadowRenderPass;
    std::vector<std::shared_ptr<Texture>> mShadowMaps;

    std::unique_ptr<Pipeline> mShadowPipeline;

    u32 mCascadeCount;
    u32 mResolution;
    f32 mShadowDistance{200.0f};

    CascadeData mCascadeData;
};
} // namespace SnowEngine