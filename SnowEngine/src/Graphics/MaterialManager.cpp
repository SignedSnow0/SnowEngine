#include "MaterialManager.h"

#include <cstddef>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Surface.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
MaterialManager *MaterialManager::sInstance{nullptr};

MaterialManager &MaterialManager::Get() {
    if (!sInstance) {
        sInstance = new MaterialManager();
    }

    return *sInstance;
}

MemoryPool *MaterialManager::GetMaterialPool() {
    if (!mMaterialPool) {
        mMaterialPool = MemoryPool::CreateDynamic(MaterialPoolBlockSize);
    }

    return mMaterialPool.get();
}

std::shared_ptr<DescriptorSet>
MaterialManager::GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline) {
    auto it = mDescriptorSets.find(pipeline);
    if (it != mDescriptorSets.end()) {
        return it->second;
    }

    auto descriptorSet = CreateDescriptorSetFor(pipeline);

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    for (auto &[index, bindings] : mTextures) {
        for (auto &[binding, texture] : bindings) {
            if (!descriptorSet->HasBinding(binding)) {
                continue;
            }
            for (u32 i = 0; i < imageCount; i++) {
                descriptorSet->BindTexture(binding, index, texture.Get(), i);
            }
        }
    }

    mDescriptorSets[pipeline] = descriptorSet;
    return descriptorSet;
}

std::shared_ptr<DescriptorSet>
MaterialManager::CreateDescriptorSetFor(const Asset<Pipeline> &pipeline) {
    GetMaterialsBuffer();

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    // The per-material texture slots live in variable descriptor bindings
    // whose count is fixed when the set is allocated, so the set is created
    // with the current capacity and recreated on growth (GrowMaterials).
    auto descriptorSet = std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
        pipeline.Get(), 0, imageCount, mMaterialCapacity));

    for (u32 i = 0; i < imageCount; i++) {
        descriptorSet->BindStorageBuffer("Materials", mMaterialsBuffer.get(),
                                         i);
    }

    return descriptorSet;
}

StorageBuffer<MaterialSettings> *MaterialManager::GetMaterialsBuffer() {
    if (!mMaterialsBuffer) {
        mMaterialsBuffer = std::shared_ptr<StorageBuffer<MaterialSettings>>(
            StorageBuffer<MaterialSettings>::Create(
                mMaterialCapacity, GetMaterialPool(), "MaterialsBuffer"));
    }
    return mMaterialsBuffer.get();
}

u32 MaterialManager::RegisterMaterial(const Asset<Pipeline> &pipeline) {
    if (mMaterialCount >= mMaterialCapacity) {
        GrowMaterials();
    }

    GetOrCreateDescriptorSet(pipeline);

    auto settings = MaterialSettings{};

    u32 index = mMaterialCount++;
    // PushBack appends at the buffer's element count and keeps it in sync
    // with the registered materials, so GrowMaterials's Resize preserves
    // every registered setting.
    mMaterialsBuffer->PushBack(&settings);

    return index;
}

void MaterialManager::GrowMaterials() {
    u32 newCapacity = mMaterialCapacity * 2;
    LOG_INFO("MaterialManager: growing material capacity from {} to {}.",
             mMaterialCapacity, newCapacity);

    // Reallocates in the material pool (falling back to dedicated memory if
    // the pool cannot serve the larger size) and preserves the registered
    // settings with a GPU copy.
    mMaterialsBuffer->Resize(newCapacity);
    mMaterialCapacity = newCapacity;

    // The descriptor sets hold the per-material texture slots in variable
    // bindings whose count cannot grow in place, so every set is recreated
    // at the new capacity. Frames recorded before the growth may still
    // reference the old sets, so the device is idled first to guarantee they
    // are no longer in use when their pools are destroyed.
    Application::Get()->GetGraphicsCore()->WaitIdle();

    for (auto &[pipeline, descriptorSet] : mDescriptorSets) {
        descriptorSet = CreateDescriptorSetFor(pipeline);
    }

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    for (auto &[index, bindings] : mTextures) {
        for (auto &[binding, texture] : bindings) {
            for (const auto &[pipeline, descriptorSet] : mDescriptorSets) {
                (void)pipeline;
                if (!descriptorSet->HasBinding(binding)) {
                    continue;
                }
                for (u32 i = 0; i < imageCount; i++) {
                    descriptorSet->BindTexture(binding, index, texture.Get(),
                                               i);
                }
            }
        }
    }
}

void MaterialManager::SetMaterialSettings(u32 index,
                                          const MaterialSettings &settings) {
    if (index >= mMaterialCount) {
        LOG_WARNING("Trying to update material settings for invalid "
                    "material index {}.",
                    index);
        return;
    }

    mMaterialsBuffer->Update(&settings, index);
}

void MaterialManager::SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                                 const std::string &binding,
                                 Asset<Texture> texture) {
    auto it = mDescriptorSets.find(pipeline);
    if (it == mDescriptorSets.end()) {
        LOG_WARNING("Trying to set texture for a material with an unregistered "
                    "pipeline.");
        return;
    }

    mTextures[index][binding] = texture;

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    for (const auto &[descriptorPipeline, descriptorSet] : mDescriptorSets) {
        (void)descriptorPipeline;
        if (!descriptorSet->HasBinding(binding)) {
            continue;
        }
        for (u32 i = 0; i < imageCount; i++) {
            descriptorSet->BindTexture(binding, index, texture.Get(), i);
        }
    }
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