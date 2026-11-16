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
struct RgContext;
class CommandBuffer;
class Image;
class StorageBufferImpl;

/**
 * @brief Describes a texture managed by the graph.
 *
 * Until compilation the graph does not know if the texture will be created or
 * imported, or not utilized at all. Created textures are allocated per frame
 * in flight; imported textures use the images provided by the caller.
 */
struct TextureDescription {
    u32 Width{0};
    u32 Height{0};
    ImageFormat Format{ImageFormat::Undefined};
    u32 MipLevels{1};
    u32 ArrayLayers{1};
    u32 SampleCount{1};
    b8 SeparateViews{false};
};

/**
 * @brief Describes a buffer managed by the graph.
 */
struct BufferDescription {
    u64 Size{0};
};

struct ResourceHandle {
    constexpr ResourceHandle() = default;
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    constexpr b8 operator==(const ResourceHandle &other) const {
        return mID == other.mID;
    }
    constexpr b8 operator!=(const ResourceHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit ResourceHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct std::hash<ResourceHandle>;
};

struct BufferHandle {
    constexpr BufferHandle() = default;
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    constexpr b8 operator==(const BufferHandle &other) const {
        return mID == other.mID;
    }
    constexpr b8 operator!=(const BufferHandle &other) const {
        return mID != other.mID;
    }

private:
    constexpr explicit BufferHandle(u32 id) : mID(id) {}
    u32 mID{static_cast<u32>(-1)};

    friend class RenderGraph;
    friend struct std::hash<BufferHandle>;
};

struct PassHandle {
    constexpr PassHandle() = default;
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    constexpr b8 operator==(const PassHandle &other) const {
        return mID == other.mID;
    }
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

struct AllocationHandle {
    constexpr AllocationHandle() = default;
    constexpr b8 IsValid() const { return mID != static_cast<u32>(-1); }

    constexpr b8 operator==(const AllocationHandle &other) const {
        return mID == other.mID;
    }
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
    None,
    ColorAttachment,
    DepthStencilAttachment,
    InputAttachment,
    ShaderRead,
    ShaderReadStorage,
    ShaderWrite,
    ComputeWrite,
    Resolve,
    TransferSrc,
    TransferDst,
    Presentable,
};

b8 IsWriteUsage(ResourceUsage usage);
b8 IsAttachmentUsage(ResourceUsage usage);
ImageLayout DefaultLayoutForUsage(ResourceUsage usage);

/**
 * @brief Describes how a pass uses a texture attachment.
 *
 * The graph uses this metadata to build the RenderingTargets handed back to
 * the pass.
 */
struct AttachmentInfo {
    AttachmentLoadOp Load{AttachmentLoadOp::DontCare};
    AttachmentStoreOp Store{AttachmentStoreOp::Store};
    ClearValue Clear{};
    u32 MipLevel{0};
    u32 ArrayLayer{0};
};

struct SubresourceRange {
    u32 BaseMipLevel{0};
    // 0 means "all mip levels from BaseMipLevel to the end of the image".
    u32 MipLevelCount{0};
    u32 BaseArrayLayer{0};
    // 0 means "all array layers from BaseArrayLayer to the end of the image".
    u32 ArrayLayerCount{0};
};

struct ResourceAccess {
    ResourceHandle Handle;
    ResourceUsage Usage{ResourceUsage::None};
    AttachmentInfo Attachment{};
    b8 HasAttachment{false};
    SubresourceRange Range{};
};

struct BufferAccess {
    BufferHandle Handle;
    ResourceUsage Usage{ResourceUsage::None};
};

enum class PassType {
    Graphics,
    Compute,
    Transfer,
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
    PassHandle WriterPass{};
    std::vector<PassHandle> ReaderPasses;
    b8 HasWriter() const { return WriterPass.IsValid(); }
};

struct ResourceEntry {
    std::string Name;
    TextureDescription Description;
    std::vector<ResourceVersion> Versions;
    b8 IsImported{false};
};

struct BufferEntry {
    std::string Name;
    BufferDescription Description;
    std::vector<ResourceVersion> Versions;
    b8 IsImported{false};
};

/**
 * @brief Represents a pass in the graph.
 *
 * A pass is a unit of work that can read and write resources.
 */
struct RgPass {
    PassHandle Id;
    std::string Name;
    PassType Type{PassType::Graphics};

    std::vector<ResourceAccess> TextureAccesses;
    std::vector<BufferAccess> BufferAccesses;
    std::vector<PassHandle> Dependencies;
    std::vector<PassHandle> Dependents;
    u32 InDegree{0};

    // A pass with side effects is an output of the graph even when it does
    // not write an imported resource (for example the final composite).
    b8 SideEffect{false};
    // Graphics passes automatically wrap their execute callback in a
    // rendering scope built from their declared attachments.
    b8 AutoRendering{true};
    b8 Alive{false};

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
    const RenderGraph *Graph{nullptr};
    u32 FrameIndex{0};
    PassHandle Pass{};

    std::shared_ptr<Image> GetTexture(ResourceHandle handle) const;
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
    b8 IsBuffer{false};
    ResourceHandle Texture{};
    BufferHandle Buffer{};
    ImageLayout NewLayout{ImageLayout::Undefined};
    SubresourceRange Range{};
    b8 IsAliasing{false};
    u32 AliasBefore{static_cast<u32>(-1)};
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
    std::vector<PassHandle> SortedPasses;
    std::vector<AllocationHandle> Allocations;
    std::vector<AllocationHandle> BufferAllocations;
    std::vector<std::vector<Barrier>> Barriers;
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
     * @brief Adds a pass without pass data.
     *
     * The setup callback receives the graph and the pass handle and records
     * resources and accesses directly on the graph.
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

    ResourceHandle CreateTexture(const std::string &name,
                                 const TextureDescription &desc);
    ResourceHandle ImportTexture(const std::string &name,
                                 const TextureDescription &desc,
                                 std::shared_ptr<Image> image);
    ResourceHandle ImportTexture(const std::string &name,
                                 const TextureDescription &desc,
                                 std::vector<std::shared_ptr<Image>> images);
    BufferHandle CreateBuffer(const std::string &name,
                              const BufferDescription &desc);
    BufferHandle ImportBuffer(const std::string &name,
                              const BufferDescription &desc,
                              std::shared_ptr<StorageBufferImpl> buffer);
    BufferHandle
    ImportBuffer(const std::string &name, const BufferDescription &desc,
                 std::vector<std::shared_ptr<StorageBufferImpl>> buffers);

    void ReadTexture(PassHandle pass, ResourceHandle resource,
                     ResourceUsage usage, const SubresourceRange &range = {});
    void WriteTexture(PassHandle pass, ResourceHandle resource,
                      ResourceUsage usage, const SubresourceRange &range = {});
    void WriteTexture(PassHandle pass, ResourceHandle resource,
                      ResourceUsage usage, const AttachmentInfo &attachment,
                      const SubresourceRange &range = {});

    void ReadBuffer(PassHandle pass, BufferHandle resource,
                    ResourceUsage usage);
    void WriteBuffer(PassHandle pass, BufferHandle resource,
                     ResourceUsage usage);

    // Marks the pass as a graph output so it is never culled.
    void SetSideEffect(PassHandle pass, b8 sideEffect);
    void SetAutoRendering(PassHandle pass, b8 autoRendering);

    b8 Compile(u32 frameCount = 1);
    void Execute(const std::shared_ptr<CommandBuffer> &cmd) const;
    void Execute(const std::shared_ptr<CommandBuffer> &cmd,
                 const CompiledPlan &plan) const;

    std::shared_ptr<Image> GetTexture(ResourceHandle handle,
                                      u32 frameIndex) const;
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferHandle handle,
                                                 u32 frameIndex) const;

    const CompiledPlan &GetPlan() const { return mPlan; }

    b8 IsCompiled() const;

    void Reset();

    ~RenderGraph();

private:
    friend class RgBuilder;
    friend struct RgContext;

    struct Lifetime {
        u32 FirstUse{0};
        u32 LastUse{0};
        ImageLayout FirstLayout{ImageLayout::Undefined};
        b8 Live{false};
    };

    /**
     * @brief A physical memory slot shared by transient resources with
     * non-overlapping lifetimes.
     *
     * Image blocks own one memory heap per frame slot; every transient
     * texture assigned to the block is created as its own image bound into
     * those heaps (placed resources), so consecutive occupants share the
     * same VRAM. Buffer blocks alias by sharing the buffer object itself.
     */
    struct PhysicalBlock {
        b8 IsBuffer{false};
        b8 Imported{false};
        // Capacity in bytes of each per-frame heap. Image blocks only.
        u64 SizeBytes{0};
        u32 AvailableAfter{0};
        // Shared ownership of the per-frame heaps (one per frame slot).
        // Image blocks only; heaps are freed when the last image bound to
        // them is destroyed.
        std::vector<std::shared_ptr<void>> Heaps;
        // Buffers stored in this block (created or imported). Images are not
        // stored here; they live per resource in the graph so that every
        // occupant of a block has its own image objects and views.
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
    static u64 AllocSize(const TextureDescription &desc);
    void AllocateTransientMemory(u32 frameCount);
    void ReleaseTransientMemory();
    void CompileBarriers(const std::vector<PassHandle> &passes);

    void EmitBarriers(const std::shared_ptr<CommandBuffer> &cmd,
                      const std::vector<Barrier> &barriers,
                      u32 frameIndex) const;

    std::vector<ResourceEntry> mTextures;
    std::vector<BufferEntry> mBuffers;
    std::unordered_map<u32, std::vector<std::shared_ptr<Image>>>
        mImportedTextures;
    std::unordered_map<u32, std::vector<std::shared_ptr<StorageBufferImpl>>>
        mImportedBuffersData;

    // Physical image of every texture for every frame slot, transient or
    // imported. Textures assigned to the same physical block are distinct
    // images bound into the same memory.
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
    RgBuilder(RenderGraph &graph, PassHandle pass);

    ResourceHandle CreateTexture(const std::string &name,
                                 const TextureDescription &desc);
    BufferHandle CreateBuffer(const std::string &name,
                              const BufferDescription &desc);

    void ReadTexture(ResourceHandle handle, ResourceUsage usage,
                     const SubresourceRange &range = {});
    void WriteTexture(ResourceHandle handle, ResourceUsage usage,
                      const SubresourceRange &range = {});
    void WriteTexture(ResourceHandle handle, ResourceUsage usage,
                      const AttachmentInfo &attachment,
                      const SubresourceRange &range = {});

    void ReadBuffer(BufferHandle handle, ResourceUsage usage);
    void WriteBuffer(BufferHandle handle, ResourceUsage usage);

    // Marks the pass as a graph output so it is never culled.
    void SetSideEffect(b8 sideEffect);
    void SetAutoRendering(b8 autoRendering);

private:
    RenderGraph &mGraph;
    PassHandle mPass;
};
} // namespace SnowEngine

namespace std {
template <> struct hash<SnowEngine::ResourceHandle> {
    size_t operator()(const SnowEngine::ResourceHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

template <> struct hash<SnowEngine::BufferHandle> {
    size_t operator()(const SnowEngine::BufferHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

template <> struct hash<SnowEngine::PassHandle> {
    size_t operator()(const SnowEngine::PassHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};

template <> struct hash<SnowEngine::AllocationHandle> {
    size_t operator()(const SnowEngine::AllocationHandle &h) const noexcept {
        return hash<u32>{}(h.mID);
    }
};
} // namespace std
