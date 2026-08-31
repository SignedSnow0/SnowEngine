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
struct PbrMaterialSettings {
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 _padding0{0.0f};
    alignas(16) vec3 EmissiveColor{0.0f, 0.0f, 0.0f};
    f32 MetallicFactor{1.0f};
    f32 RoughnessFactor{1.0f};
    f32 EmissiveFactor{0.0f};
};

struct DefaultMaterialSettings {
    alignas(16) vec3 SpecularColor{1.0f, 1.0f, 1.0f};
    f32 Shininess{32.0f};
};

union MaterialSettings {
    PbrMaterialSettings Pbr;
    DefaultMaterialSettings Default;

    MaterialSettings(bool isPbr) {
        if (isPbr) {
            new (&Pbr) PbrMaterialSettings();
        } else {
            new (&Default) DefaultMaterialSettings();
        }
    }
};

class Material {
public:
    Material(const Asset<Pipeline> &pipeline, u32 setIndex, bool isPbr);

    b8 IsPbr() const { return mIsPbr; }
    MaterialSettings &GetMaterialSettings() { return mMaterialSettings; }
    void SetMaterialSettings(const PbrMaterialSettings &settings);
    void SetMaterialSettings(const DefaultMaterialSettings &settings);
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
    bool mIsPbr;

    MaterialSettings mMaterialSettings;
    std::unique_ptr<UniformBuffer<DefaultMaterialSettings>>
        mDefaultMaterialSettingsBuffer;
    std::unique_ptr<UniformBuffer<PbrMaterialSettings>>
        mPbrMaterialSettingsBuffer;
    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;
};
} // namespace SnowEngine