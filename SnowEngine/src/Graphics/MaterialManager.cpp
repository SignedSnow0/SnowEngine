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

std::shared_ptr<DescriptorSet>
MaterialManager::GetOrCreateDescriptorSet(const Asset<Pipeline> &pipeline,
                                          b8 isPbr) {
    auto it = mDescriptorSets.find(pipeline);
    if (it != mDescriptorSets.end()) {
        return it->second;
    }

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    auto descriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline.Get(), 0, imageCount, MaxMaterials));

    if (isPbr) {
        if (!mPbrMaterialsBuffer) {
            mPbrMaterialsBuffer =
                std::shared_ptr<StorageBuffer<PbrMaterialSettings>>(
                    StorageBuffer<PbrMaterialSettings>::Create(MaxMaterials));
        }

        for (u32 i = 0; i < imageCount; i++) {
            descriptorSet->BindStorageBuffer("Materials",
                                             mPbrMaterialsBuffer.get(), i);
        }
    } else {
        if (!mDefaultMaterialsBuffer) {
            mDefaultMaterialsBuffer =
                std::shared_ptr<StorageBuffer<DefaultMaterialSettings>>(
                    StorageBuffer<DefaultMaterialSettings>::Create(
                        MaxMaterials));
        }

        for (u32 i = 0; i < imageCount; i++) {
            descriptorSet->BindStorageBuffer("Materials",
                                             mDefaultMaterialsBuffer.get(), i);
        }
    }

    mDescriptorSets[pipeline] = descriptorSet;
    return descriptorSet;
}

u32 MaterialManager::RegisterMaterial(const Asset<Pipeline> &pipeline,
                                      b8 isPbr) {
    GetOrCreateDescriptorSet(pipeline, isPbr);

    if (isPbr) {
        if (mPbrMaterialCount >= MaxMaterials) {
            LOG_WARNING("MaterialManager has reached its maximum PBR material "
                        "count ({}).",
                        MaxMaterials);
            return 0;
        }

        auto settings = PbrMaterialSettings{};

        u32 index = mPbrMaterialCount++;
        mPbrMaterialsBuffer->Update(&settings, index);

        return index;
    }

    if (mDefaultMaterialCount >= MaxMaterials) {
        LOG_WARNING("MaterialManager has reached its maximum default material "
                    "count ({}).",
                    MaxMaterials);
        return 0;
    }

    auto settings = DefaultMaterialSettings{};

    u32 index = mDefaultMaterialCount++;
    mDefaultMaterialsBuffer->Update(&settings, index);

    return index;
}

void MaterialManager::SetPbrMaterialSettings(
    u32 index, const PbrMaterialSettings &settings) {
    if (index >= mPbrMaterialCount) {
        LOG_WARNING("Trying to update PBR material settings for invalid "
                    "material index {}.",
                    index);
        return;
    }

    mPbrMaterialsBuffer->Update(&settings, index);
}

void MaterialManager::SetDefaultMaterialSettings(
    u32 index, const DefaultMaterialSettings &settings) {
    if (index >= mDefaultMaterialCount) {
        LOG_WARNING("Trying to update default material settings for invalid "
                    "material index {}.",
                    index);
        return;
    }

    mDefaultMaterialsBuffer->Update(&settings, index);
}

void MaterialManager::SetTexture(const Asset<Pipeline> &pipeline, u32 index,
                                 const std::string &binding, Texture *texture) {
    auto it = mDescriptorSets.find(pipeline);
    if (it == mDescriptorSets.end()) {
        LOG_WARNING("Trying to set texture for a material with an unregistered "
                    "pipeline.");
        return;
    }

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    for (u32 i = 0; i < imageCount; i++) {
        it->second->BindTexture(binding, index, texture, i);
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