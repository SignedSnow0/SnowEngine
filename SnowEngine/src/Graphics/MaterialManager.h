#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Material.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine {
class ComputePipeline;
class Pipeline;
class Texture;

/**
 * @brief Singleton registry that owns GPU material slots, per-frame material
 * storage buffers, and the global bindless texture array.
 */
class MaterialManager {
public:
    /** Initial capacity of each per-frame material settings SSBO. */
    static constexpr u32 InitialMaterialCapacity = 256;

    /** Initial and maximum slots in the global bindless `uTextures[]` array
     *  (Set 1, Binding 0). Shared across all materials via deduplicated
     *  texture indices in `GpuMaterial`. */
    static constexpr u32 InitialBindlessTextureCapacity = 4096;
    static constexpr u32 MaxBindlessTextures = 16384;

    /** Host-visible pool the per-frame material buffers are carved out of. */
    static constexpr u64 MaterialPoolBlockSize = 4ull * 1024 * 1024;

    /**
     * @brief Gets the singleton MaterialManager instance, creating it on first
     * use.
     *
     * @return MaterialManager& The singleton instance.
     */
    static MaterialManager &Get();
    /**
     * @brief Checks whether the singleton has been created.
     *
     * @return b8 True if the manager exists.
     */
    static b8 IsAlive() { return sInstance != nullptr; }
    /**
     * @brief Destroys the singleton MaterialManager instance.
     */
    static void Shutdown();

    /** Pool material data (uniforms/settings) is allocated from. */
    MemoryPool *GetMaterialPool();

    /**
     * @brief Allocates a GPU material slot for a new material.
     *
     * @param pipeline The pipeline the material belongs to.
     * @return u32 The assigned material index.
     */
    u32 RegisterMaterial(const Asset<Pipeline> &pipeline);
    /**
     * @brief Releases a GPU material slot.
     *
     * @param index The material index to release.
     */
    void UnregisterMaterial(u32 index);
    /**
     * @brief Updates the settings of a material and marks it for upload.
     *
     * @param index The material index.
     * @param settings The new material settings.
     */
    void SetMaterialSettings(u32 index, const MaterialSettings &settings);
    /**
     * @brief Binds a texture to a material slot.
     *
     * @param pipeline The pipeline the material belongs to.
     * @param index The material index.
     * @param binding The texture binding name.
     * @param texture The texture asset to bind.
     */
    void SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                    const std::string &binding, Asset<Texture> texture);

    /** Uploads pending material mutations into `frameIndex`'s SSBO and
     *  rebinds Set 0's `Materials` binding for `frameIndex` if that slot's
     *  buffer was created or grown. Must be called after the GPU fence for
     *  `frameIndex` has completed. */
    void SyncFrame(u32 frameIndex);

    /**
     * @brief Gets the number of registered materials.
     *
     * @return u32 The material count.
     */
    u32 GetMaterialCount() const {
        return static_cast<u32>(mGpuMaterials.size());
    }
    /**
     * @brief Gets the current material capacity.
     *
     * @return u32 The allocated material capacity.
     */
    u32 GetMaterialCapacity() const { return mMaterialCapacity; }
    /**
     * @brief Gets the per-frame material storage buffer for a frame.
     *
     * @param frameIndex The frame-in-flight index.
     * @return StorageBuffer<GpuMaterial>* The material buffer, or nullptr if
     * it does not exist.
     */
    StorageBuffer<GpuMaterial> *GetMaterialsBuffer(u32 frameIndex);
    /**
     * @brief Gets the generation of a frame's material buffer.
     *
     * @param frameIndex The frame-in-flight index.
     * @return u64 The buffer generation, bumped when the buffer is recreated.
     */
    u64 GetMaterialsBufferGeneration(u32 frameIndex) const;

    /**
     * @brief Gets the Set 0 descriptor set for a pipeline.
     *
     * @param pipeline The pipeline whose descriptor set is requested.
     * @return const std::shared_ptr<DescriptorSet>& The descriptor set, or
     * nullptr if none exists.
     */
    const std::shared_ptr<DescriptorSet> &
    GetDescriptorSet(const Asset<Pipeline> &pipeline) const;
    /**
     * @brief Gets or creates the Set 0 descriptor set for a pipeline.
     *
     * @param pipeline The pipeline whose descriptor set is requested.
     * @return std::shared_ptr<DescriptorSet> The descriptor set.
     */
    std::shared_ptr<DescriptorSet>
    GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline);

    /** Returns the Set 1 bindless texture array descriptor set (`uTextures[]`)
     *  for `pipeline`, or nullptr if the pipeline does not declare Set 1. */
    std::shared_ptr<DescriptorSet>
    GetOrCreateBindlessTextureSet(const Asset<Pipeline> &pipeline);
    /** Same as above for raw graphics pipelines not owned by AssetPool. */
    std::shared_ptr<DescriptorSet>
    GetOrCreateBindlessTextureSet(const Pipeline *pipeline);
    /** Same as above for compute pipelines declaring Set 1 (`uTextures[]`). */
    std::shared_ptr<DescriptorSet> GetOrCreateComputeBindlessTextureSet(
        const std::shared_ptr<ComputePipeline> &pipeline);

private:
    struct TextureSlotEntry {
        Asset<Texture> TextureAsset;
        u32 RefCount{0};
    };

    MaterialManager() = default;

    void EnsureFrameBuffers(u32 frameCount);
    void EnsureFallbackTexture();
    void MarkAllFramesDirty();

    u32 AcquireTextureSlot(Asset<Texture> texture);
    void ReleaseTextureSlot(u32 slot);
    void RecycleTextureSlot(u32 slot);
    void RecycleMaterialIndex(u32 index);
    void GrowBindlessTextureSets(u32 newCapacity);

    std::shared_ptr<DescriptorSet>
    CreateDescriptorSetFor(const Asset<Pipeline> &pipeline);
    std::shared_ptr<DescriptorSet>
    CreateBindlessTextureSetFor(const Asset<Pipeline> &pipeline);
    std::shared_ptr<DescriptorSet>
    CreateBindlessTextureSetFor(const Pipeline *pipeline);
    std::shared_ptr<DescriptorSet>
    CreateComputeBindlessTextureSetFor(const ComputePipeline *pipeline);

    std::shared_ptr<MemoryPool> mMaterialPool;

    // Set 0 per-pipeline descriptor sets (Materials SSBO + draw/camera
    // bindings).
    std::unordered_map<Asset<Pipeline>, std::shared_ptr<DescriptorSet>>
        mDescriptorSets;
    std::unordered_map<Asset<Pipeline>, std::vector<u64>>
        mBoundMaterialBufferGenerations;

    // Set 1 bindless texture descriptor sets (`uTextures[]`, count = 1,
    // UPDATE_AFTER_BIND + PARTIALLY_BOUND + VARIABLE_DESCRIPTOR_COUNT).
    std::unordered_map<Asset<Pipeline>, std::shared_ptr<DescriptorSet>>
        mBindlessTextureSets;
    std::unordered_map<const Pipeline *, std::shared_ptr<DescriptorSet>>
        mRawBindlessTextureSets;
    std::unordered_map<const ComputePipeline *, std::shared_ptr<DescriptorSet>>
        mComputeBindlessTextureSets;

    // Global deduplicated texture registry. Slot 0 is always reserved for
    // mFallbackWhiteTexture so unbound material channels sample safely.
    std::shared_ptr<Texture> mFallbackWhiteTexture;
    std::vector<TextureSlotEntry> mTextureSlots;
    std::unordered_map<const Texture *, u32> mTextureToSlot;
    std::vector<u32> mFreeTextureSlots;
    u32 mBindlessTextureCapacity{InitialBindlessTextureCapacity};

    // CPU mirror + per-frame GPU SSBOs (eliminates GPU write-while-reading
    // hazards and WaitIdle stalls on material growth).
    std::vector<GpuMaterial> mGpuMaterials;
    std::vector<std::shared_ptr<StorageBuffer<GpuMaterial>>> mMaterialsBuffers;
    std::vector<u8> mFrameDirty;
    std::vector<u64> mFrameBufferGenerations;
    u32 mMaterialCapacity{InitialMaterialCapacity};
    std::vector<u32> mFreeIndices;

    static MaterialManager *sInstance;
};
} // namespace SnowEngine
