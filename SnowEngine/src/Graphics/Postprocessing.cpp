#include "PostProcessing.h"

#include "Core/AssetLoader.h"

namespace SnowEngine {
BloomPass::BloomPass(u32 mipLevels) : mBloomMipLevels(mipLevels) {
    Asset<Shader> bloomDownsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomDownsample.comp", ShaderStage::Compute);
    Asset<Shader> bloomUpsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomUpsample.comp", ShaderStage::Compute);

    mBloomDownsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomDownsampleShader));
    mBloomUpsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomUpsampleShader));
}

void BloomPass::SetSceneTextures(
    const std::vector<std::shared_ptr<Texture>> &sceneTextures, uvec2 size) {
    mSceneTextures = sceneTextures;
    mSize = size;

    u32 imageCount = mSceneTextures.size();

    mBloomDownsampleDescriptorSets.resize(imageCount);
    mBloomUpsampleDescriptorSets.resize(imageCount);
    mBloomTextures.resize(imageCount);

    for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
        mBloomDownsampleDescriptorSets[frameIndex].resize(mBloomMipLevels);
        mBloomUpsampleDescriptorSets[frameIndex].resize(mBloomMipLevels - 1);

        std::shared_ptr<Image> bloomImage = std::shared_ptr<Image>(
            Image::Create(size.x, size.y, ImageFormat::R16G16B16A16_SFLOAT,
                          ImageLayout::General, 1, mBloomMipLevels, true));
        mBloomTextures[frameIndex] =
            std::shared_ptr<Texture>(new Texture(std::move(bloomImage)));

        for (u32 mip = 0; mip < mBloomMipLevels; mip++) {
            std::shared_ptr<DescriptorSet> &descriptorSet =
                mBloomDownsampleDescriptorSets[frameIndex][mip];

            descriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    mBloomDownsamplePipeline.get(), 0,
                    Application::Get()->GetSurface()->GetImageCount()));

            if (mip == 0) {
                descriptorSet->BindTexture(
                    "uSourceTexture", mSceneTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly);
            } else {
                descriptorSet->BindTexture(
                    "uSourceTexture", mBloomTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly, mip - 1);
            }

            descriptorSet->BindImage("uOutputImage",
                                     mBloomTextures[frameIndex]->GetImage(),
                                     frameIndex, ImageLayout::General, mip);
        }

        for (u32 mip = mBloomMipLevels - 1; mip > 0; mip--) {
            u32 targetMip = mip - 1;
            std::shared_ptr<DescriptorSet> &descriptorSet =
                mBloomUpsampleDescriptorSets[frameIndex][targetMip];

            descriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    mBloomUpsamplePipeline.get(), 0,
                    Application::Get()->GetSurface()->GetImageCount()));

            descriptorSet->BindTexture(
                "uLowerMipTexture", mBloomTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly, mip);

            descriptorSet->BindImage(
                "uTargetMipImage", mBloomTextures[frameIndex]->GetImage(),
                frameIndex, ImageLayout::General, targetMip);
        }
    }
}

void BloomPass::Render(const std::shared_ptr<CommandBuffer> &commandBuffer) {
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    mSceneTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    mBloomDownsamplePipeline->Bind(commandBuffer);

    for (u32 mipLevel = 0; mipLevel < mBloomMipLevels; mipLevel++) {
        u32 currentWidth = std::max(1u, mSize.x >> mipLevel);
        u32 currentHeight = std::max(1u, mSize.y >> mipLevel);

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, mipLevel, 1);

        u32 groupCountX = (currentWidth + 15) / 16;
        u32 groupCountY = (currentHeight + 15) / 16;

        struct DownSampleSettings {
            i32 uMipLevel;
            f32 treshold;
        } settings;
        settings.uMipLevel = static_cast<i32>(mipLevel);
        settings.treshold = mBloomSettings.Threshold;

        mBloomDownsamplePipeline->PushConstant(
            commandBuffer, "settings", &settings, sizeof(DownSampleSettings));
        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomDownsampleDescriptorSets[frameIndex][mipLevel];
        mBloomDownsamplePipeline->BindDescriptorSet(commandBuffer,
                                                    descriptorSet);

        mBloomDownsamplePipeline->Dispatch(commandBuffer,
                                           {groupCountX, groupCountY});

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, mipLevel, 1);
    }

    mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    mBloomUpsamplePipeline->Bind(commandBuffer);

    for (u32 mipLevel = mBloomMipLevels - 1; mipLevel > 0; mipLevel--) {
        u32 targetMip = mipLevel - 1;
        u32 targetWidth = mSize.x >> targetMip;
        u32 targetHeight = mSize.y >> targetMip;

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, targetMip, 1);

        u32 groupCountX = (targetWidth + 15) / 16;
        u32 groupCountY = (targetHeight + 15) / 16;

        struct UpSampleSettings {
            uvec2 uFilterRadius;
        } settings;
        f32 aspectRatio = static_cast<f32>(targetWidth) / targetHeight;
        settings.uFilterRadius.x = mBloomSettings.Radius * aspectRatio;
        settings.uFilterRadius.y = mBloomSettings.Radius;

        mBloomUpsamplePipeline->PushConstant(
            commandBuffer, "settings", &settings, sizeof(UpSampleSettings));
        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomUpsampleDescriptorSets[frameIndex][targetMip];
        mBloomUpsamplePipeline->BindDescriptorSet(commandBuffer, descriptorSet);

        mBloomUpsamplePipeline->Dispatch(commandBuffer,
                                         {groupCountX, groupCountY});

        mBloomTextures[frameIndex]->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, targetMip, 1);
    }
}
} // namespace SnowEngine