#pragma once

#include <optional>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class Pipeline;
class ComputePipeline;
class RayTracingPipeline;
class Texture;
class TopLevelAccelerationStructure;

class DescriptorSet {
public:
    static DescriptorSet *Create(const Pipeline *pipeline, u32 setIndex,
                                 u32 count, u32 maxVariableDescriptorCount = 0);
    static DescriptorSet *Create(const ComputePipeline *pipeline, u32 setIndex,
                                 u32 count, u32 maxVariableDescriptorCount = 0);
    static DescriptorSet *Create(const RayTracingPipeline *pipeline,
                                 u32 setIndex, u32 count,
                                 u32 maxVariableDescriptorCount = 0);
    virtual ~DescriptorSet() = default;

    template <typename T>
    void BindUniformBuffer(u32 binding, const UniformBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindUniformBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                          sizeof(T));
    }
    template <typename T>
    void BindUniformBuffer(const std::string &name,
                           const UniformBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindUniformBuffer(name, buffer->mImpl.get(), frameIndex, 0, sizeof(T));
    }

    template <typename T>
    void BindStorageBuffer(u32 binding, const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                          buffer->GetCapacity() * sizeof(T));
    }

    template <typename T>
    void BindStorageBuffer(const std::string &name,
                           const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(name, buffer->mImpl.get(), frameIndex, 0,
                          buffer->GetCapacity() * sizeof(T));
    }

    template <typename T>
    void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                           const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(binding, descriptorIndex, buffer->mImpl.get(),
                          frameIndex, 0, buffer->GetCapacity() * sizeof(T));
    }

    template <typename T>
    void BindStorageBuffer(const std::string &name, u32 descriptorIndex,
                           const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(name, descriptorIndex, buffer->mImpl.get(),
                          frameIndex, 0, buffer->GetCapacity() * sizeof(T));
    }

    virtual void
    BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;
    virtual void
    BindTexture(const std::string &binding, Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;

    virtual void
    BindTexture(u32 binding, u32 descriptorIndex, Texture *texture,
                u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;
    virtual void
    BindTexture(const std::string &binding, u32 descriptorIndex,
                Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;

    virtual void
    BindImage(u32 binding, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;
    virtual void
    BindImage(const std::string &binding, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;

    virtual void
    BindImage(u32 binding, u32 descriptorIndex, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;
    virtual void
    BindImage(const std::string &binding, u32 descriptorIndex, Image *image,
              u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;

    virtual void
    BindAccelerationStructure(u32 binding,
                              const TopLevelAccelerationStructure *accelerationStructure,
                              u32 frameIndex) const = 0;
    virtual void
    BindAccelerationStructure(const std::string &binding,
                              const TopLevelAccelerationStructure *accelerationStructure,
                              u32 frameIndex) const = 0;
    virtual void
    BindAccelerationStructure(u32 binding, u32 arrayElement,
                              const TopLevelAccelerationStructure *accelerationStructure,
                              u32 frameIndex) const = 0;
    virtual void
    BindAccelerationStructure(const std::string &binding, u32 arrayElement,
                              const TopLevelAccelerationStructure *accelerationStructure,
                              u32 frameIndex) const = 0;

protected:
    virtual void BindUniformBuffer(const std::string &binding,
                                   const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    virtual void BindUniformBuffer(u32 binding, const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;

    virtual void BindStorageBuffer(const std::string &binding,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    virtual void BindStorageBuffer(u32 binding, const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    virtual void BindStorageBuffer(const std::string &binding,
                                   u32 descriptorIndex,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    virtual void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;

    DescriptorSet() = default;
};
} // namespace SnowEngine