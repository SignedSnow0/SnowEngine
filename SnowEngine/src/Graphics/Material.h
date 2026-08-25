#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Core/Application.h"
#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
struct alignas(16) MaterialSettings {
    vec3 Color{1.0f, 1.0f, 1.0f};
    f32 _padding0{0.0f};
    vec3 EmissiveColor{0.0f, 0.0f, 0.0f};
    f32 MetallicFactor{1.0f};
    f32 RoughnessFactor{1.0f};
    f32 EmissiveFactor{0.0f};
};

class Material {
public:
    Material(const Asset<Pipeline> &pipeline, u32 setIndex);

    MaterialSettings &GetMaterialSettings() { return mMaterialSettings; }
    void SetMaterialSettings(const MaterialSettings &settings);
    const Asset<Pipeline> &GetPipeline() const { return mPipeline; }
    const std::unordered_map<std::string, Asset<Texture>> &
    GetBoundTextures() const {
        return mBoundTextures;
    }
    std::unordered_map<std::string, Asset<Texture>> &GetBoundTextures() {
        return mBoundTextures;
    }

    void Bind(std::shared_ptr<CommandBuffer> commandBuffer) const;

    void SetTexture(const std::string &binding, Asset<Texture> texture);

    template <typename T>
    void SetUniformBuffer(const std::string &binding,
                          UniformBuffer<T> *buffer) {
        for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
             i++) {
            mDescriptorSet->BindUniformBuffer(binding, buffer, i);
        }
    }

private:
    Asset<Pipeline> mPipeline;
    std::shared_ptr<DescriptorSet> mDescriptorSet;

    MaterialSettings mMaterialSettings;
    std::unique_ptr<UniformBuffer<MaterialSettings>> mMaterialSettingsBuffer;
    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;
};
} // namespace SnowEngine