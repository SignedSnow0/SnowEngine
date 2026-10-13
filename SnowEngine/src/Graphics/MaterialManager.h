#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Material.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/DescriptorSet.h"

namespace SnowEngine {
class Pipeline;
class Texture;

class MaterialManager {
public:
    static constexpr u32 MaxMaterials = 256;

    static MaterialManager &Get();

    u32 RegisterMaterial(const Asset<Pipeline> &pipeline, b8 isPbr);
    void SetPbrMaterialSettings(u32 index, const PbrMaterialSettings &settings);
    void SetDefaultMaterialSettings(u32 index,
                                    const DefaultMaterialSettings &settings);
    void SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                    const std::string &binding, Asset<Texture> texture,
                    b8 isPbr);

    u32 GetPbrMaterialCount() const { return mPbrMaterialCount; }
    u32 GetDefaultMaterialCount() const { return mDefaultMaterialCount; }
    StorageBuffer<PbrMaterialSettings> *GetPbrMaterialsBuffer();
    StorageBuffer<DefaultMaterialSettings> *GetDefaultMaterialsBuffer();
    const std::shared_ptr<DescriptorSet> &
    GetDescriptorSet(const Asset<Pipeline> &spipeline) const;

    std::shared_ptr<DescriptorSet>
    GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline, b8 isPbr);

private:
    MaterialManager() = default;

    std::unordered_map<Asset<Pipeline>, std::shared_ptr<DescriptorSet>>
        mDescriptorSets;
    std::unordered_map<Asset<Pipeline>, b8> mDescriptorSetIsPbr;

    std::unordered_map<u32, std::unordered_map<std::string, Asset<Texture>>>
        mPbrTextures;
    std::unordered_map<u32, std::unordered_map<std::string, Asset<Texture>>>
        mDefaultTextures;

    std::shared_ptr<StorageBuffer<PbrMaterialSettings>> mPbrMaterialsBuffer;
    u32 mPbrMaterialCount{0};

    std::shared_ptr<StorageBuffer<DefaultMaterialSettings>>
        mDefaultMaterialsBuffer;
    u32 mDefaultMaterialCount{0};

    static MaterialManager *sInstance;
};
} // namespace SnowEngine