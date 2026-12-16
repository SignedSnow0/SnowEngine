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
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine {
class Pipeline;
class Texture;

class MaterialManager {
public:
    /**
     * @brief Initial size of the material settings buffer and of the
     * per-material texture slots in each descriptor set.
     *
     * Not a hard limit: both grow by reallocation when materials are
     * registered beyond the current capacity (GrowMaterials).
     */
    static constexpr u32 InitialMaterialCapacity = 256;

    /** Host-visible pool the material settings buffer is carved out of. */
    static constexpr u64 MaterialPoolBlockSize = 1024ull * 1024;

    static MaterialManager &Get();

    /** Pool material data (uniforms/settings) is allocated from. */
    MemoryPool *GetMaterialPool();

    u32 RegisterMaterial(const Asset<Pipeline> &pipeline);
    void SetMaterialSettings(u32 index, const MaterialSettings &settings);
    void SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                    const std::string &binding, Asset<Texture> texture);

    u32 GetMaterialCount() const { return mMaterialCount; }
    u32 GetMaterialCapacity() const { return mMaterialCapacity; }
    StorageBuffer<MaterialSettings> *GetMaterialsBuffer();
    const std::shared_ptr<DescriptorSet> &
    GetDescriptorSet(const Asset<Pipeline> &spipeline) const;

    std::shared_ptr<DescriptorSet>
    GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline);

private:
    MaterialManager() = default;

    std::shared_ptr<DescriptorSet>
    CreateDescriptorSetFor(const Asset<Pipeline> &pipeline);
    void GrowMaterials();

    std::shared_ptr<MemoryPool> mMaterialPool;

    std::unordered_map<Asset<Pipeline>, std::shared_ptr<DescriptorSet>>
        mDescriptorSets;

    std::unordered_map<u32, std::unordered_map<std::string, Asset<Texture>>>
        mTextures;

    std::shared_ptr<StorageBuffer<MaterialSettings>> mMaterialsBuffer;
    u32 mMaterialCount{0};
    u32 mMaterialCapacity{InitialMaterialCapacity};

    static MaterialManager *sInstance;
};
} // namespace SnowEngine
