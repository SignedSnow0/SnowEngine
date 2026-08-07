#include "Material.h"

namespace SnowEngine {
Material::Material(VkGraphicsPipeline *pipeline, uint32_t setIndex)
    : mPipeline(pipeline) {
    VkCore *vkCore = Application::Get()->GraphicsCore();
    uint32_t count = Application::Get()->Surface()->ImageCount();

    mDescriptorSet = new VkDescriptorSet(vkCore, mPipeline, setIndex, count);
}

Material::~Material() { delete mDescriptorSet; }

void Material::Bind(VkCommandBuffer *commandBuffer) const {
    commandBuffer->BindDescriptorSet(mPipeline, mDescriptorSet);
}

void Material::SetTexture(const std::string &binding, Texture *texture) {
    for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount(); i++) {
        texture->Bind(mDescriptorSet, binding, i);
    }
}
} // namespace SnowEngine