#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/RenderGraph.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class CommandBuffer;
class ComputePipeline;
class DescriptorSet;
class Texture;

/**
 * @brief Parameters controlling compute histogram auto-exposure.
 */
struct AutoExposureSettings {
    b8 Enabled{true};             ///< Enables automatic luminance adaptation.
    f32 MinLogLuminance{-8.0f};   ///< Minimum log2 luminance tracked by bins.
    f32 MaxLogLuminance{4.0f};    ///< Maximum log2 luminance tracked by bins.
    f32 LowPercent{0.10f};        ///< Lower dark-pixel percentile to trim.
    f32 HighPercent{0.92f};       ///< Upper bright-pixel percentile to trim.
    f32 SpeedUp{3.0f};            ///< Adaptation speed when brightening (1/s).
    f32 SpeedDown{1.5f};          ///< Adaptation speed when darkening (1/s).
    f32 ExposureCompensationEV{0.0f}; ///< Artist EV bias applied to target.
};

/**
 * @brief Persistent GPU exposure state read by composite.comp.
 */
struct alignas(16) AdaptedExposureData {
    f32 AdaptedLuminance{0.18f};
    f32 ExposureMultiplier{1.0f};
    f32 TargetLuminance{0.18f};
    f32 _pad0{0.0f};
};
static_assert(sizeof(AdaptedExposureData) == 16);

/**
 * @brief Compute 256-bin log-luminance histogram and temporal eye adaptation.
 */
class AutoExposure {
public:
    static constexpr u32 kHistogramBins = 256u;

    AutoExposure() = default;

    void OnAttach();
    void OnUpdate(f32 deltaTime);
    void Reset();

    void AddPasses(RenderGraph &graph, uvec2 extent,
                   ResourceHandle sceneColorHandle);
    void Rebuild(u32 imageCount, RenderGraph &graph,
                 const std::vector<std::shared_ptr<Texture>> &sceneTextures);

    const AutoExposureSettings &GetSettings() const { return mSettings; }
    void SetSettings(const AutoExposureSettings &settings) {
        mSettings = settings;
    }

    StorageBuffer<AdaptedExposureData> *GetExposureBuffer() const {
        return mExposureBuffer.get();
    }
    BufferHandle GetExposureBufferHandle() const {
        return mExposureBufferHandle;
    }

private:
    AutoExposureSettings mSettings{};
    f32 mDeltaTime{0.016f};
    b8 mResetAdaptation{true};

    BufferHandle mHistogramHandle;
    BufferHandle mExposureBufferHandle;

    std::shared_ptr<StorageBuffer<AdaptedExposureData>> mExposureBuffer;
    std::shared_ptr<ComputePipeline> mHistogramPipeline;
    std::shared_ptr<DescriptorSet> mHistogramDescriptorSet;
    std::shared_ptr<ComputePipeline> mAdaptPipeline;
    std::shared_ptr<DescriptorSet> mAdaptDescriptorSet;
};
} // namespace SnowEngine
