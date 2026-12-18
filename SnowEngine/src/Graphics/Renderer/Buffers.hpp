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

class VertexBuffer {
public:
    static VertexBuffer *Create(const Vertex *data, u32 count,
                                const std::string &debugName = "");
    virtual ~VertexBuffer() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      u32 instanceCount = 1, u32 firstVertex = 0,
                      u32 firstInstance = 0) const = 0;

protected:
    VertexBuffer() = default;
};

class IndexBuffer {
public:
    static IndexBuffer *Create(const uint32_t *data, u32 count,
                               const std::string &debugName = "");
    virtual ~IndexBuffer() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void
    DrawIndexed(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 instanceCount = 1, u32 firstIndex = 0, u32 vertexOffset = 0,
                u32 firstInstance = 0) const = 0;

protected:
    IndexBuffer() = default;
};

class UniformBufferImpl {
public:
    static std::unique_ptr<UniformBufferImpl>
    Create(const void *data, u64 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    virtual ~UniformBufferImpl() = default;

    virtual void Update(const void *data, u32 size) = 0;

protected:
    UniformBufferImpl() = default;
};

template <typename T> class UniformBuffer {
public:
    static UniformBuffer<T> *Create(const T *data = nullptr,
                                    MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl = UniformBufferImpl::Create(data, sizeof(T), pool, debugName);
        return new UniformBuffer<T>(std::move(impl));
    }

    virtual ~UniformBuffer() = default;

    void Update(const T *data) { mImpl->Update(data, sizeof(T)); }

private:
    explicit UniformBuffer(std::unique_ptr<UniformBufferImpl> impl)
        : mImpl(std::move(impl)) {}

    std::unique_ptr<UniformBufferImpl> mImpl;

    friend class DescriptorSet;
};

class StorageBufferImpl {
public:
    static std::unique_ptr<StorageBufferImpl>
    Create(u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    static std::unique_ptr<StorageBufferImpl>
    Create(const void *data, u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    virtual ~StorageBufferImpl() = default;

    virtual void Update(const void *data, u32 offset, u32 size) = 0;
    virtual void Invalidate() const = 0;
    virtual const void *GetDataPointer() const = 0;
    virtual void CopyTo(const StorageBufferImpl *dst, u32 srcOffset,
                        u32 dstOffset, u32 size) const = 0;
    virtual u64 GetDeviceAddress() const = 0;

protected:
    StorageBufferImpl() = default;
};

class IndirectBufferImpl {
public:
    static std::unique_ptr<IndirectBufferImpl>
    Create(u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    static std::unique_ptr<IndirectBufferImpl>
    Create(const void *data, u32 size, MemoryPool *pool = nullptr,
           const std::string &debugName = "");
    virtual ~IndirectBufferImpl() = default;

    virtual void Update(const void *data, u32 offset, u32 size) = 0;
    virtual u32 GetSize() const = 0;
    /** Raw pointer to the persistently mapped buffer memory. */
    virtual const void *GetDataPointer() const = 0;

protected:
    IndirectBufferImpl() = default;
};

template <typename T> class StorageBuffer {
public:
    static StorageBuffer<T> *Create(u32 capacity, MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl =
            StorageBufferImpl::Create(capacity * sizeof(T), pool, debugName);

        return new StorageBuffer<T>(std::move(impl), 0, capacity, pool,
                                    debugName);
    }
    static StorageBuffer<T> *Create(const T *data, u32 count,
                                    MemoryPool *pool = nullptr,
                                    const std::string &debugName = "") {
        auto impl =
            StorageBufferImpl::Create(data, count * sizeof(T), pool, debugName);

        return new StorageBuffer<T>(std::move(impl), count, count, pool,
                                    debugName);
    }

    virtual ~StorageBuffer() = default;

    /**
     * @brief Changes the capacity of the storage buffer.
     *
     * Note: After changing the capacity, the buffer has to be rebound to the
     * descriptor set.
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
     *@brief Adds an element to the end of the storage buffer. If the buffer is
     * full, it will be resized to double its current capacity.
     *
     * Note: This method can change the capacity of the storage buffer, so the
     * buffer has to be rebound to the descriptor set.
     */
    void PushBack(const T *data) {
        if (mCount >= mCapacity) {
            Resize(mCapacity == 0 ? 1 : mCapacity * 2);
        }

        mImpl->Update(data, mCount * sizeof(T), sizeof(T));
        mCount++;
    }

    /**
     *@brief Updates the element at the specified index in the storage buffer.
     *
     * If the index is out of bounds, a warning will be logged and the update
     * will be ignored.
     */
    void Update(const T *data, u32 index) {
        if (index >= mCapacity) {
            LOG_WARNING("Trying to access storage buffer out of bounds.");
            return;
        }

        mImpl->Update(data, index * sizeof(T), sizeof(T));
    }

    /**
     *@brief Updates a range of elements in the storage buffer.
     *
     * If the range is out of bounds, a warning will be logged and the update
     * will be ignored.
     */
    void Update(const T *data, u32 index, u32 count) {
        if (index + count > mCapacity) {
            LOG_WARNING("Trying to access storage buffer out of bounds.");
            return;
        }

        mImpl->Update(data, index * sizeof(T), count * sizeof(T));
    }

    /**
     *@brief Removes the element at the given index using swap-with-last
     * semantics: the last element is copied into the freed slot, keeping the
     * remaining elements in place.
     *
     * Note: The caller is responsible for keeping any external indices in sync
     * with the element that moved into @param index.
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

    u64 GetDeviceAddress() const { return mImpl->GetDeviceAddress(); }

    /** Raw pointer to the persistently mapped buffer memory. */
    const void *GetDataPointer() const { return mImpl->GetDataPointer(); }

    /**
     *@brief Returns the number of elements in the storage buffer.
     */
    u32 GetCount() const { return mCount; }
    /**
     *@brief Returns the capacity of the storage buffer, which is the maximum
     * number of elements it can hold without resizing.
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

template <typename T> class IndirectBuffer {
public:
    static IndirectBuffer<T> *Create(u32 capacity, MemoryPool *pool = nullptr,
                                     const std::string &debugName = "") {
        auto impl =
            IndirectBufferImpl::Create(capacity * sizeof(T), pool, debugName);

        return new IndirectBuffer<T>(std::move(impl), 0, capacity, pool,
                                     debugName);
    }
    static IndirectBuffer<T> *Create(const T *data, u32 count,
                                     MemoryPool *pool = nullptr,
                                     const std::string &debugName = "") {
        auto impl = IndirectBufferImpl::Create(data, count * sizeof(T), pool,
                                               debugName);

        return new IndirectBuffer<T>(std::move(impl), count, count, pool,
                                     debugName);
    }

    virtual ~IndirectBuffer() = default;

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

    void Update(const T *data, u32 index) { Update(data, index, 1); }

    /** Raw pointer to the persistently mapped buffer memory. */
    const void *GetDataPointer() const { return mImpl->GetDataPointer(); }

    u32 GetCount() const { return mCount; }
    u32 GetCapacity() const { return mCapacity; }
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