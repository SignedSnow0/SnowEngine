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

    u32 RegisterMaterial(const Asset<Pipeline> &pipeline);
    void SetMaterialSettings(u32 index, const MaterialSettings &settings);
    void SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                    const std::string &binding, Asset<Texture> texture);

    u32 GetMaterialCount() const { return mMaterialCount; }
    StorageBuffer<MaterialSettings> *GetMaterialsBuffer();
    const std::shared_ptr<DescriptorSet> &
    GetDescriptorSet(const Asset<Pipeline> &spipeline) const;

    std::shared_ptr<DescriptorSet>
    GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline);

private:
    MaterialManager() = default;

    std::unordered_map<Asset<Pipeline>, std::shared_ptr<DescriptorSet>>
        mDescriptorSets;

    std::unordered_map<u32, std::unordered_map<std::string, Asset<Texture>>>
        mTextures;

    std::shared_ptr<StorageBuffer<MaterialSettings>> mMaterialsBuffer;
    u32 mMaterialCount{0};

    static MaterialManager *sInstance;
};
} // namespace SnowEngine
