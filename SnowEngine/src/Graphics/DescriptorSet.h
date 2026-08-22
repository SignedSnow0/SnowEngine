#pragma once

#include "Core/Types.h"
#include "Graphics/Buffers.hpp"
#include "Graphics/Pipeline.h"
#include "Graphics/Texture.h"

namespace SnowEngine {
class DescriptorSet {
public:
    static DescriptorSet *Create(const Pipeline *pipeline, u32 setIndex,
                                 u32 count);
    static DescriptorSet *Create(const ComputePipeline *pipeline, u32 setIndex,
                                 u32 count);
    virtual ~DescriptorSet() = default;

    template <typename T>
    void BindUniformBuffer(u32 binding, const UniformBuffer<T> *buffer,
                           u32 frameIndex, u64 offset = 0,
                           u64 range = 0) const {
        BindUniformBuffer(binding, buffer->mImpl.get(), frameIndex, offset,
                          range);
    }
    template <typename T>
    void BindUniformBuffer(const std::string &name,
                           const UniformBuffer<T> *buffer, u32 frameIndex,
                           u64 offset = 0, u64 range = 0) const {
        BindUniformBuffer(name, buffer->mImpl.get(), frameIndex, offset, range);
    }

    virtual void BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                             ImageLayout layout = ImageLayout::Undefined,
                             u32 mipLevel = 0) const = 0;
    virtual void BindTexture(const std::string &binding, Texture *texture,
                             u32 frameIndex,
                             ImageLayout layout = ImageLayout::Undefined,
                             u32 mipLevel = 0) const = 0;

    virtual void BindImage(u32 binding, Image *image, u32 frameIndex,
                           ImageLayout layout = ImageLayout::Undefined,
                           u32 mipLevel = 0) const = 0;
    virtual void BindImage(const std::string &binding, Image *image,
                           u32 frameIndex,
                           ImageLayout layout = ImageLayout::Undefined,
                           u32 mipLevel = 0) const = 0;

protected:
    virtual void BindUniformBuffer(const std::string &binding,
                                   const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset = 0,
                                   u64 range = 0) const = 0;
    virtual void BindUniformBuffer(u32 binding, const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset = 0,
                                   u64 range = 0) const = 0;

    DescriptorSet() = default;
};
} // namespace SnowEngine