#include "MaterialManager.h"

#include <cstddef>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Surface.h"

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

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    auto descriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), 0, imageCount, MaxMaterials));

    if (!mMaterialsBuffer) {
        mMaterialsBuffer = std::shared_ptr<StorageBuffer<MaterialSettings>>(
            StorageBuffer<MaterialSettings>::Create(
                MaxMaterials, GetMaterialPool(), "MaterialsBuffer"));
    }

    for (u32 i = 0; i < imageCount; i++) {
        descriptorSet->BindStorageBuffer("Materials", mMaterialsBuffer.get(),
                                         i);
    }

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

StorageBuffer<MaterialSettings> *MaterialManager::GetMaterialsBuffer() {
    if (!mMaterialsBuffer) {
        mMaterialsBuffer = std::shared_ptr<StorageBuffer<MaterialSettings>>(
            StorageBuffer<MaterialSettings>::Create(
                MaxMaterials, GetMaterialPool(), "MaterialsBuffer"));
    }
    return mMaterialsBuffer.get();
}

u32 MaterialManager::RegisterMaterial(const Asset<Pipeline> &pipeline) {
    GetOrCreateDescriptorSet(pipeline);

    if (mMaterialCount >= MaxMaterials) {
        LOG_WARNING("MaterialManager has reached its maximum material "
                    "count ({}).",
                    MaxMaterials);
        return 0;
    }

    auto settings = MaterialSettings{};

    u32 index = mMaterialCount++;
    mMaterialsBuffer->Update(&settings, index);

    return index;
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