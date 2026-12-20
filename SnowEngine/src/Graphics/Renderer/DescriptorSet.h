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

/**
 * @brief Backend-agnostic descriptor set used to bind buffers, textures,
 * images, and acceleration structures to pipelines.
 */
class DescriptorSet {
public:
    /**
     * @brief Creates a descriptor set for a graphics pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    static DescriptorSet *Create(const Pipeline *pipeline, u32 setIndex,
                                 u32 count, u32 maxVariableDescriptorCount = 0);
    /**
     * @brief Creates a descriptor set for a compute pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    static DescriptorSet *Create(const ComputePipeline *pipeline, u32 setIndex,
                                 u32 count, u32 maxVariableDescriptorCount = 0);
    /**
     * @brief Creates a descriptor set for a ray tracing pipeline.
     *
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     * @return DescriptorSet* The created descriptor set.
     */
    static DescriptorSet *Create(const RayTracingPipeline *pipeline,
                                 u32 setIndex, u32 count,
                                 u32 maxVariableDescriptorCount = 0);
    /** @brief Releases the descriptor set resources. */
    virtual ~DescriptorSet() = default;

    /**
     * @brief Binds a uniform buffer at a numeric binding.
     *
     * @tparam T The uniform data type.
     * @param binding The descriptor binding index.
     * @param buffer The uniform buffer to bind.
     * @param frameIndex The frame-in-flight index.
     */
    template <typename T>
    void BindUniformBuffer(u32 binding, const UniformBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindUniformBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                          sizeof(T));
    }
    /**
     * @brief Binds a uniform buffer at a named binding.
     *
     * @tparam T The uniform data type.
     * @param name The descriptor binding name.
     * @param buffer The uniform buffer to bind.
     * @param frameIndex The frame-in-flight index.
     */
    template <typename T>
    void BindUniformBuffer(const std::string &name,
                           const UniformBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindUniformBuffer(name, buffer->mImpl.get(), frameIndex, 0, sizeof(T));
    }

    /**
     * @brief Binds a storage buffer at a numeric binding.
     *
     * @tparam T The storage element type.
     * @param binding The descriptor binding index.
     * @param buffer The storage buffer to bind.
     * @param frameIndex The frame-in-flight index.
     */
    template <typename T>
    void BindStorageBuffer(u32 binding, const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                          buffer->GetCapacity() * sizeof(T));
    }

    /**
     * @brief Binds a storage buffer at a named binding.
     *
     * @tparam T The storage element type.
     * @param name The descriptor binding name.
     * @param buffer The storage buffer to bind.
     * @param frameIndex The frame-in-flight index.
     */
    template <typename T>
    void BindStorageBuffer(const std::string &name,
                           const StorageBuffer<T> *buffer,
                           u32 frameIndex) const {
        BindStorageBuffer(name, buffer->mImpl.get(), frameIndex, 0,
                          buffer->GetCapacity() * sizeof(T));
    }

    /**
     * @brief Binds a sub-range of a storage buffer at a numeric binding.
     *
     * @tparam T The storage element type.
     * @param binding The descriptor binding index.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer to bind.
     * @param frameIndex The frame-in-flight index.
     * @param offsetElements The first element to bind.
     * @param countElements The number of elements; 0 binds to capacity.
     */
    template <typename T>
    void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                           const StorageBuffer<T> *buffer, u32 frameIndex,
                           u64 offsetElements = 0,
                           u64 countElements = 0) const {
        if (countElements == 0) {
            countElements = buffer->GetCapacity() - offsetElements;
        }

        BindStorageBuffer(binding, descriptorIndex, buffer->mImpl.get(),
                          frameIndex, offsetElements * sizeof(T),
                          countElements * sizeof(T));
    }

    /**
     * @brief Binds a sub-range of a storage buffer at a named binding.
     *
     * @tparam T The storage element type.
     * @param name The descriptor binding name.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer to bind.
     * @param frameIndex The frame-in-flight index.
     * @param offsetElements The first element to bind.
     * @param countElements The number of elements; 0 binds to capacity.
     */
    template <typename T>
    void BindStorageBuffer(const std::string &name, u32 descriptorIndex,
                           const StorageBuffer<T> *buffer, u32 frameIndex,
                           u64 offsetElements, u64 countElements) const {
        if (countElements == 0) {
            countElements = buffer->GetCapacity() - offsetElements;
        }

        BindStorageBuffer(name, descriptorIndex, buffer->mImpl.get(),
                          frameIndex, offsetElements * sizeof(T),
                          countElements * sizeof(T));
    }

    /**
     * @brief Binds an indirect buffer as a writable/readable storage buffer.
     *
     * Indirect buffers carry the storage usage flag, so GPU code can write
     * them (for example GPU-generated draw commands and draw counts).
     */
    template <typename T>
    void BindIndirectBuffer(u32 binding, const IndirectBuffer<T> *buffer,
                            u32 frameIndex) const {
        BindIndirectBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                           buffer->GetCapacity() * sizeof(T));
    }

    /**
     * @brief Binds an indirect buffer at a named binding.
     *
     * @tparam T The indirect command type.
     * @param binding The descriptor binding name.
     * @param buffer The indirect buffer to bind.
     * @param frameIndex The frame-in-flight index.
     */
    template <typename T>
    void BindIndirectBuffer(const std::string &binding,
                            const IndirectBuffer<T> *buffer,
                            u32 frameIndex) const {
        BindIndirectBuffer(binding, buffer->mImpl.get(), frameIndex, 0,
                           buffer->GetCapacity() * sizeof(T));
    }

    /**
     * @brief Binds a texture at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;
    /**
     * @brief Binds a texture at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindTexture(const std::string &binding, Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;

    /**
     * @brief Binds a texture into a descriptor array at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param descriptorIndex The descriptor array element index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindTexture(u32 binding, u32 descriptorIndex, Texture *texture,
                u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;
    /**
     * @brief Binds a texture into a descriptor array at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param descriptorIndex The descriptor array element index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindTexture(const std::string &binding, u32 descriptorIndex,
                Texture *texture, u32 frameIndex,
                ImageLayout layout = ImageLayout::Undefined,
                std::optional<u32> mipLevel = std::nullopt) const = 0;

    /**
     * @brief Checks whether the descriptor set declares a named binding.
     *
     * @param binding The binding name to look up.
     * @return b8 True if the binding exists.
     */
    virtual b8 HasBinding(const std::string &binding) const = 0;

    /**
     * @brief Binds a raw storage buffer at a named binding.
     *
     * @param binding The binding name.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindStorageBuffer(const std::string &binding,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    /**
     * @brief Binds a raw storage buffer at a numeric binding.
     *
     * @param binding The binding index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindStorageBuffer(u32 binding, const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;

    /**
     * @brief Binds an image at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindImage(u32 binding, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;
    /**
     * @brief Binds an image at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindImage(const std::string &binding, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;

    /**
     * @brief Binds an image into a descriptor array at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param descriptorIndex The descriptor array element index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindImage(u32 binding, u32 descriptorIndex, Image *image, u32 frameIndex,
              ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;
    /**
     * @brief Binds an image into a descriptor array at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param descriptorIndex The descriptor array element index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    virtual void
    BindImage(const std::string &binding, u32 descriptorIndex, Image *image,
              u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
              std::optional<u32> mipLevel = std::nullopt) const = 0;

    /**
     * @brief Binds a top-level acceleration structure at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void BindAccelerationStructure(
        u32 binding, const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const = 0;
    /**
     * @brief Binds a top-level acceleration structure at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void BindAccelerationStructure(
        const std::string &binding,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const = 0;
    /**
     * @brief Binds a top-level acceleration structure into a descriptor array.
     *
     * @param binding The descriptor binding index.
     * @param arrayElement The descriptor array element index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void BindAccelerationStructure(
        u32 binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const = 0;
    /**
     * @brief Binds a top-level acceleration structure into a named descriptor
     * array.
     *
     * @param binding The descriptor binding name.
     * @param arrayElement The descriptor array element index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    virtual void BindAccelerationStructure(
        const std::string &binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const = 0;

protected:
    /**
     * @brief Binds a uniform buffer at a named descriptor binding.
     *
     * @param binding The descriptor binding name.
     * @param buffer The uniform buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindUniformBuffer(const std::string &binding,
                                   const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    /**
     * @brief Binds a uniform buffer at a numeric descriptor binding.
     *
     * @param binding The descriptor binding index.
     * @param buffer The uniform buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindUniformBuffer(u32 binding, const UniformBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;

    /**
     * @brief Binds a storage buffer into a named descriptor array.
     *
     * @param binding The descriptor binding name.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindStorageBuffer(const std::string &binding,
                                   u32 descriptorIndex,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;
    /**
     * @brief Binds a storage buffer into a numeric descriptor array.
     *
     * @param binding The descriptor binding index.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                                   const StorageBufferImpl *buffer,
                                   u32 frameIndex, u64 offset,
                                   u64 range) const = 0;

    /**
     * @brief Binds an indirect buffer at a named descriptor binding.
     *
     * @param binding The descriptor binding name.
     * @param buffer The indirect buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindIndirectBuffer(const std::string &binding,
                                    const IndirectBufferImpl *buffer,
                                    u32 frameIndex, u64 offset,
                                    u64 range) const = 0;
    /**
     * @brief Binds an indirect buffer at a numeric descriptor binding.
     *
     * @param binding The descriptor binding index.
     * @param buffer The indirect buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    virtual void BindIndirectBuffer(u32 binding,
                                    const IndirectBufferImpl *buffer,
                                    u32 frameIndex, u64 offset,
                                    u64 range) const = 0;

    /** @brief Constructor for derived descriptor set implementations. */
    DescriptorSet() = default;
};
} // namespace SnowEngine
