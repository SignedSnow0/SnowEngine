#pragma once

#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine::RenderGraph {
typedef u32 ResourceID;
typedef u32 PassID;

enum class ResourceUsage {
    None,
    ColorAttachment,
    DepthStencilAttachment,
    ShaderRead,
    ComputeWrite,
    TransferSrc,
    TransferDst,
};

struct TextureDesc {
    uvec3 Size;
    ImageFormat Format;
};

struct VirtualTexture {
    ResourceID Handle;
    std::string Name;
    TextureDesc Desc;
    PassID ProducerPass{-1};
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

struct PassNode {
    PassID Id;
    std::string Name;
    PassType Type;

    std::vector<ResourceAccess> ResourceAccesses;
    std::vector<PassID> Consumers;

    std::vector<ResourceID> ColorOutputs;
    ResourceID DepthOutput = std::numeric_limits<ResourceID>::max();

    std::function<void(const std::shared_ptr<CommandBuffer> &)> ExecuteCallback;
};

class RenderGraphBuilder;
class RenderGraph {
public:
    RenderGraph() = default;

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
            [execute = std::forward<ExecuteFunc>(execute),
             data = passData](const std::shared_ptr<CommandBuffer> &cmd) {
                execute(data, cmd);
            };

        return passData;
    }

    ResourceID ImportTexture(const std::string &name, const TextureDesc &desc,
                             std::shared_ptr<Image> image) {
        ResourceID id = static_cast<ResourceID>(mTextures.size());

        mTextures.push_back({id, name, desc, static_cast<PassID>(-1), {}});

        if (mPhysicalTextures.size() <= id) {
            mPhysicalTextures.resize(id + 1);
        }

        mPhysicalTextures[id] = image;
        mImportedResources.insert(id);
        return id;
    }

    void Compile() {
        std::vector<PassID> livePasses = CullDeadPasses();

        mSortedPasses = TopologicalSort(livePasses);
        // CalculateResourceLifetimes(mSortedPasses);
        // AllocateTransientMemory();
        // CompileBarriers();
    }

private:
    friend class RenderGraphBuilder;

    ResourceID RegisterTexture(const std::string &name, const TextureDesc &desc,
                               PassID creatorPass) {
        ResourceID id = static_cast<ResourceID>(mTextures.size());
        mTextures.push_back({id, name, desc, creatorPass, {}});
        return id;
    }

    void RecordResourceAccess(PassID pass, ResourceID resource,
                              ResourceUsage usage) {
        mPasses[pass].ResourceAccesses.push_back({resource, usage});

        if (usage == ResourceUsage::ColorAttachment) {
            mPasses[pass].ColorOutputs.push_back(resource);
        }
    }

    void AddDependencyEdge(PassID producer, PassID consumer) {
        if (producer != static_cast<PassID>(-1) && producer != consumer) {
            mPasses[producer].Consumers.push_back(consumer);
        }
    }

    PassID GetTextureProducer(ResourceID id) const {
        return mTextures[id].ProducerPass;
    }

    void SetTextureProducer(ResourceID id, PassID producer) {
        mTextures[id].ProducerPass = producer;
    }

    std::vector<VirtualTexture> mTextures;
    std::vector<std::shared_ptr<Image>> mPhysicalTextures;
    std::unordered_set<ResourceID> mImportedResources;
    std::vector<PassNode> mPasses;
    std::vector<PassID> mSortedPasses;

    std::vector<PassID> CullDeadPasses();
    std::vector<PassID> TopologicalSort(const std::vector<PassID> &passes);
    // void CalculateResourceLifetimes(const std::vector<PassID> &passes);
    // void AllocateTransientMemory();
    // void CompileBarriers();
};

class RenderGraphBuilder {
public:
    RenderGraphBuilder(RenderGraph &graph, PassID pass)
        : mGraph(graph), mPass(pass) {}

    ResourceID CreateTexture(const std::string &name, const TextureDesc &desc) {
        return mGraph.RegisterTexture(name, desc, mPass);
    }

    void ReadTexture(ResourceID handle, ResourceUsage usage) {
        mGraph.AddDependencyEdge(mGraph.GetTextureProducer(handle), mPass);
        mGraph.RecordResourceAccess(mPass, handle, usage);
    }

    void WriteTexture(ResourceID handle, ResourceUsage usage) {
        mGraph.SetTextureProducer(handle, mPass);
        mGraph.RecordResourceAccess(mPass, handle, usage);
    }

private:
    RenderGraph &mGraph;
    PassID mPass;
};
} // namespace SnowEngine::RenderGraph