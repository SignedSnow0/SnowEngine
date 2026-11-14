#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class CommandBuffer;
class StorageBufferImpl;
} // namespace SnowEngine

namespace SnowEngine::RenderGraph {
typedef u32 ResourceID;
typedef u32 BufferID;
typedef u32 PassID;

inline constexpr PassID InvalidPass = static_cast<PassID>(-1);

class RenderGraph;
class RenderGraphBuilder;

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

/**
 * @brief Represents the context of a render graph execution.
 *
 * This context is passed to the execute callback of each pass, allowing access
 * to the resources of the graph for the current frame.
 */
struct ExecuteContext {
    const RenderGraph *Graph{nullptr};
    u32 FrameIndex{0};
    PassID Pass{InvalidPass};

    std::shared_ptr<Image> GetTexture(ResourceID handle) const;
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferID handle) const;

    /**
     * @brief Builds the rendering targets declared by the current pass.
     *
     * Color targets keep their declaration order, which must match the color
     * attachment order of the bound pipeline. Only accesses declared with an
     * attachment usage (ColorAttachment, DepthStencilAttachment) are included.
     */
    RenderTargets GetRenderTargets() const;
};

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

struct TextureDesc {
    uvec3 Size;
    ImageFormat Format;
    u32 MipLevels{1};
    u32 ArrayLayers{1};
    u32 SampleCount{1};
    b8 SeparateViews{false};
    b8 Persistent{false};
};

struct BufferDesc {
    u64 Size{0};
    b8 Persistent{false};
};

/**
 * @brief Represents the information of a texture in the render graph.
 *
 * It is considered virtual because until compilation the render graph does not
 * know if the texture will be created or imported, or not utilized at all.
 *
 * Writers form a version chain: LastWriter is the pass that produced the
 * current version and Readers are the passes that consumed it since. A later
 * write waits for both the previous writer (write-after-write) and all of its
 * readers (write-after-read).
 */
struct VirtualTexture {
    ResourceID Handle;
    std::string Name;
    TextureDesc Desc;
    PassID LastWriter{InvalidPass};
    std::vector<PassID> Readers;
};

/**
 * @brief Represents the information of a buffer in the render graph.
 */
struct VirtualBuffer {
    BufferID Handle;
    std::string Name;
    BufferDesc Desc;
    PassID LastWriter{InvalidPass};
    std::vector<PassID> Readers;
};

enum class PassType {
    Graphics,
    Compute,
    Transfer,
};

struct SubresourceRange {
    u32 BaseMipLevel{0};
    u32 MipLevelCount{0};
    u32 BaseArrayLayer{0};
    u32 ArrayLayerCount{0};
};

struct ResourceAccess {
    ResourceID Handle;
    ResourceUsage Usage;
    AttachmentInfo Attachment{};
    b8 HasAttachment{false};
    SubresourceRange Range{};
};

/**
 * @brief Represents a pass in the render graph.
 *
 * A pass is a unit of work that can read and write resources.
 */
struct PassNode {
    PassID Id;
    std::string Name;
    PassType Type;

    std::vector<ResourceAccess> TextureAccesses;
    std::vector<ResourceAccess> BufferAccesses;
    std::vector<PassID> Consumers;
    std::vector<PassID> Producers;

    // A pass with side effects is an output of the graph even when it does not
    // write an imported resource (for example the final composite).
    b8 SideEffect{false};
    b8 AutoRendering{true};

    std::function<void(const ExecuteContext &,
                       const std::shared_ptr<CommandBuffer> &)>
        ExecuteCallback;
};

/**
 * @brief Represents a render graph.
 *
 * A render graph is a directed acyclic graph (DAG) of passes that can read and
 * write resources. It is responsible for managing the lifetime and barriers of
 * resources.
 *
 * External resources can be imported into the graph, these resources are
 * considered persistent and will not be managed by the graph.
 *
 * The graph cannot be executed until it is compiled, which will determine the
 * lifetime of resources and the order of passes. After compilation, the graph
 * can be executed multiple times until it is reset or modified.
 *
 * Compilation is atomic: if validation fails or the passes contain a cycle,
 * Compile() leaves the graph uncompiled and returns false instead of building
 * a partial barrier plan.
 *
 * The graph owns the layout/access state of the resources it schedules. That
 * state is not reset every frame; each compiled plan starts with an
 * unconditional dependency for the first access of every resource so the plan
 * is valid for every frame (the previous frame's last use set the layout the
 * next frame starts from).
 */
class RenderGraph {
public:
    template <typename PassData, typename SetupFunc, typename ExecuteFunc>
    PassData AddPass(const std::string &name, PassType type, SetupFunc &&setup,
                     ExecuteFunc &&execute) {
        PassID id = static_cast<PassID>(mPasses.size());

        PassNode passNode{
            .Id = id,
            .Name = name,
            .Type = type,
        };

        mPasses.push_back(passNode);

        RenderGraphBuilder builder(*this, id);

        PassData passData{};
        setup(builder, passData);

        mPasses[id].ExecuteCallback =
            [execute = std::forward<ExecuteFunc>(execute), data = passData](
                const ExecuteContext &ctx,
                const std::shared_ptr<CommandBuffer> &cmd) mutable {
                execute(data, ctx, cmd);
            };

        mCompiled = false;
        return passData;
    }

    ResourceID ImportTexture(const std::string &name, const TextureDesc &desc,
                             std::shared_ptr<Image> image);
    ResourceID ImportTexture(const std::string &name, const TextureDesc &desc,
                             std::vector<std::shared_ptr<Image>> images);
    BufferID ImportBuffer(const std::string &name, const BufferDesc &desc,
                          std::shared_ptr<StorageBufferImpl> buffer);
    BufferID
    ImportBuffer(const std::string &name, const BufferDesc &desc,
                 std::vector<std::shared_ptr<StorageBufferImpl>> buffers);
    b8 Compile(u32 frameCount = 1);
    void Execute(const std::shared_ptr<CommandBuffer> &cmd) const;
    std::shared_ptr<Image> GetTexture(ResourceID handle, u32 frameIndex) const;
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferID handle,
                                                 u32 frameIndex) const;

    b8 IsCompiled() const;

    void Reset();

private:
    friend class RenderGraphBuilder;
    friend struct ExecuteContext;

    struct ResourceLifetime {
        u32 FirstUse{0};
        u32 LastUse{0};
        ImageLayout FirstLayout{ImageLayout::Undefined};
        b8 Live{false};
    };

    enum class BarrierKind {
        Image,
        Buffer,
    };

    struct BarrierOp {
        BarrierKind Kind;
        u32 Handle;
        ImageLayout NewLayout;
        SubresourceRange Range;
    };

    ResourceID RegisterTexture(const std::string &name, const TextureDesc &desc,
                               PassID creatorPass);
    BufferID RegisterBuffer(const std::string &name, const BufferDesc &desc,
                            PassID creatorPass);

    void RecordTextureAccess(PassID pass, ResourceID resource,
                             ResourceUsage usage,
                             const AttachmentInfo &attachment, b8 hasAttachment,
                             const SubresourceRange &range);
    void RecordBufferAccess(PassID pass, BufferID resource,
                            ResourceUsage usage);

    void RegisterTextureRead(PassID pass, ResourceID resource);
    void RegisterTextureWrite(PassID pass, ResourceID resource);
    void RegisterBufferRead(PassID pass, BufferID resource);
    void RegisterBufferWrite(PassID pass, BufferID resource);

    void AddDependencyEdge(PassID producer, PassID consumer);

    b8 ValidateTextureAccess(PassID pass, ResourceID handle,
                             ResourceUsage usage, b8 write);
    b8 ValidateBufferAccess(PassID pass, BufferID handle, ResourceUsage usage,
                            b8 write);

    std::vector<PassID> CullDeadPasses() const;
    b8 TopologicalSort(const std::vector<PassID> &passes,
                       std::vector<PassID> &sorted) const;
    void CalculateResourceLifetimes(const std::vector<PassID> &passes);
    void AllocateTransientMemory(u32 frameCount);
    void CompileBarriers(const std::vector<PassID> &passes);

    std::vector<VirtualTexture> mTextures;
    std::vector<std::vector<std::shared_ptr<Image>>> mPhysicalTextures;
    std::unordered_map<ResourceID, std::vector<std::shared_ptr<Image>>>
        mImportedTextures;
    std::unordered_set<ResourceID> mImportedResources;
    std::vector<ResourceLifetime> mTextureLifetimes;

    std::vector<VirtualBuffer> mBuffers;
    std::vector<std::vector<std::shared_ptr<StorageBufferImpl>>>
        mPhysicalBuffers;
    std::unordered_map<BufferID,
                       std::vector<std::shared_ptr<StorageBufferImpl>>>
        mImportedBuffersData;
    std::unordered_set<BufferID> mImportedBuffers;
    std::vector<ResourceLifetime> mBufferLifetimes;

    std::vector<PassNode> mPasses;
    std::vector<PassID> mSortedPasses;
    std::vector<std::vector<BarrierOp>> mBarrierOps;
    u32 mValidationErrorCount{0};
    b8 mCompiled{false};
};

/**
 * @brief A helper class to build a render graph pass.
 *
 * This class is used to create resources and record resource accesses for a
 * specific pass in the setup function.
 */
class RenderGraphBuilder {
public:
    RenderGraphBuilder(RenderGraph &graph, PassID pass);

    ResourceID CreateTexture(const std::string &name, const TextureDesc &desc);
    BufferID CreateBuffer(const std::string &name, const BufferDesc &desc);

    void ReadTexture(ResourceID handle, ResourceUsage usage,
                     const SubresourceRange &range = {});
    void WriteTexture(ResourceID handle, ResourceUsage usage,
                      const SubresourceRange &range = {});
    void WriteTexture(ResourceID handle, ResourceUsage usage,
                      const AttachmentInfo &attachment,
                      const SubresourceRange &range = {});

    void ReadBuffer(BufferID handle, ResourceUsage usage);
    void WriteBuffer(BufferID handle, ResourceUsage usage);

    // Marks the pass as a graph output so it is never culled.
    void SetSideEffect(b8 sideEffect);
    void SetAutoRendering(b8 autoRendering);

private:
    RenderGraph &mGraph;
    PassID mPass;
};
} // namespace SnowEngine::RenderGraph
