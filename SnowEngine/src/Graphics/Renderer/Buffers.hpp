#pragma once

#include <memory>

#include "Core/Logger.h"
#include "Core/Types.h"

namespace SnowEngine {
class CommandBuffer;
class MemoryPool;
struct Vertex;
class DescriptorSet;
class BottomLevelAccelerationStructure;

/**
 * @brief Backend-agnostic GPU vertex buffer.
 */
class VertexBuffer {
public:
    /**
     * @brief Creates a vertex buffer for the active backend.
     *
     * @param data The vertex data.
     * @param count The number of vertices.
     * @param debugName An optional debug name.
     * @return VertexBuffer* The created buffer.
     */
    static VertexBuffer *Create(const Vertex *data, u32 count,
                                const std::string &debugName = "");
    /** @brief Destroys the vertex buffer. */
    virtual ~VertexBuffer() = default;

    /**
     * @brief Binds the vertex buffer for drawing.
     *
     * @param commandBuffer The command buffer to record into.
     */
    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    /**
     * @brief Records a draw call from this vertex buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param instanceCount The number of instances to draw.
     * @param firstVertex The index of the first vertex.
     * @param firstInstance The index of the first instance.
     */
    virtual void Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      u32 instanceCount = 1, u32 firstVertex = 0,
                      u32 firstInstance = 0) const = 0;

protected:
    /** @brief Constructor for derived vertex buffer implementations. */
    VertexBuffer() = default;
};

/**
 * @brief Backend-agnostic GPU index buffer.
 */
class IndexBuffer {
public:
    /**
     * @brief Creates an index buffer for the active backend.
     *
     * @param data The index data.
     * @param count The number of indices.
     * @param debugName An optional debug name.
     * @return IndexBuffer* The created buffer.
     */
    static IndexBuffer *Create(const uint32_t *data, u32 count,
                               const std::string &debugName = "");
    /** @brief Destroys the index buffer. */
    virtual ~IndexBuffer() = default;

    /**
     * @brief Binds the index buffer for drawing.
     *
     * @param commandBuffer The command buffer to record into.
     */
    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    /**
     * @brief Records an indexed draw call from this index buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param instanceCount The number of instances to draw.
     * @param firstIndex The index of the first index.
     * @param vertexOffset The offset added to each index.
     * @param firstInstance The index of the first instance.
     */
    virtual void
    DrawIndexed(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 instanceCount = 1, u32 firstIndex = 0, u32 vertexOffset = 0,
                u32 firstInstance = 0) const = 0;

protected:
    /** @brief Constructor for derived index buffer implementations. */
    IndexBuffer() = default;
};

/**
 * @brief Backend implementation of a uniform buffer.
 */
class UniformBufferImpl {
public:
    /**
     * @brief Creates a uniform buffer implementation.
     *
     * @param data Optional initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<UniformBufferImpl> The created buffer.
     */
    static std::unique_ptr<UniformBufferImpl>
    Create(const void *data, u64 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    /** @brief Releases the uniform buffer implementation. */
    virtual ~UniformBufferImpl() = default;

    /**
     * @brief Uploads new data to the uniform buffer.
     *
     * @param data Pointer to the data to upload.
     * @param size The size of the data in bytes.
     */
    virtual void Update(const void *data, u32 size) = 0;

protected:
    /** @brief Constructor for derived uniform buffer implementations. */
    UniformBufferImpl() = default;
};

/**
 * @brief Typed uniform buffer storing a single value of type T.
 *
 * @tparam T The uniform data type.
 */
template <typename T> class UniformBuffer {
public:
    /**
     * @brief Creates a uniform buffer.
     *
     * @param data Optional initial value.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return UniformBuffer<T>* The created buffer.
     */
    static UniformBuffer<T> *Create(const T *data = nullptr,
                                    MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl = UniformBufferImpl::Create(data, sizeof(T), pool, debugName);
        return new UniformBuffer<T>(std::move(impl));
    }

    /** @brief Releases the uniform buffer. */
    virtual ~UniformBuffer() = default;

    /**
     * @brief Uploads a new value to the uniform buffer.
     *
     * @param data The value to upload.
     */
    void Update(const T *data) { mImpl->Update(data, sizeof(T)); }

private:
    explicit UniformBuffer(std::unique_ptr<UniformBufferImpl> impl)
        : mImpl(std::move(impl)) {}

    std::unique_ptr<UniformBufferImpl> mImpl;

    friend class DescriptorSet;
};

/**
 * @brief Backend implementation of a raw storage buffer.
 */
class StorageBufferImpl {
public:
    /**
     * @brief Creates an uninitialized storage buffer implementation.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    static std::unique_ptr<StorageBufferImpl>
    Create(u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    /**
     * @brief Creates a storage buffer implementation with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<StorageBufferImpl> The created buffer.
     */
    static std::unique_ptr<StorageBufferImpl>
    Create(const void *data, u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    /** @brief Releases the storage buffer implementation. */
    virtual ~StorageBufferImpl() = default;

    /**
     * @brief Uploads data into a range of the buffer.
     *
     * @param data Pointer to the source data.
     * @param offset The byte offset to write at.
     * @param size The number of bytes to write.
     */
    virtual void Update(const void *data, u32 offset, u32 size) = 0;
    /**
     * @brief Invalidates cached state after GPU writes to the buffer.
     */
    virtual void Invalidate() const = 0;
    /**
     * @brief Gets the persistently mapped CPU data pointer.
     *
     * @return const void* The mapped memory, or nullptr if not host-visible.
     */
    virtual const void *GetDataPointer() const = 0;
    /**
     * @brief Copies a range of this buffer to another buffer.
     *
     * @param dst The destination buffer.
     * @param srcOffset The source byte offset.
     * @param dstOffset The destination byte offset.
     * @param size The number of bytes to copy.
     */
    virtual void CopyTo(const StorageBufferImpl *dst, u32 srcOffset,
                        u32 dstOffset, u32 size) const = 0;
    /**
     * @brief Gets the GPU device address of the buffer.
     *
     * @return u64 The device address.
     */
    virtual u64 GetDeviceAddress() const = 0;

protected:
    /** @brief Constructor for derived storage buffer implementations. */
    StorageBufferImpl() = default;
};

/**
 * @brief Backend implementation of an indirect command buffer.
 */
class IndirectBufferImpl {
public:
    /**
     * @brief Creates an uninitialized indirect buffer implementation.
     *
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    static std::unique_ptr<IndirectBufferImpl>
    Create(u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    /**
     * @brief Creates an indirect buffer implementation with initial data.
     *
     * @param data The initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return std::unique_ptr<IndirectBufferImpl> The created buffer.
     */
    static std::unique_ptr<IndirectBufferImpl>
    Create(const void *data, u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    /** @brief Destroys the indirect buffer implementation. */
    virtual ~IndirectBufferImpl() = default;

    /**
     * @brief Uploads data into a range of the buffer.
     *
     * @param data Pointer to the source data.
     * @param offset The byte offset to write at.
     * @param size The number of bytes to write.
     */
    virtual void Update(const void *data, u32 offset, u32 size) = 0;
    /**
     * @brief Gets the buffer size in bytes.
     *
     * @return u32 The buffer size.
     */
    virtual u32 GetSize() const = 0;
    /** Raw pointer to the persistently mapped buffer memory. */
    virtual const void *GetDataPointer() const = 0;

protected:
    /** @brief Constructor for derived indirect buffer implementations. */
    IndirectBufferImpl() = default;
};

/**
 * @brief Typed GPU storage buffer with a CPU-side count and capacity.
 *
 * @tparam T The element type stored in the buffer.
 */
template <typename T> class StorageBuffer {
public:
    /**
     * @brief Creates an uninitialized storage buffer with the given capacity.
     *
     * @param capacity The capacity in number of elements.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return StorageBuffer<T>* The created buffer.
     */
    static StorageBuffer<T> *Create(u32 capacity, MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl =
            StorageBufferImpl::Create(capacity * sizeof(T), pool, debugName);

        return new StorageBuffer<T>(std::move(impl), 0, capacity, pool,
                                    debugName);
    }
    /**
     * @brief Creates a storage buffer initialized with elements.
     *
     * @param data Pointer to the initial elements.
     * @param count The number of elements.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return StorageBuffer<T>* The created buffer.
     */
    static StorageBuffer<T> *Create(const T *data, u32 count,
                                    MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl =
            StorageBufferImpl::Create(data, count * sizeof(T), pool, debugName);

        return new StorageBuffer<T>(std::move(impl), count, count, pool,
                                    debugName);
    }

    /** @brief Releases the storage buffer. */
    virtual ~StorageBuffer() = default;

    /**
     * @brief Changes the capacity of the storage buffer.
     *
     * Existing elements are preserved up to the new capacity.
     *
     * Note: After changing the capacity, the buffer has to be rebound to the
     * descriptor set.
     *
     * @param capacity The new capacity in number of elements.
     */
    void Resize(u32 capacity) {
        if (capacity == mCapacity) {
            return;
        }

        auto newImpl = std::unique_ptr<StorageBufferImpl>(
            StorageBufferImpl::Create(capacity * sizeof(T), mPool, mDebugName));
        auto newCount = mCount < capacity ? mCount : capacity;

        if (newCount > 0) {
            mImpl->CopyTo(newImpl.get(), 0, 0, newCount * sizeof(T));
        }

        mImpl = std::move(newImpl);
        mCount = newCount;
        mCapacity = capacity;
    }

    /**
     * @brief Adds an element to the end of the storage buffer. If the buffer is
     * full, it will be resized to double its current capacity.
     *
     * Note: This method can change the capacity of the storage buffer, so the
     * buffer has to be rebound to the descriptor set.
     *
     * @param data Pointer to the element to append.
     */
    void PushBack(const T *data) {
        if (mCount >= mCapacity) {
            Resize(mCapacity == 0 ? 1 : mCapacity * 2);
        }

        mImpl->Update(data, mCount * sizeof(T), sizeof(T));
        mCount++;
    }

    /**
     * @brief Updates an element at the given index.
     *
     * If the index is out of bounds, a warning will be logged and the update
     * will be ignored.
     *
     * @param data The element value to write.
     * @param index The element index to update.
     */
    void Update(const T *data, u32 index) {
        if (index >= mCapacity) {
            LOG_WARNING("Trying to access storage buffer out of bounds.");
            return;
        }

        mImpl->Update(data, index * sizeof(T), sizeof(T));
    }

    /**
     * @brief Updates a range of elements in the storage buffer.
     *
     * If the range is out of bounds, a warning will be logged and the update
     * will be ignored.
     *
     * @param data Pointer to the elements to write.
     * @param index The first element index to update.
     * @param count The number of elements to update.
     */
    void Update(const T *data, u32 index, u32 count) {
        if (index + count > mCapacity) {
            LOG_WARNING("Trying to access storage buffer out of bounds.");
            return;
        }

        mImpl->Update(data, index * sizeof(T), count * sizeof(T));
    }

    /**
     * @brief Removes the element at the given index using swap-with-last
     * semantics: the last element is copied into the freed slot, keeping the
     * remaining elements in place.
     *
     * Note: The caller is responsible for keeping any external indices in sync
     * with the element that moved into the removed index.
     *
     * @param index The element index to remove.
     */
    void Remove(u32 index) {
        if (index >= mCount) {
            LOG_WARNING(
                "Trying to remove storage buffer element out of bounds.");
            return;
        }

        if (index < mCount - 1) {
            if (const void *mapped = mImpl->GetDataPointer()) {
                const u8 *lastElem = static_cast<const u8 *>(mapped) +
                                     static_cast<u64>(mCount - 1) * sizeof(T);
                mImpl->Update(lastElem, static_cast<u64>(index) * sizeof(T),
                              sizeof(T));
            } else {
                mImpl->CopyTo(mImpl.get(), (mCount - 1) * sizeof(T),
                              index * sizeof(T), sizeof(T));
            }
        }

        mCount--;
    }

    /**
     * @brief Removes all elements without changing the buffer capacity.
     */
    void Clear() { mCount = 0; }

    /**
     * @brief Gets the device address of the buffer.
     *
     * @return u64 The GPU device address.
     */
    u64 GetDeviceAddress() const { return mImpl->GetDeviceAddress(); }

    /** Raw pointer to the persistently mapped buffer memory. */
    const void *GetDataPointer() const { return mImpl->GetDataPointer(); }

    /**
     * @brief Invalidates cached host memory after GPU writes to the buffer.
     */
    void Invalidate() const { mImpl->Invalidate(); }

    /**
     * @brief Returns the number of elements in the storage buffer.
     *
     * @return u32 The element count.
     */
    u32 GetCount() const { return mCount; }
    /**
     * @brief Returns the capacity of the storage buffer, which is the maximum
     * number of elements it can hold without resizing.
     *
     * @return u32 The element capacity.
     */
    u32 GetCapacity() const { return mCapacity; }

private:
    explicit StorageBuffer(std::unique_ptr<StorageBufferImpl> impl, u32 count,
                           u32 capacity, MemoryPool *pool = nullptr,
                           const std::string &debugName = "")
        : mImpl(std::move(impl)), mCount(count), mCapacity(capacity),
          mPool(pool), mDebugName(debugName) {}

    std::unique_ptr<StorageBufferImpl> mImpl;

    u32 mCount;
    u32 mCapacity;
    MemoryPool *mPool{nullptr};
    std::string mDebugName;

    friend class DescriptorSet;
    friend class BottomLevelAccelerationStructure;
};

/**
 * @brief Typed GPU indirect command buffer with a CPU-side count and
 * capacity.
 *
 * @tparam T The indirect command type stored in the buffer.
 */
template <typename T> class IndirectBuffer {
public:
    /**
     * @brief Creates an uninitialized indirect buffer with the given capacity.
     *
     * @param capacity The capacity in number of commands.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return IndirectBuffer<T>* The created buffer.
     */
    static IndirectBuffer<T> *Create(u32 capacity, MemoryPool *pool = nullptr,
                                     const std::string &debugName = "") {
        auto impl =
            IndirectBufferImpl::Create(capacity * sizeof(T), pool, debugName);

        return new IndirectBuffer<T>(std::move(impl), 0, capacity, pool,
                                     debugName);
    }
    /**
     * @brief Creates an indirect buffer initialized with commands.
     *
     * @param data Pointer to the initial commands.
     * @param count The number of commands.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     * @return IndirectBuffer<T>* The created buffer.
     */
    static IndirectBuffer<T> *Create(const T *data, u32 count,
                                     MemoryPool *pool = nullptr,
                                     const std::string &debugName = "") {
        auto impl = IndirectBufferImpl::Create(data, count * sizeof(T), pool,
                                               debugName);

        return new IndirectBuffer<T>(std::move(impl), count, count, pool,
                                     debugName);
    }

    /** @brief Releases the indirect buffer. */
    virtual ~IndirectBuffer() = default;

    /**
     * @brief Changes the capacity of the indirect buffer.
     *
     * @param capacity The new capacity in number of commands.
     */
    void Resize(u32 capacity) {
        if (capacity == mCapacity) {
            return;
        }

        auto newImpl =
            std::unique_ptr<IndirectBufferImpl>(IndirectBufferImpl::Create(
                capacity * sizeof(T), mPool, mDebugName));
        mImpl = std::move(newImpl);
        mCount = mCount < capacity ? mCount : capacity;
        mCapacity = capacity;
    }

    /**
     * @brief Updates a range of commands in the indirect buffer.
     *
     * @param data Pointer to the commands to write.
     * @param index The first command index to update.
     * @param count The number of commands to update.
     */
    void Update(const T *data, u32 index, u32 count) {
        if (index + count > mCapacity) {
            LOG_WARNING("Trying to access indirect buffer out of bounds.");
            return;
        }

        mImpl->Update(data, index * sizeof(T), count * sizeof(T));
        if (index + count > mCount) {
            mCount = index + count;
        }
    }

    /**
     * @brief Updates a single command in the indirect buffer.
     *
     * @param data The command to write.
     * @param index The command index to update.
     */
    void Update(const T *data, u32 index) { Update(data, index, 1); }

    /** Raw pointer to the persistently mapped buffer memory. */
    const void *GetDataPointer() const { return mImpl->GetDataPointer(); }

    /**
     * @brief Gets the number of commands stored in the buffer.
     *
     * @return u32 The command count.
     */
    u32 GetCount() const { return mCount; }
    /**
     * @brief Gets the capacity of the buffer in number of commands.
     *
     * @return u32 The command capacity.
     */
    u32 GetCapacity() const { return mCapacity; }
    /**
     * @brief Gets the capacity of the buffer in bytes.
     *
     * @return u32 The size in bytes.
     */
    u32 GetSizeBytes() const { return mCapacity * sizeof(T); }

private:
    explicit IndirectBuffer(std::unique_ptr<IndirectBufferImpl> impl, u32 count,
                            u32 capacity, MemoryPool *pool = nullptr,
                            const std::string &debugName = "")
        : mImpl(std::move(impl)), mCount(count), mCapacity(capacity),
          mPool(pool), mDebugName(debugName) {}

    std::unique_ptr<IndirectBufferImpl> mImpl;

    u32 mCount;
    u32 mCapacity;
    MemoryPool *mPool{nullptr};
    std::string mDebugName;

    friend class CommandBuffer;
    friend class DescriptorSet;
};
} // namespace SnowEngine