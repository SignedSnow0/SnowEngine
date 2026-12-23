#include "MaterialManager.h"

#include <algorithm>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/RenderDevice.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
MaterialManager *MaterialManager::sInstance{nullptr};

namespace {
u32 *ResolveMaterialTexSlot(GpuMaterial &mat, const std::string &binding) {
    if (binding == "uAlbedoMap") {
        return &mat.AlbedoTexIndex;
    }
    if (binding == "uNormalMap") {
        return &mat.NormalTexIndex;
    }
    if (binding == "uMetallicRoughnessMap") {
        return &mat.MetallicRoughnessTexIndex;
    }
    if (binding == "uAmbientOcclusionMap") {
        return &mat.AmbientOcclusionTexIndex;
    }
    if (binding == "uEmissionMap") {
        return &mat.EmissionTexIndex;
    }
    return nullptr;
}
} // namespace

MaterialManager &MaterialManager::Get() {
    if (!sInstance) {
        sInstance = new MaterialManager();
    }

    return *sInstance;
}

void MaterialManager::Shutdown() {
    delete sInstance;
    sInstance = nullptr;
}

MemoryPool *MaterialManager::GetMaterialPool() {
    if (!mMaterialPool) {
        mMaterialPool = MemoryPool::CreateDynamic(MaterialPoolBlockSize);
    }

    return mMaterialPool.get();
}

void MaterialManager::EnsureFallbackTexture() {
    if (mFallbackWhiteTexture) {
        return;
    }

    static constexpr u8 kWhitePixel[4] = {255, 255, 255, 255};
    mFallbackWhiteTexture = std::make_shared<Texture>(
        kWhitePixel, 1, 1, ImageFormat::R8G8B8A8_UNORM, 1,
        "BindlessFallbackWhite");
    if (mTextureSlots.empty()) {
        mTextureSlots.push_back(TextureSlotEntry{
            .TextureAsset = Asset<Texture>(),
            .RefCount = 1,
        });
    }
}

void MaterialManager::EnsureFrameBuffers(u32 frameCount) {
    if (frameCount == 0) {
        frameCount = 1;
    }

    if (mMaterialsBuffers.size() < frameCount) {
        const u32 oldSize = static_cast<u32>(mMaterialsBuffers.size());
        mMaterialsBuffers.resize(frameCount);
        mFrameDirty.resize(frameCount, 1);
        mFrameBufferGenerations.resize(frameCount, 0);

        for (u32 i = oldSize; i < frameCount; ++i) {
            mMaterialsBuffers[i] = std::shared_ptr<StorageBuffer<GpuMaterial>>(
                StorageBuffer<GpuMaterial>::Create(
                    mMaterialCapacity, GetMaterialPool(),
                    "MaterialsBuffer_" + std::to_string(i)));
            mFrameBufferGenerations[i] = 1;
            mFrameDirty[i] = 1;
        }
    }
}

void MaterialManager::MarkAllFramesDirty() {
    for (u8 &dirty : mFrameDirty) {
        dirty = 1;
    }
}

std::shared_ptr<DescriptorSet>
MaterialManager::GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline) {
    auto it = mDescriptorSets.find(pipeline);
    if (it != mDescriptorSets.end()) {
        return it->second;
    }

    auto descriptorSet = CreateDescriptorSetFor(pipeline);
    mDescriptorSets[pipeline] = descriptorSet;
    mBoundMaterialBufferGenerations[pipeline] = mFrameBufferGenerations;

    GetOrCreateBindlessTextureSet(pipeline);
    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::CreateDescriptorSetFor(const Asset<Pipeline> &pipeline) {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureFrameBuffers(imageCount);

    auto descriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), 0, imageCount));

    for (u32 i = 0; i < imageCount; i++) {
        descriptorSet->BindStorageBuffer("Materials",
                                         mMaterialsBuffers[i].get(), i);
    }

    return descriptorSet;
}

std::shared_ptr<DescriptorSet> MaterialManager::GetOrCreateBindlessTextureSet(
    const Asset<Pipeline> &pipeline) {
    if (!pipeline.IsValid() || !pipeline->HasDescriptorSet(1)) {
        return nullptr;
    }

    auto it = mBindlessTextureSets.find(pipeline);
    if (it != mBindlessTextureSets.end()) {
        return it->second;
    }

    auto descriptorSet = CreateBindlessTextureSetFor(pipeline);
    mBindlessTextureSets[pipeline] = descriptorSet;
    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::GetOrCreateBindlessTextureSet(const Pipeline *pipeline) {
    if (!pipeline || !pipeline->HasDescriptorSet(1)) {
        return nullptr;
    }

    auto it = mRawBindlessTextureSets.find(pipeline);
    if (it != mRawBindlessTextureSets.end()) {
        return it->second;
    }

    auto descriptorSet = CreateBindlessTextureSetFor(pipeline);
    mRawBindlessTextureSets[pipeline] = descriptorSet;
    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::GetOrCreateComputeBindlessTextureSet(
    const std::shared_ptr<ComputePipeline> &pipeline) {
    if (!pipeline || !pipeline->HasDescriptorSet(1)) {
        return nullptr;
    }

    auto it = mComputeBindlessTextureSets.find(pipeline.get());
    if (it != mComputeBindlessTextureSets.end()) {
        return it->second;
    }

    auto descriptorSet = CreateComputeBindlessTextureSetFor(pipeline.get());
    mComputeBindlessTextureSets[pipeline.get()] = descriptorSet;
    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::CreateBindlessTextureSetFor(const Asset<Pipeline> &pipeline) {
    return CreateBindlessTextureSetFor(pipeline.Get());
}

std::shared_ptr<DescriptorSet>
MaterialManager::CreateBindlessTextureSetFor(const Pipeline *pipeline) {
    EnsureFallbackTexture();

    // Single persistent bindless texture descriptor set (UPDATE_AFTER_BIND +
    // PARTIALLY_BOUND + VARIABLE_DESCRIPTOR_COUNT). Slots are only recycled
    // after GPU completion via EnqueueDeletion, so updating newly allocated
    // slots never races with in-flight frames.
    auto descriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline, 1, 1, mBindlessTextureCapacity));

    if (descriptorSet->HasBinding("uTextures")) {
        descriptorSet->BindTexture("uTextures", 0, mFallbackWhiteTexture.get(),
                                   0, ImageLayout::ShaderReadOnly);
        for (u32 slot = 1; slot < mTextureSlots.size(); ++slot) {
            if (mTextureSlots[slot].RefCount > 0 &&
                mTextureSlots[slot].TextureAsset.IsValid()) {
                descriptorSet->BindTexture(
                    "uTextures", slot, mTextureSlots[slot].TextureAsset.Get(),
                    0, ImageLayout::ShaderReadOnly);
            }
        }
    }

    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::CreateComputeBindlessTextureSetFor(
    const ComputePipeline *pipeline) {
    EnsureFallbackTexture();

    auto descriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline, 1, 1, mBindlessTextureCapacity));

    if (descriptorSet->HasBinding("uTextures")) {
        descriptorSet->BindTexture("uTextures", 0, mFallbackWhiteTexture.get(),
                                   0, ImageLayout::ShaderReadOnly);
        for (u32 slot = 1; slot < mTextureSlots.size(); ++slot) {
            if (mTextureSlots[slot].RefCount > 0 &&
                mTextureSlots[slot].TextureAsset.IsValid()) {
                descriptorSet->BindTexture(
                    "uTextures", slot, mTextureSlots[slot].TextureAsset.Get(),
                    0, ImageLayout::ShaderReadOnly);
            }
        }
    }

    return descriptorSet;
}

void MaterialManager::GrowBindlessTextureSets(u32 newCapacity) {
    newCapacity = std::min(newCapacity, MaxBindlessTextures);
    if (newCapacity <= mBindlessTextureCapacity) {
        return;
    }

    LOG_INFO("MaterialManager: growing bindless texture table from {} to {}.",
             mBindlessTextureCapacity, newCapacity);

    if (const auto &app = Application::Get()) {
        app->WaitGpuIdle();
    }

    mBindlessTextureCapacity = newCapacity;
    for (auto &[pipeline, descriptorSet] : mBindlessTextureSets) {
        descriptorSet = CreateBindlessTextureSetFor(pipeline);
    }
    for (auto &[pipeline, descriptorSet] : mRawBindlessTextureSets) {
        descriptorSet = CreateBindlessTextureSetFor(pipeline);
    }
    for (auto &[pipeline, descriptorSet] : mComputeBindlessTextureSets) {
        descriptorSet = CreateComputeBindlessTextureSetFor(pipeline);
    }
}

u32 MaterialManager::AcquireTextureSlot(Asset<Texture> texture) {
    EnsureFallbackTexture();

    Texture *rawPtr = texture.Get();
    if (!rawPtr) {
        return 0;
    }

    if (auto it = mTextureToSlot.find(rawPtr); it != mTextureToSlot.end()) {
        const u32 slot = it->second;
        mTextureSlots[slot].RefCount++;
        return slot;
    }

    u32 slot = 0;
    if (!mFreeTextureSlots.empty()) {
        slot = mFreeTextureSlots.back();
        mFreeTextureSlots.pop_back();
    } else {
        slot = static_cast<u32>(mTextureSlots.size());
        if (slot >= mBindlessTextureCapacity) {
            if (mBindlessTextureCapacity >= MaxBindlessTextures) {
                LOG_ERROR("MaterialManager: exceeded maximum bindless texture "
                          "slots ({}); falling back to slot 0.",
                          MaxBindlessTextures);
                return 0;
            }
            GrowBindlessTextureSets(mBindlessTextureCapacity * 2);
        }
        mTextureSlots.emplace_back();
    }

    mTextureSlots[slot].TextureAsset = texture;
    mTextureSlots[slot].RefCount = 1;
    mTextureToSlot[rawPtr] = slot;

    for (const auto &[pipeline, descriptorSet] : mBindlessTextureSets) {
        (void)pipeline;
        if (descriptorSet && descriptorSet->HasBinding("uTextures")) {
            descriptorSet->BindTexture("uTextures", slot, rawPtr, 0,
                                       ImageLayout::ShaderReadOnly);
        }
    }
    for (const auto &[pipeline, descriptorSet] : mRawBindlessTextureSets) {
        (void)pipeline;
        if (descriptorSet && descriptorSet->HasBinding("uTextures")) {
            descriptorSet->BindTexture("uTextures", slot, rawPtr, 0,
                                       ImageLayout::ShaderReadOnly);
        }
    }
    for (const auto &[pipeline, descriptorSet] : mComputeBindlessTextureSets) {
        (void)pipeline;
        if (descriptorSet && descriptorSet->HasBinding("uTextures")) {
            descriptorSet->BindTexture("uTextures", slot, rawPtr, 0,
                                       ImageLayout::ShaderReadOnly);
        }
    }

    return slot;
}

void MaterialManager::ReleaseTextureSlot(u32 slot) {
    if (slot == 0 || slot >= mTextureSlots.size()) {
        return;
    }

    TextureSlotEntry &entry = mTextureSlots[slot];
    if (entry.RefCount == 0) {
        return;
    }

    entry.RefCount--;
    if (entry.RefCount > 0) {
        return;
    }

    if (const Texture *rawPtr = entry.TextureAsset.Get()) {
        mTextureToSlot.erase(rawPtr);
    }

    Asset<Texture> oldTexture = std::move(entry.TextureAsset);
    entry.TextureAsset = Asset<Texture>();

    if (const auto &app = Application::Get();
        app && app->GetRenderDevice() && app->GetCommandBuffer()) {
        const u32 frameIndex = app->GetCommandBuffer()->GetCurrentFrameIndex();
        app->GetRenderDevice()->EnqueueDeletion(
            frameIndex, [oldTex = std::move(oldTexture), slot]() mutable {
                oldTex = Asset<Texture>();
                if (MaterialManager::IsAlive()) {
                    MaterialManager::Get().RecycleTextureSlot(slot);
                }
            });
    } else {
        mFreeTextureSlots.push_back(slot);
    }
}

void MaterialManager::RecycleTextureSlot(u32 slot) {
    if (slot == 0 || slot >= mTextureSlots.size()) {
        return;
    }
    mFreeTextureSlots.push_back(slot);
}

void MaterialManager::RecycleMaterialIndex(u32 index) {
    if (index >= mGpuMaterials.size()) {
        return;
    }
    if (std::find(mFreeIndices.begin(), mFreeIndices.end(), index) ==
        mFreeIndices.end()) {
        mFreeIndices.push_back(index);
    }
}

StorageBuffer<GpuMaterial> *
MaterialManager::GetMaterialsBuffer(u32 frameIndex) {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureFrameBuffers(imageCount);
    const u32 slot = frameIndex % static_cast<u32>(mMaterialsBuffers.size());
    return mMaterialsBuffers[slot].get();
}

u64 MaterialManager::GetMaterialsBufferGeneration(u32 frameIndex) const {
    if (mFrameBufferGenerations.empty()) {
        return 0;
    }
    return mFrameBufferGenerations[frameIndex % mFrameBufferGenerations.size()];
}

void MaterialManager::SyncFrame(u32 frameIndex) {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureFrameBuffers(imageCount);
    if (frameIndex >= mMaterialsBuffers.size()) {
        return;
    }

    auto &buffer = mMaterialsBuffers[frameIndex];
    const u32 count = static_cast<u32>(mGpuMaterials.size());
    b8 reallocated = false;

    if (count > buffer->GetCapacity()) {
        u32 newCapacity =
            std::max(buffer->GetCapacity(), InitialMaterialCapacity);
        while (newCapacity < count) {
            newCapacity *= 2;
        }
        mMaterialCapacity = std::max(mMaterialCapacity, newCapacity);

        // Only this frame slot's buffer is replaced, and SyncFrame runs after
        // WaitForFrame(frameIndex) has guaranteed the GPU is done with it —
        // no global WaitIdle() stall is needed.
        buffer = std::shared_ptr<StorageBuffer<GpuMaterial>>(
            StorageBuffer<GpuMaterial>::Create(newCapacity, GetMaterialPool(),
                                               "MaterialsBuffer_" +
                                                   std::to_string(frameIndex)));
        mFrameBufferGenerations[frameIndex]++;
        mFrameDirty[frameIndex] = 1;
        reallocated = true;
    }

    if (mFrameDirty[frameIndex]) {
        if (count > 0) {
            buffer->Update(mGpuMaterials.data(), 0, count);
        }
        mFrameDirty[frameIndex] = 0;
    }

    const u64 gen = mFrameBufferGenerations[frameIndex];
    for (auto &[pipeline, descriptorSet] : mDescriptorSets) {
        auto &boundGens = mBoundMaterialBufferGenerations[pipeline];
        if (boundGens.size() < mMaterialsBuffers.size()) {
            boundGens.resize(mMaterialsBuffers.size(), 0);
        }
        if (reallocated || boundGens[frameIndex] != gen) {
            descriptorSet->BindStorageBuffer("Materials", buffer.get(),
                                             frameIndex);
            boundGens[frameIndex] = gen;
        }
    }
}

u32 MaterialManager::RegisterMaterial(const Asset<Pipeline> &pipeline) {
    GetOrCreateDescriptorSet(pipeline);

    const GpuMaterial defaultMat{};

    if (!mFreeIndices.empty()) {
        const u32 index = mFreeIndices.back();
        mFreeIndices.pop_back();
        mGpuMaterials[index] = defaultMat;
        MarkAllFramesDirty();
        return index;
    }

    const u32 index = static_cast<u32>(mGpuMaterials.size());
    mGpuMaterials.push_back(defaultMat);
    if (mGpuMaterials.size() > mMaterialCapacity) {
        while (mMaterialCapacity < mGpuMaterials.size()) {
            mMaterialCapacity *= 2;
        }
    }
    MarkAllFramesDirty();
    return index;
}

void MaterialManager::UnregisterMaterial(u32 index) {
    if (index >= mGpuMaterials.size()) {
        return;
    }

    GpuMaterial &mat = mGpuMaterials[index];
    const u32 slotsToRelease[5] = {
        mat.AlbedoTexIndex,
        mat.NormalTexIndex,
        mat.MetallicRoughnessTexIndex,
        mat.AmbientOcclusionTexIndex,
        mat.EmissionTexIndex,
    };
    mat = GpuMaterial{};
    MarkAllFramesDirty();

    for (u32 slot : slotsToRelease) {
        if (slot != 0) {
            ReleaseTextureSlot(slot);
        }
    }

    // Defer recycling the material slot index until in-flight GPU frames
    // finish reading the old material record.
    if (const auto &app = Application::Get();
        app && app->GetRenderDevice() && app->GetCommandBuffer()) {
        const u32 frameIndex = app->GetCommandBuffer()->GetCurrentFrameIndex();
        app->GetRenderDevice()->EnqueueDeletion(frameIndex, [index]() {
            if (MaterialManager::IsAlive()) {
                MaterialManager::Get().RecycleMaterialIndex(index);
            }
        });
    } else {
        RecycleMaterialIndex(index);
    }
}

void MaterialManager::SetMaterialSettings(u32 index,
                                          const MaterialSettings &settings) {
    if (index >= mGpuMaterials.size()) {
        LOG_WARNING("Trying to update material settings for invalid "
                    "material index {}.",
                    index);
        return;
    }

    GpuMaterial &mat = mGpuMaterials[index];
    mat.Color = settings.Color;
    mat.MetallicFactor = settings.MetallicFactor;
    mat.EmissiveColor = settings.EmissiveColor;
    mat.RoughnessFactor = settings.RoughnessFactor;
    mat.EmissiveFactor = settings.EmissiveFactor;
    mat.AlphaCutoff = settings.AlphaCutoff;
    mat.Opacity = settings.Opacity;
    mat.IOR = settings.IOR;
    mat.Flags = (static_cast<u32>(settings.AlphaMode) &
                 kMaterialFlagAlphaModeMask) |
                (settings.DoubleSided ? kMaterialFlagDoubleSided : 0u);
    MarkAllFramesDirty();
}

void MaterialManager::SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                                 const std::string &binding,
                                 Asset<Texture> texture) {
    if (!texture.IsValid()) {
        LOG_WARNING("Trying to set an invalid texture for binding '{}'.",
                    binding);
        return;
    }

    if (index >= mGpuMaterials.size()) {
        LOG_WARNING("Trying to set texture '{}' for invalid material index {}.",
                    binding, index);
        return;
    }

    GetOrCreateDescriptorSet(pipeline);

    u32 *slotField = ResolveMaterialTexSlot(mGpuMaterials[index], binding);
    if (!slotField) {
        LOG_WARNING("Unknown material texture binding '{}'.", binding);
        return;
    }

    // Acquire the new slot before releasing the old one so rebinding the exact
    // same texture keeps refCount > 0 and performs zero descriptor churn.
    const u32 newSlot = AcquireTextureSlot(texture);
    const u32 oldSlot = *slotField;
    *slotField = newSlot;

    if (oldSlot != 0) {
        ReleaseTextureSlot(oldSlot);
    }

    MarkAllFramesDirty();
}

const std::shared_ptr<DescriptorSet> &
MaterialManager::GetDescriptorSet(const Asset<Pipeline> &pipeline) const {
    static const std::shared_ptr<DescriptorSet> nullDescriptorSet;

    auto it = mDescriptorSets.find(pipeline);
    if (it == mDescriptorSets.end()) {
        return nullDescriptorSet;
    }

    return it->second;
}
} // namespace SnowEngine
