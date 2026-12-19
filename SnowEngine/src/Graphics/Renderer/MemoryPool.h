#pragma once

#include <memory>
#include <optional>
#include <string>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Owns a dedicated memory pool that allocations can be carved out of.
 *
 * Pools group many small allocations into a few large blocks, working best with
 * modern GPU features like mesh shaders, bindless descriptor sets and DSA.
 *
 * Three kinds are provided:
 * - Dynamic: host-visible and persistently mapped (ReBAR), uses a linear
 * algorithm. Ideal for uniform/storage/indirect buffers that the CPU writes
 * every frame. The first block is created eagerly, later blocks grow on demand.
 * - Static: device-local memory for GPU-only data (geometry, bindless
 *   buffers). Uploads go through staging transfers, so these allocations are
 *   write-once in practice.
 * - Static image: device-local memory tuned for images (textures).
 */
class MemoryPool : public std::enable_shared_from_this<MemoryPool> {
public:
    /**
     * @brief Creates a host-visible, persistently mapped memory pool.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created dynamic pool.
     */
    static std::shared_ptr<MemoryPool>
    CreateDynamic(u64 blockSize = 64ull * 1024 * 1024);
    /**
     * @brief Creates a device-local memory pool for static buffers.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created static pool.
     */
    static std::shared_ptr<MemoryPool>
    CreateStatic(u64 blockSize = 256ull * 1024 * 1024);
    /**
     * @brief Creates a device-local memory pool tuned for images.
     *
     * @param blockSize The size of each memory block in bytes.
     * @return std::shared_ptr<MemoryPool> The created static image pool.
     */
    static std::shared_ptr<MemoryPool>
    CreateStaticImage(u64 blockSize = 256ull * 1024 * 1024);

    /** @brief Releases the memory pool. */
    virtual ~MemoryPool() = default;

    /**
     * @brief Memory type index all allocations of this pool live in.
     *
     * Resources can compare their own memory type requirements against it
     * to decide whether the pool can serve them.
     */
    virtual u32 GetMemoryType() const = 0;

protected:
    /** @brief Constructor for derived memory pool implementations. */
    MemoryPool() = default;
};

/**
 * @brief A raw memory allocation that images can be bound into at overlapping
 * offsets, the Vulkan equivalent of a placed resource.
 *
 * Image aliasing is done by binding several images into the same heap at
 * offset zero; the resources must have non-overlapping lifetimes. A heap can
 * optionally be carved out of a static image memory pool so that heaps freed
 * on a graph rebuild return their memory to the pool and are reused by the
 * next compile instead of churning dedicated allocations.
 */
class ImageHeap {
public:
    /**
     * @brief Creates a heap with at least @param size bytes of capacity.
     *
     * The backend rounds the request up and may reserve headroom; the real
     * capacity is returned by GetSize(). Pass an empty pool for a dedicated
     * allocation, optionally constrained to the given memory types (ignored
     * when a pool is passed, since a pool has a fixed memory type).
     */
    /**
     * @brief Creates a heap suitable for aliasable images.
     *
     * @param size The requested size in bytes.
     * @param pool Optional pool to carve from; nullptr allocates dedicated
     * memory.
     * @param memoryTypeBits Bitmask of allowed memory types.
     * @return std::shared_ptr<ImageHeap> The created heap.
     */
    static std::shared_ptr<ImageHeap>
    Create(u64 size, const std::shared_ptr<MemoryPool> &pool = nullptr,
           u32 memoryTypeBits = ~0u);

    /** @brief Releases the image heap. */
    virtual ~ImageHeap() = default;

    /** @brief Real capacity of the heap in bytes. */
    virtual u64 GetSize() const = 0;

    /** @brief Memory alignment of the underlying allocation in bytes. */
    virtual u64 GetAlignment() const = 0;

    /** @brief Memory type index of the underlying allocation. */
    virtual u32 GetMemoryType() const = 0;

protected:
    /** @brief Constructor for derived image heap implementations. */
    ImageHeap() = default;
};

/**
 * @brief A single large buffer that owns sub-allocations handed out by
 * `Allocate`.
 *
 * This is the mesh-shader/DSA friendly allocation style: one buffer, one
 * device address, and many offset-based regions. Sub-allocations are
 * host-written directly in dynamic pools (persistently mapped) or uploaded
 * through staging transfers in static pools.
 */
class VirtualBuffer {
public:
    /**
     * @brief A region inside the pool buffer.
     *
     * `Offset` is relative to the start of the pool buffer; device addresses
     * of a region are `GetDeviceAddress(Offset)`.
     */
    struct Slice {
        u64 Offset{0}; ///< Byte offset from the start of the buffer.
        u64 Size{0};   ///< Size of the slice in bytes.
    };

    /**
     * @brief Describes a batch upload into a region of the buffer.
     */
    struct UploadRegion {
        Slice Target{};            ///< Destination slice.
        const void *Data{nullptr}; ///< Source data pointer.
        u64 Size{0};               ///< Size of the source data in bytes.
        u64 DstOffset{0};          ///< Offset into the destination slice.
    };

    /**
     * @brief Creates a virtual buffer carved out of a memory pool.
     *
     * @param pool The pool to allocate storage from.
     * @param capacity The buffer capacity in bytes.
     * @param debugName An optional debug name.
     * @return std::shared_ptr<VirtualBuffer> The created buffer.
     */
    static std::shared_ptr<VirtualBuffer>
    Create(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
           const std::string &debugName = "");

    /** @brief Releases the virtual buffer. */
    virtual ~VirtualBuffer() = default;

    /**
     * @brief Reserves a region inside the buffer.
     *
     * @return The reserved slice, or nullopt when the buffer is exhausted
     * (a new pool buffer has to be created in that case).
     */
    virtual std::optional<Slice> Allocate(u64 size, u64 alignment = 0) = 0;
    /**
     * @brief Frees a previously reserved region.
     *
     * @param slice The region to free.
     */
    virtual void Free(const Slice &slice) = 0;

    /**
     * @brief Writes data into a region of the buffer.
     *
     * `size == 0` uploads the whole remaining region starting at `offset`.
     */
    virtual void Upload(const Slice &slice, const void *data, u64 size,
                        u64 offset = 0) = 0;

    /**
     * @brief Uploads multiple slices in a single staging transfer + command
     * submission, avoiding per-slice GPU stalls.
     */
    virtual void UploadBatch(const UploadRegion *regions, u32 regionCount) = 0;

    /** @brief Device address of the buffer, optionally shifted by an offset. */
    virtual u64 GetDeviceAddress(u64 offset = 0) const = 0;

    /**
     * @brief Persistently mapped memory of the buffer, null in static pools.
     */
    virtual void *GetMappedData() = 0;

protected:
    /** @brief Constructor for derived virtual buffer implementations. */
    VirtualBuffer() = default;
};
} // namespace SnowEngine
