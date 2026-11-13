#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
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

class RenderGraph;
class RenderGraphBuilder;

/**
 * @brief Represents the context of a render graph execution.
 *
 * This context is passed to the execute callback of each pass, allowing access
 * to the resources of the graph for the current frame.
 */
struct ExecuteContext {
    const RenderGraph *Graph{nullptr};
    u32 FrameIndex{0};

    std::shared_ptr<Image> GetTexture(ResourceID handle) const;
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferID handle) const;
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
ImageLayout DefaultLayoutForUsage(ResourceUsage usage);

struct TextureDesc {
    uvec3 Size;
    ImageFormat Format;
    u32 MipLevels{1};
    u32 ArrayLayers{1};
    u32 SampleCount{1};
    b8 SeparateViews{false};
    b8 Persistent{false};
    b8 MultiWriter{false};
};

struct BufferDesc {
    u64 Size{0};
    b8 Persistent{false};
    b8 MultiWriter{false};
};

/**
 * @brief Represents the information of a texture in the render graph.
 *
 * It is considered virtual because until compilation the render graph does not
 * know if the texture will be created or imported, or not utilized at all.
 *
 */
struct VirtualTexture {
    ResourceID Handle;
    std::string Name;
    TextureDesc Desc;
    PassID ProducerPass{static_cast<PassID>(-1)};
    std::vector<PassID> ConsumerPasses;
};

/**
 * @brief Represents the information of a buffer in the render graph.
 *
 * It is considered virtual because until compilation the render graph does not
 * know if the buffer will be created or imported, or not utilized at all.
 *
 */
struct VirtualBuffer {
    BufferID Handle;
    std::string Name;
    BufferDesc Desc;
    PassID ProducerPass{static_cast<PassID>(-1)};
    std::vector<PassID> ConsumerPasses;
};

enum class PassType {
    Graphics,
    Compute,
    Transfer,
};

struct ResourceAccess {
    ResourceID Handle;
    ResourceUsage Usage;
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

    std::vector<ResourceID> ColorOutputs;
    std::optional<ResourceID> DepthOutput;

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
        PassNode &pass = mPasses.back();

        RenderGraphBuilder builder(*this, id);

        PassData passData{};
        setup(builder, passData);

        pass.ExecuteCallback =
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
    BufferID ImportBuffer(const std::string &name, const BufferDesc &desc,
                          std::shared_ptr<StorageBufferImpl> buffer);
    void Compile(u32 frameCount = 1);
    void Execute(const std::shared_ptr<CommandBuffer> &cmd) const;

    std::shared_ptr<Image> GetTexture(ResourceID handle, u32 frameIndex) const;
    std::shared_ptr<StorageBufferImpl> GetBuffer(BufferID handle,
                                                 u32 frameIndex) const;

    b8 IsCompiled() const;

    void Reset();

private:
    friend class RenderGraphBuilder;

    struct ResourceLifetime {
        u32 FirstUse{0};
        u32 LastUse{0};
        ImageLayout FirstLayout{ImageLayout::Undefined};
        b8 Live{false};
    };

    enum class BarrierKind {
        ImageLayout,
        ImageDependency,
        BufferDependency,
    };

    struct BarrierOp {
        BarrierKind Kind;
        ResourceID Handle;
        ImageLayout NewLayout;
    };

    ResourceID RegisterTexture(const std::string &name, const TextureDesc &desc,
                               PassID creatorPass);
    BufferID RegisterBuffer(const std::string &name, const BufferDesc &desc,
                            PassID creatorPass);

    void RecordTextureAccess(PassID pass, ResourceID resource,
                             ResourceUsage usage);
    void RecordBufferAccess(PassID pass, BufferID resource,
                            ResourceUsage usage);

    void AddDependencyEdge(PassID producer, PassID consumer);

    PassID GetTextureProducer(ResourceID id) const;
    void SetTextureProducer(ResourceID id, PassID producer);

    void SetPassDepthOutput(PassID pass, ResourceID handle);

    PassID GetBufferProducer(BufferID id) const;
    void SetBufferProducer(BufferID id, PassID producer);

    b8 ValidateTextureAccess(PassID pass, ResourceID handle,
                             ResourceUsage usage, b8 write);
    b8 ValidateBufferAccess(PassID pass, BufferID handle, ResourceUsage usage,
                            b8 write);

    std::vector<PassID> CullDeadPasses();
    std::vector<PassID> TopologicalSort(const std::vector<PassID> &passes);
    void CalculateResourceLifetimes(const std::vector<PassID> &passes);
    void AllocateTransientMemory(u32 frameCount);
    void CompileBarriers(const std::vector<PassID> &passes);

    std::vector<VirtualTexture> mTextures;
    std::vector<std::vector<std::shared_ptr<Image>>> mPhysicalTextures;
    std::unordered_set<ResourceID> mImportedResources;
    std::vector<ResourceLifetime> mTextureLifetimes;

    std::vector<VirtualBuffer> mBuffers;
    std::vector<std::vector<std::shared_ptr<StorageBufferImpl>>>
        mPhysicalBuffers;
    std::unordered_set<BufferID> mImportedBuffers;
    std::vector<ResourceLifetime> mBufferLifetimes;

    std::vector<PassNode> mPasses;
    std::vector<PassID> mSortedPasses;
    std::vector<std::vector<BarrierOp>> mBarrierOps;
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

    void ReadTexture(ResourceID handle, ResourceUsage usage);
    void WriteTexture(ResourceID handle, ResourceUsage usage);

    void ReadBuffer(BufferID handle, ResourceUsage usage);
    void WriteBuffer(BufferID handle, ResourceUsage usage);

private:
    RenderGraph &mGraph;
    PassID mPass;
};
} // namespace SnowEngine::RenderGraph