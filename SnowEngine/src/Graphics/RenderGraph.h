#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class RenderGraph;
class RgBuilder;
struct RgContext;
class CommandBuffer;
class Image;
class ImageHeap;
class MemoryPool;
class StorageBufferImpl;

/**
 * @brief Describes a texture managed by the graph.
 *
 * Until compilation the graph does not know if the texture will be created or
 * imported, or not utilized at all. Created textures are allocated per frame
 * in flight; imported textures use the images provided by the caller.
 */
struct TextureDescription {
    u32 Width{0};                               ///< Texture width in pixels.
    u32 Height{0};                              ///< Texture height in pixels.
    ImageFormat Format{ImageFormat::Undefined}; ///< Pixel format.
    u32 MipLevels{1};                           ///< Number of mip levels.
    u32 ArrayLayers{1};                         ///< Number of array layers.
    u32 SampleCount{1};      ///< Number of samples per pixel.
    b8 SeparateViews{false}; ///< Creates separate per-mip views.
};

/**
 * @brief Describes a buffer managed by the graph.
 */
struct BufferDescription {
    u64 Size{0}; ///< Buffer size in bytes.
};

/**
 * @brief Opaque handle to a texture resource registered in the graph.
 */
struct ResourceHandle {
    constexpr ResourceHandle() = default;
    /**
     * @brief Checks whether the handle refers to a resource.
     *
     * @return b8 True if the handle is valid.
     */
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    /**
     * @brief Compares two resource handles for equality.
     *
     * @param other The handle to compare with.
     * @return b8 True if both refer to the same resource.
     */
    constexpr b8 operator==(const ResourceHandle &other) const {
        return mID == other.mID;
    }
    /**
     * @brief Compares two resource handles for inequality.
     *
     * @param other The handle to compare with.
     * @return b8 True if the handles refer to different resources.
     */
    constexpr b8 operator!=(const ResourceHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit ResourceHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct std::hash<ResourceHandle>;
};

/**
 * @brief Opaque handle to a buffer resource registered in the graph.
 */
struct BufferHandle {
    constexpr BufferHandle() = default;
    /**
     * @brief Checks whether the handle refers to a resource.
     *
     * @return b8 True if the handle is valid.
     */
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    /**
     * @brief Compares two buffer handles for equality.
     *
     * @param other The handle to compare with.
     * @return b8 True if both refer to the same buffer.
     */
    constexpr b8 operator==(const BufferHandle &other) const {
        return mID == other.mID;
    }
    /**
     * @brief Compares two buffer handles for inequality.
     *
     * @param other The handle to compare with.
     * @return b8 True if the handles refer to different buffers.
     */
    constexpr b8 operator!=(const BufferHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit BufferHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct std::hash<BufferHandle>;
};

/**
 * @brief Opaque handle to a pass registered in the graph.
 */
struct PassHandle {
    constexpr PassHandle() = default;
    /**
     * @brief Checks whether the handle refers to a pass.
     *
     * @return b8 True if the handle is valid.
     */
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    /**
     * @brief Compares two pass handles for equality.
     *
     * @param other The handle to compare with.
     * @return b8 True if both refer to the same pass.
     */
    constexpr b8 operator==(const PassHandle &other) const {
        return mID == other.mID;
    }
    /**
     * @brief Compares two pass handles for inequality.
     *
     * @param other The handle to compare with.
     * @return b8 True if the handles refer to different passes.
     */
    constexpr b8 operator!=(const PassHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit PassHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct RgContext;
    friend struct std::hash<PassHandle>;
};

/**
 * @brief Opaque handle to a physical memory block used for aliasing.
 */
struct AllocationHandle {
    constexpr AllocationHandle() = default;
    /**
     * @brief Checks whether the handle refers to an allocation.
     *
     * @return b8 True if the handle is valid.
     */
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    /**
     * @brief Compares two allocation handles for equality.
     *
     * @param other The handle to compare with.
     * @return b8 True if both refer to the same allocation.
     */
    constexpr b8 operator==(const AllocationHandle &other) const {
        return mID == other.mID;
    }
    /**
     * @brief Compares two allocation handles for inequality.
     *
     * @param other The handle to compare with.
     * @return b8 True if the handles refer to different allocations.
     */
    constexpr b8 operator!=(const AllocationHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit AllocationHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct std::hash<AllocationHandle>;
};

/**
 * @brief Describes how a pass uses a texture or buffer resource.
 *
 * The graph uses this metadata to derive layouts, dependencies and the
 * RenderingTargets handed back to the pass.
 */
enum class ResourceUsage {
    None,                   ///< No usage declared.
    ColorAttachment,        ///< Color render target.
    DepthStencilAttachment, ///< Depth/stencil render target.
    InputAttachment,        ///< Input attachment (subpass input).
    ShaderRead,             ///< Sampled texture read.
    ShaderReadStorage,      ///< Storage image/buffer read.
    ShaderWrite,            ///< Shader storage write.
    ComputeWrite,           ///< Compute shader write.
    Resolve,                ///< Multisample resolve target.
    TransferSrc,            ///< Copy source.
    TransferDst,            ///< Copy destination.
    Presentable,            ///< Image can be presented.
};

/**
 * @brief Checks whether a usage writes to the resource.
 *
 * @param usage The usage to test.
 * @return b8 True if the usage is a write usage.
 */
b8 IsWriteUsage(ResourceUsage usage);
/**
 * @brief Checks whether a usage is a render-target attachment.
 *
 * @param usage The usage to test.
 * @return b8 True if the usage is an attachment usage.
 */
b8 IsAttachmentUsage(ResourceUsage usage);
/**
 * @brief Gets the default image layout for a usage.
 *
 * @param usage The usage to query.
 * @return ImageLayout The layout the image should be in.
 */
ImageLayout DefaultLayoutForUsage(ResourceUsage usage);

/**
 * @brief Describes how a pass uses a texture attachment.
 *
 * The graph uses this metadata to build the RenderingTargets handed back to
 * the pass.
 */
struct AttachmentInfo {
    AttachmentLoadOp Load{AttachmentLoadOp::DontCare}; ///< Load operation.
    AttachmentStoreOp Store{AttachmentStoreOp::Store}; ///< Store operation.
    ClearValue Clear{};                                ///< Clear value.
    u32 MipLevel{0};                                   ///< Target mip level.
    u32 ArrayLayer{0};                                 ///< Target array layer.
};

/**
 * @brief Range of mip levels and array layers a pass accesses.
 */
struct SubresourceRange {
    u32 BaseMipLevel{0}; ///< First mip level accessed.
    // 0 means "all mip levels from BaseMipLevel to the end of the image".
    u32 MipLevelCount{0};  ///< Number of mip levels; 0 means all remaining.
    u32 BaseArrayLayer{0}; ///< First array layer accessed.
    // 0 means "all array layers from BaseArrayLayer to the end of the image".
    u32 ArrayLayerCount{0}; ///< Number of array layers; 0 means all remaining.
};

/**
 * @brief A texture access declared by a pass.
 */
struct ResourceAccess {
    ResourceHandle Handle;                    ///< The accessed texture.
    ResourceUsage Usage{ResourceUsage::None}; ///< How the texture is used.
    AttachmentInfo Attachment{};              ///< Attachment state, if any.
    b8 HasAttachment{false};                  ///< Whether Attachment is set.
    SubresourceRange Range{};                 ///< Accessed subresource range.
};

/**
 * @brief A buffer access declared by a pass.
 */
struct BufferAccess {
    BufferHandle Handle;                      ///< The accessed buffer.
    ResourceUsage Usage{ResourceUsage::None}; ///< How the buffer is used.
};

/**
 * @brief Type of work executed by a pass.
 */
enum class PassType {
    Graphics, ///< Graphics pass with rendering attachments.
    Compute,  ///< Compute or transfer pass.
    Transfer, ///< Transfer-only pass.
};

/**
 * @brief Represents a version of a resource in the graph.
 *
 * Versions form a chain: WriterPass is the pass that produced this version
 * and ReaderPasses are the passes that consumed it since. A later write waits
 * for both the previous writer (write-after-write) and all of its readers
 * (write-after-read).
 */
struct ResourceVersion {
    PassHandle WriterPass{};              ///< Pass that produced this version.
    std::vector<PassHandle> ReaderPasses; ///< Passes that read this version.
    /**
     * @brief Checks whether this version has been written yet.
     *
     * @return b8 True if a writer pass is set.
     */
    b8 HasWriter() const { return WriterPass.IsValid(); }
};

/**
 * @brief Texture entry tracked by the graph.
 */
struct ResourceEntry {
    std::string Name;                      ///< Debug name of the texture.
    TextureDescription Description;        ///< Texture description.
    std::vector<ResourceVersion> Versions; ///< Version history.
    b8 IsImported{false};                  ///< Whether the texture is imported.
};

/**
 * @brief Buffer entry tracked by the graph.
 */
struct BufferEntry {
    std::string Name;                      ///< Debug name of the buffer.
    BufferDescription Description;         ///< Buffer description.
    std::vector<ResourceVersion> Versions; ///< Version history.
    b8 IsImported{false};                  ///< Whether the buffer is imported.
};

/**
 * @brief Represents a pass in the graph.
 *
 * A pass is a unit of work that can read and write resources.
 */
struct RgPass {
    PassHandle Id;                     ///< Handle of this pass.
    std::string Name;                  ///< Debug name of the pass.
    PassType Type{PassType::Graphics}; ///< Type of work the pass performs.

    std::vector<ResourceAccess> TextureAccesses; ///< Declared texture accesses.
    std::vector<BufferAccess> BufferAccesses;    ///< Declared buffer accesses.
    std::vector<PassHandle> Dependencies; ///< Passes this pass depends on.
    std::vector<PassHandle> Dependents;   ///< Passes that depend on this one.
    u32 InDegree{0}; ///< Remaining dependencies for sorting.

    // A pass with side effects is an output of the graph even when it does
    // not write an imported resource (for example the final composite).
    b8 SideEffect{false}; ///< Marks the pass as a graph output.
    // Graphics passes automatically wrap their execute callback in a
    // rendering scope built from their declared attachments.
    b8 AutoRendering{true}; ///< Wraps execution in a rendering scope.
    b8 Alive{false};        ///< Whether the pass survives culling.

    /// Callback that records the pass commands.
    std::function<void(const RgContext &,
                       const std::shared_ptr<CommandBuffer> &)>
        ExecuteCallback;
};

/**
 * @brief Represents the context of a graph execution.
 *
 * This context is passed to the execute callback of each pass, allowing access
 * to the physical resources of the graph for the current frame.
 */
struct RgContext {
    const RenderGraph *Graph{nullptr}; ///< Graph being executed.
    u32 FrameIndex{0};                 ///< Current frame-in-flight index.
    PassHandle Pass{};                 ///< Pass currently executing.

    /**
     * @brief Gets the image of a texture resource for the current frame.
     *
     * @param handle The texture handle.
     * @return std::shared_ptr<Image> The image, or nullptr if invalid.
     */
    std::shared_ptr<Image> GetTexture(ResourceHandle handle) const;
    /**
     * @brief Gets the storage buffer of a buffer resource for the current
     * frame.
     *
     * @param handle The buffer handle.
     * @return std::shared_ptr<StorageBufferImpl> The buffer, or nullptr if
     * invalid.
     */
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferHandle handle) const;

    /**
     * @brief Builds the rendering targets declared by the current pass.
     *
     * Color targets keep their declaration order, which must match the color
     * attachment order of the bound pipeline. Only accesses declared with an
     * attachment usage (ColorAttachment, DepthStencilAttachment) are included.
     */
    RenderTargets GetRenderTargets() const;
};

/**
 * @brief A layout transition (and/or memory dependency) recorded in a
 * CompiledPlan.
 *
 * A barrier with IsAliasing set is a memory aliasing dependency: it makes
 * every prior access to the physical memory of a block visible before the new
 * occupant starts using it. AliasBefore holds the resource handle of the
 * previous occupant for diagnostics.
 */
struct Barrier {
    b8 IsBuffer{false};       ///< Whether this targets a buffer.
    ResourceHandle Texture{}; ///< Texture being transitioned.
    BufferHandle Buffer{};    ///< Buffer being transitioned.
    ImageLayout NewLayout{
        ImageLayout::Undefined}; ///< Layout after the barrier.
    SubresourceRange Range{};    ///< Transitioned subresources.
    b8 IsAliasing{false};        ///< Whether this is an aliasing barrier.
    u32 AliasBefore{
        static_cast<u32>(-1)}; ///< Previous occupant, for diagnostics.
};

/**
 * @brief Represents a compiled graph execution plan.
 *
 * The plan is produced by Compile() and consumed by Execute(). It is valid for
 * every frame until the graph is reset or modified.
 *
 * Allocations and BufferAllocations hold the resource-to-physical-block
 * mapping produced by the aliasing allocator: entry i is the block that
 * resource i was assigned to (invalid when the resource is imported or never
 * used). Transient textures whose lifetimes do not overlap share the same
 * block and therefore the same memory.
 */
struct CompiledPlan {
    std::vector<PassHandle> SortedPasses;      ///< Passes in execution order.
    std::vector<AllocationHandle> Allocations; ///< Texture block assignments.
    std::vector<AllocationHandle>
        BufferAllocations;                      ///< Buffer block assignments.
    std::vector<std::vector<Barrier>> Barriers; ///< Barriers per pass.
};

/**
 * @brief Represents a render graph.
 *
 * A render graph is a directed acyclic graph (DAG) of passes that can read and
 * write texture and buffer resources. It is responsible for managing the
 * lifetime, aliasing and barriers of resources.
 *
 * External resources can be imported into the graph, these resources are
 * considered persistent and will not be managed by the graph.
 *
 * The graph cannot be executed until it is compiled, which will determine the
 * lifetime of resources and the order of passes. After compilation, the graph
 * can be executed multiple times until it is reset or modified.
 *
 * Transient resources are allocated into physical blocks: resources whose
 * lifetimes do not overlap share the same memory. Textures are created as
 * individual images bound into the block's memory heap at different times
 * (memory aliasing with placed resources), so a block only holds as much VRAM
 * as its largest occupant instead of one allocation per resource. When a
 * block changes its occupying resource, the compiled plan emits an aliasing
 * barrier so all prior accesses to the memory complete before the new
 * occupant starts using it.
 *
 * Compilation is atomic: if validation fails or the passes contain a cycle,
 * Compile() leaves the graph uncompiled and returns false instead of building
 * a partial plan.
 *
 * The graph owns the layout/access state of the resources it schedules. That
 * state is not reset every frame; each compiled plan starts with an
 * unconditional dependency for the first access of every resource so the plan
 * is valid for every frame (the previous frame's last use set the layout the
 * next frame starts from).
 */
class RenderGraph {
public:
    /**
     * @brief Adds a pass with its own pass data.
     *
     * The setup callback creates resources and records accesses through an
     * RgBuilder. The execute callback is invoked once per frame with the pass
     * data, the execution context and the command buffer.
     *
     * @tparam PassData The type of pass-local data returned to the caller.
     * @tparam SetupFunc The setup callback type (builder, passData).
     * @tparam ExecuteFunc The execute callback type (passData, ctx, cmd).
     * @param name The debug name of the pass.
     * @param type The type of work the pass performs.
     * @param setup Callback that declares the pass resources and accesses.
     * @param execute Callback that records the pass commands each frame.
     * @return PassData The pass-local data populated during setup.
     */
    template <typename PassData, typename SetupFunc, typename ExecuteFunc>
    PassData AddPass(const std::string &name, PassType type, SetupFunc &&setup,
                     ExecuteFunc &&execute) {
        PassHandle id(static_cast<u32>(mPasses.size()));

        RgPass passNode;
        passNode.Id = id;
        passNode.Name = name;
        passNode.Type = type;

        mPasses.push_back(std::move(passNode));

        RgBuilder builder(*this, id);

        PassData passData{};
        setup(builder, passData);

        mPasses[id.mID].ExecuteCallback =
            [execute = std::forward<ExecuteFunc>(execute), data = passData](
                const RgContext &ctx,
                const std::shared_ptr<CommandBuffer> &cmd) mutable {
                execute(data, ctx, cmd);
            };

        mCompiled = false;
        return passData;
    }

    /**
     * @brief Adds a simple pass without pass data.
     *
     * The setup callback receives the graph and the pass handle and records
     * resources and accesses directly on the graph.
     *
     * @tparam SetupFunc The setup callback type (graph, passHandle).
     * @tparam ExecuteFunc The execute callback type (cmd).
     * @param name The debug name of the pass.
     * @param setup Callback that declares the pass resources and accesses.
     * @param execute Callback that records the pass commands each frame.
     * @return PassHandle The handle of the added pass.
     */
    template <typename SetupFunc, typename ExecuteFunc>
    PassHandle AddPass(const std::string &name, SetupFunc &&setup,
                       ExecuteFunc &&execute) {
        PassHandle id(static_cast<u32>(mPasses.size()));

        RgPass passNode;
        passNode.Id = id;
        passNode.Name = name;
        passNode.Type = PassType::Compute;

        mPasses.push_back(std::move(passNode));

        setup(*this, id);

        mPasses[id.mID].ExecuteCallback =
            [execute = std::forward<ExecuteFunc>(execute)](
                const RgContext &,
                const std::shared_ptr<CommandBuffer> &cmd) mutable {
                execute(cmd);
            };

        mCompiled = false;
        return id;
    }

    /**
     * @brief Creates a transient texture managed by the graph.
     *
     * @param name The debug name of the texture.
     * @param desc The texture description.
     * @return ResourceHandle The created texture handle.
     */
    ResourceHandle CreateTexture(const std::string &name,
                                 const TextureDescription &desc);
    /**
     * @brief Imports an external, persistent texture into the graph.
     *
     * @param name The debug name of the texture.
     * @param desc The texture description.
     * @param image The image to import.
     * @return ResourceHandle The imported texture handle.
     */
    ResourceHandle ImportTexture(const std::string &name,
                                 const TextureDescription &desc,
                                 std::shared_ptr<Image> image);
    /**
     * @brief Imports a set of per-frame external textures into the graph.
     *
     * @param name The debug name of the texture.
     * @param desc The texture description.
     * @param images The images to import, one per frame in flight.
     * @return ResourceHandle The imported texture handle.
     */
    ResourceHandle ImportTexture(const std::string &name,
                                 const TextureDescription &desc,
                                 std::vector<std::shared_ptr<Image>> images);
    /**
     * @brief Creates a transient buffer managed by the graph.
     *
     * @param name The debug name of the buffer.
     * @param desc The buffer description.
     * @return BufferHandle The created buffer handle.
     */
    BufferHandle CreateBuffer(const std::string &name,
                              const BufferDescription &desc);
    /**
     * @brief Imports an external, persistent buffer into the graph.
     *
     * @param name The debug name of the buffer.
     * @param desc The buffer description.
     * @param buffer The buffer to import.
     * @return BufferHandle The imported buffer handle.
     */
    BufferHandle ImportBuffer(const std::string &name,
                              const BufferDescription &desc,
                              std::shared_ptr<StorageBufferImpl> buffer);
    /**
     * @brief Imports a set of per-frame external buffers into the graph.
     *
     * @param name The debug name of the buffer.
     * @param desc The buffer description.
     * @param buffers The buffers to import, one per frame in flight.
     * @return BufferHandle The imported buffer handle.
     */
    BufferHandle
    ImportBuffer(const std::string &name, const BufferDescription &desc,
                 std::vector<std::shared_ptr<StorageBufferImpl>> buffers);

    /**
     * @brief Declares that a pass reads a texture.
     *
     * @param pass The reading pass.
     * @param resource The texture read.
     * @param usage How the texture is read.
     * @param range The accessed subresource range.
     */
    void ReadTexture(PassHandle pass, ResourceHandle resource,
                     ResourceUsage usage, const SubresourceRange &range = {});
    /**
     * @brief Declares that a pass writes a texture.
     *
     * @param pass The writing pass.
     * @param resource The texture written.
     * @param usage How the texture is written.
     * @param range The accessed subresource range.
     */
    void WriteTexture(PassHandle pass, ResourceHandle resource,
                      ResourceUsage usage, const SubresourceRange &range = {});
    /**
     * @brief Declares that a pass writes a texture attachment.
     *
     * @param pass The writing pass.
     * @param resource The attachment texture.
     * @param usage How the attachment is used.
     * @param attachment The load/store/clear state of the attachment.
     * @param range The accessed subresource range.
     */
    void WriteTexture(PassHandle pass, ResourceHandle resource,
                      ResourceUsage usage, const AttachmentInfo &attachment,
                      const SubresourceRange &range = {});

    /**
     * @brief Declares that a pass reads a buffer.
     *
     * @param pass The reading pass.
     * @param resource The buffer read.
     * @param usage How the buffer is read.
     */
    void ReadBuffer(PassHandle pass, BufferHandle resource,
                    ResourceUsage usage);
    /**
     * @brief Declares that a pass writes a buffer.
     *
     * @param pass The writing pass.
     * @param resource The buffer written.
     * @param usage How the buffer is written.
     */
    void WriteBuffer(PassHandle pass, BufferHandle resource,
                     ResourceUsage usage);

    /**
     * @brief Marks the pass as a graph output so it is never culled.
     *
     * @param pass The pass to mark.
     * @param sideEffect True to treat the pass as having side effects.
     */
    void SetSideEffect(PassHandle pass, b8 sideEffect);
    /**
     * @brief Enables or disables automatic rendering scope wrapping for a
     * graphics pass.
     *
     * @param pass The pass to configure.
     * @param autoRendering True to wrap execution in a rendering scope.
     */
    void SetAutoRendering(PassHandle pass, b8 autoRendering);

    /**
     * @brief Compiles the graph into an executable plan.
     *
     * @param frameCount The number of frames in flight to allocate for.
     * @return b8 True if compilation succeeded; the graph is left uncompiled
     * on failure.
     */
    b8 Compile(u32 frameCount = 1);
    /**
     * @brief Executes the graph with its latest compiled plan.
     *
     * @param cmd The command buffer to record into.
     */
    void Execute(const std::shared_ptr<CommandBuffer> &cmd) const;
    /**
     * @brief Executes the graph with a specific compiled plan.
     *
     * @param cmd The command buffer to record into.
     * @param plan The plan to execute.
     */
    void Execute(const std::shared_ptr<CommandBuffer> &cmd,
                 const CompiledPlan &plan) const;

    /**
     * @brief Gets the image of a texture resource for a frame.
     *
     * @param handle The texture handle.
     * @param frameIndex The frame-in-flight index.
     * @return std::shared_ptr<Image> The image, or nullptr if invalid.
     */
    std::shared_ptr<Image> GetTexture(ResourceHandle handle,
                                      u32 frameIndex) const;
    /**
     * @brief Gets the storage buffer of a buffer resource for a frame.
     *
     * @param handle The buffer handle.
     * @param frameIndex The frame-in-flight index.
     * @return std::shared_ptr<StorageBufferImpl> The buffer, or nullptr if
     * invalid.
     */
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferHandle handle,
                                                 u32 frameIndex) const;

    /**
     * @brief Gets the latest compiled execution plan.
     *
     * @return const CompiledPlan& The compiled plan.
     */
    const CompiledPlan &GetPlan() const { return mPlan; }

    /**
     * @brief Checks whether the graph has been compiled.
     *
     * @return b8 True if the graph is compiled.
     */
    b8 IsCompiled() const;

    /**
     * @brief Clears all passes, resources, and compiled state.
     */
    void Reset();

    /** @brief Destroys the render graph and its resources. */
    ~RenderGraph();

private:
    friend class RgBuilder;
    friend struct RgContext;

    struct Lifetime {
        u32 FirstUse{0};
        u32 LastUse{0};
        ImageLayout FirstLayout{ImageLayout::Undefined};
        ImageUsage Usage{ImageUsage::None};
        b8 Live{false};
    };

    /**
     * @brief A physical memory slot shared by transient resources with
     * non-overlapping lifetimes.
     *
     * Image blocks own one memory heap per frame slot; every transient
     * texture assigned to the block is created as its own image bound into
     * those heaps (placed resources), so consecutive occupants share the
     * same VRAM. Heaps are carved out of the graph's retained transient
     * image pool, so heaps freed on a rebuild return their memory to the
     * pool instead of churning dedicated allocations. Buffer blocks alias by
     * sharing the buffer object itself.
     */
    struct PhysicalBlock {
        b8 IsBuffer{false};
        b8 Imported{false};
        u64 SizeBytes{0};
        u64 Alignment{1};
        u32 MemoryType{static_cast<u32>(-1)};
        u32 AvailableAfter{0};
        std::vector<std::shared_ptr<ImageHeap>> Heaps;
        std::vector<std::shared_ptr<StorageBufferImpl>> Buffers;
    };

    ResourceHandle RegisterTexture(const std::string &name,
                                   const TextureDescription &desc);
    BufferHandle RegisterBuffer(const std::string &name,
                                const BufferDescription &desc);

    void RecordTextureAccess(PassHandle pass, ResourceHandle resource,
                             ResourceUsage usage,
                             const AttachmentInfo &attachment, b8 hasAttachment,
                             const SubresourceRange &range);
    void RecordBufferAccess(PassHandle pass, BufferHandle resource,
                            ResourceUsage usage);

    void RegisterTextureRead(PassHandle pass, ResourceHandle resource);
    void RegisterTextureWrite(PassHandle pass, ResourceHandle resource);
    void RegisterBufferRead(PassHandle pass, BufferHandle resource);
    void RegisterBufferWrite(PassHandle pass, BufferHandle resource);

    void AddDependencyEdge(PassHandle producer, PassHandle consumer);

    b8 ValidateTextureAccess(PassHandle pass, ResourceHandle handle,
                             ResourceUsage usage, b8 write);
    b8 ValidateBufferAccess(PassHandle pass, BufferHandle handle,
                            ResourceUsage usage, b8 write);

    std::vector<PassHandle> CullDeadPasses();
    b8 TopologicalSort(const std::vector<PassHandle> &passes,
                       std::vector<PassHandle> &sorted) const;
    void BuildEdges();
    void ScanLifetimes(const std::vector<PassHandle> &passes);
    void AllocateTransientMemory(u32 frameCount);
    void ReleaseTransientMemory();
    void CompileBarriers(const std::vector<PassHandle> &passes);

    void EmitBarriers(const std::shared_ptr<CommandBuffer> &cmd,
                      const std::vector<Barrier> &barriers,
                      u32 frameIndex) const;

    std::shared_ptr<MemoryPool> mTransientImagePool;
    std::shared_ptr<MemoryPool> mTransientBufferPool;

    std::vector<ResourceEntry> mTextures;
    std::vector<BufferEntry> mBuffers;
    std::unordered_map<u32, std::vector<std::shared_ptr<Image>>>
        mImportedTextures;
    std::unordered_map<u32, std::vector<std::shared_ptr<StorageBufferImpl>>>
        mImportedBuffersData;

    std::vector<std::vector<std::shared_ptr<Image>>> mTextureImages;

    std::vector<RgPass> mPasses;

    std::vector<Lifetime> mTextureLifetimes;
    std::vector<Lifetime> mBufferLifetimes;

    std::vector<PhysicalBlock> mPhysicalBlocks;
    std::vector<AllocationHandle> mTextureAllocations;
    std::vector<AllocationHandle> mBufferAllocations;

    CompiledPlan mPlan;
    u32 mValidationErrorCount{0};
    b8 mCompiled{false};
};

/**
 * @brief A helper class to build a graph pass.
 *
 * This class is used to create resources and record resource accesses for a
 * specific pass in the setup function.
 */
class RgBuilder {
public:
    /**
     * @brief Constructs a builder for a pass.
     *
     * @param graph The graph the pass belongs to.
     * @param pass The pass being built.
     */
    RgBuilder(RenderGraph &graph, PassHandle pass);

    /**
     * @brief Creates a transient texture for the pass.
     *
     * @param name The debug name of the texture.
     * @param desc The texture description.
     * @return ResourceHandle The created texture handle.
     */
    ResourceHandle CreateTexture(const std::string &name,
                                 const TextureDescription &desc);
    /**
     * @brief Creates a transient buffer for the pass.
     *
     * @param name The debug name of the buffer.
     * @param desc The buffer description.
     * @return BufferHandle The created buffer handle.
     */
    BufferHandle CreateBuffer(const std::string &name,
                              const BufferDescription &desc);

    /**
     * @brief Declares a texture read by the pass.
     *
     * @param handle The texture handle.
     * @param usage How the texture is read.
     * @param range The accessed subresource range.
     */
    void ReadTexture(ResourceHandle handle, ResourceUsage usage,
                     const SubresourceRange &range = {});
    /**
     * @brief Declares a texture write by the pass.
     *
     * @param handle The texture handle.
     * @param usage How the texture is written.
     * @param range The accessed subresource range.
     */
    void WriteTexture(ResourceHandle handle, ResourceUsage usage,
                      const SubresourceRange &range = {});
    /**
     * @brief Declares a texture attachment write by the pass.
     *
     * @param handle The texture handle.
     * @param usage How the attachment is used.
     * @param attachment The load/store/clear state of the attachment.
     * @param range The accessed subresource range.
     */
    void WriteTexture(ResourceHandle handle, ResourceUsage usage,
                      const AttachmentInfo &attachment,
                      const SubresourceRange &range = {});

    /**
     * @brief Declares a buffer read by the pass.
     *
     * @param handle The buffer handle.
     * @param usage How the buffer is read.
     */
    void ReadBuffer(BufferHandle handle, ResourceUsage usage);
    /**
     * @brief Declares a buffer write by the pass.
     *
     * @param handle The buffer handle.
     * @param usage How the buffer is written.
     */
    void WriteBuffer(BufferHandle handle, ResourceUsage usage);

    /**
     * @brief Marks the pass as a graph output so it is never culled.
     *
     * @param sideEffect True to treat the pass as having side effects.
     */
    void SetSideEffect(b8 sideEffect);
    /**
     * @brief Enables or disables automatic rendering scope wrapping.
     *
     * @param autoRendering True to wrap execution in a rendering scope.
     */
    void SetAutoRendering(b8 autoRendering);

private:
    RenderGraph &mGraph;
    PassHandle mPass;
};
} // namespace SnowEngine

namespace std {
/**
 * @brief Hash specialization for ResourceHandle.
 */
template <> struct hash<SnowEngine::ResourceHandle> {
    /**
     * @brief Hashes a resource handle.
     *
     * @param h The handle to hash.
     * @return size_t The hash value.
     */
    size_t operator()(const SnowEngine::ResourceHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

/**
 * @brief Hash specialization for BufferHandle.
 */
template <> struct hash<SnowEngine::BufferHandle> {
    /**
     * @brief Hashes a buffer handle.
     *
     * @param h The handle to hash.
     * @return size_t The hash value.
     */
    size_t operator()(const SnowEngine::BufferHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

/**
 * @brief Hash specialization for PassHandle.
 */
template <> struct hash<SnowEngine::PassHandle> {
    /**
     * @brief Hashes a pass handle.
     *
     * @param h The handle to hash.
     * @return size_t The hash value.
     */
    size_t operator()(const SnowEngine::PassHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

/**
 * @brief Hash specialization for AllocationHandle.
 */
template <> struct hash<SnowEngine::AllocationHandle> {
    /**
     * @brief Hashes an allocation handle.
     *
     * @param h The handle to hash.
     * @return size_t The hash value.
     */
    size_t operator()(const SnowEngine::AllocationHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};
} // namespace std
