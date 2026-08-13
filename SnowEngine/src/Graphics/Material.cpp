#include "Material.h"

namespace SnowEngine {
Material::Material(const std::shared_ptr<VkGraphicsPipeline> &pipeline,
                   uint32_t setIndex)
    : mPipeline(pipeline) {
    std::shared_ptr<VkCore> vkCore = Application::Get()->GraphicsCore();
    uint32_t count = Application::Get()->Surface()->ImageCount();

    mDescriptorSet =
        std::make_unique<VkDescriptorSet>(vkCore, mPipeline, setIndex, count);
}

void Material::Bind(VkCommandBuffer *commandBuffer) const {
    commandBuffer->BindDescriptorSet(mPipeline.get(), mDescriptorSet.get());
}

void Material::SetTexture(const std::string &binding, Asset<Texture> texture) {
    for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount(); i++) {
        texture->Bind(mDescriptorSet.get(), binding, i);
    }

    mBoundTextures[binding] = texture;
}
} // namespace SnowEngine