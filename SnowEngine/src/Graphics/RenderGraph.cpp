#include "RenderGraph.h"

#include <queue>
#include <unordered_map>

#include "Core/Logger.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine::RenderGraph {

std::shared_ptr<Image> ExecuteContext::GetTexture(ResourceID handle) const {
    return Graph->GetTexture(handle, FrameIndex);
}

std::shared_ptr<StorageBufferImpl>
ExecuteContext::GetBuffer(BufferID handle) const {
    return Graph->GetBuffer(handle, FrameIndex);
}

b8 IsWriteUsage(ResourceUsage usage) {
    return usage == ResourceUsage::ColorAttachment ||
           usage == ResourceUsage::DepthStencilAttachment ||
           usage == ResourceUsage::ShaderWrite ||
           usage == ResourceUsage::ComputeWrite ||
           usage == ResourceUsage::Resolve ||
           usage == ResourceUsage::TransferDst ||
           usage == ResourceUsage::Presentable;
}

ImageLayout DefaultLayoutForUsage(ResourceUsage usage) {
    switch (usage) {
    case ResourceUsage::ColorAttachment:
        return ImageLayout::ColorAttachment;
    case ResourceUsage::DepthStencilAttachment:
        return ImageLayout::DepthStencilAttachment;
    case ResourceUsage::InputAttachment:
    case ResourceUsage::ShaderRead:
    case ResourceUsage::Resolve:
        return ImageLayout::ShaderReadOnly;
    case ResourceUsage::ShaderWrite:
    case ResourceUsage::ComputeWrite:
    case ResourceUsage::ShaderReadStorage:
    case ResourceUsage::TransferSrc:
    case ResourceUsage::TransferDst:
        return ImageLayout::General;
    case ResourceUsage::Presentable:
        return ImageLayout::Present;
    default:
        return ImageLayout::Undefined;
    }
}

ResourceID RenderGraph::ImportTexture(const std::string &name,
                                      const TextureDesc &desc,
                                      std::shared_ptr<Image> image) {
    ResourceID id = static_cast<ResourceID>(mTextures.size());

    mTextures.push_back({id, name, desc, static_cast<PassID>(-1), {}});

    if (mPhysicalTextures.size() <= id) {
        mPhysicalTextures.resize(id + 1);
    }

    mPhysicalTextures[id].push_back(std::move(image));
    mImportedResources.insert(id);
    mCompiled = false;

    return id;
}

BufferID RenderGraph::ImportBuffer(const std::string &name,
                                   const BufferDesc &desc,
                                   std::shared_ptr<StorageBufferImpl> buffer) {
    BufferID id = static_cast<BufferID>(mBuffers.size());

    mBuffers.push_back({id, name, desc, static_cast<PassID>(-1), {}});

    if (mPhysicalBuffers.size() <= id) {
        mPhysicalBuffers.resize(id + 1);
    }

    mPhysicalBuffers[id].push_back(std::move(buffer));
    mImportedBuffers.insert(id);
    mCompiled = false;

    return id;
}

void RenderGraph::Compile(u32 frameCount) {
    std::vector<PassID> livePasses = CullDeadPasses();

    mSortedPasses = TopologicalSort(livePasses);
    CalculateResourceLifetimes(mSortedPasses);
    AllocateTransientMemory(frameCount);
    CompileBarriers(mSortedPasses);

    mCompiled = true;
}

void RenderGraph::Execute(const std::shared_ptr<CommandBuffer> &cmd) const {
    if (!mCompiled) {
        LOG_ERROR("RenderGraph: Execute() called before Compile().");
        return;
    }

    u32 frameIndex = cmd->GetCurrentFrameIndex();
    ExecuteContext ctx{this, frameIndex};

    for (ResourceID id = 0; id < static_cast<ResourceID>(mTextures.size());
         id++) {
        if (mImportedResources.contains(id)) {
            continue;
        }

        for (const auto &image : mPhysicalTextures[id]) {
            if (image) {
                image->ResetLayouts();
            }
        }
    }

    for (PassID id : mSortedPasses) {
        const PassNode &pass = mPasses[id];

        if (id < mBarrierOps.size()) {
            for (const BarrierOp &op : mBarrierOps[id]) {
                if (op.Kind == BarrierKind::BufferDependency) {
                    auto buffer = GetBuffer(op.Handle, frameIndex);
                    if (buffer) {
                        cmd->BufferMemoryBarrier(buffer.get());
                    }
                    continue;
                }

                const auto &image = GetTexture(op.Handle, frameIndex);
                if (image) {
                    image->ChangeLayout(cmd, op.NewLayout);
                }
            }
        }

        if (pass.ExecuteCallback) {
            pass.ExecuteCallback(ctx, cmd);
        } else {
            LOG_WARNING("RenderGraph: pass '{}' has no execute callback and "
                        "will be skipped.",
                        pass.Name);
        }
    }
}

std::shared_ptr<Image> RenderGraph::GetTexture(ResourceID handle,
                                               u32 frameIndex) const {
    if (handle >= mPhysicalTextures.size()) {
        return nullptr;
    }

    const auto &frames = mPhysicalTextures[handle];
    return frameIndex < frames.size() ? frames[frameIndex] : nullptr;
}

std::shared_ptr<StorageBufferImpl>
RenderGraph::GetBuffer(BufferID handle, u32 frameIndex) const {
    if (handle >= mPhysicalBuffers.size()) {
        return nullptr;
    }

    const auto &frames = mPhysicalBuffers[handle];
    return frameIndex < frames.size() ? frames[frameIndex] : nullptr;
}

b8 RenderGraph::IsCompiled() const { return mCompiled; }

void RenderGraph::Reset() {
    mTextures.clear();
    mPhysicalTextures.clear();
    mImportedResources.clear();
    mTextureLifetimes.clear();

    mBuffers.clear();
    mPhysicalBuffers.clear();
    mImportedBuffers.clear();
    mBufferLifetimes.clear();

    mPasses.clear();
    mSortedPasses.clear();
    mBarrierOps.clear();
    mCompiled = false;
}

ResourceID RenderGraph::RegisterTexture(const std::string &name,
                                        const TextureDesc &desc,
                                        PassID creatorPass) {
    ResourceID id = static_cast<ResourceID>(mTextures.size());
    mTextures.push_back({id, name, desc, creatorPass, {}});
    return id;
}

BufferID RenderGraph::RegisterBuffer(const std::string &name,
                                     const BufferDesc &desc,
                                     PassID creatorPass) {
    BufferID id = static_cast<BufferID>(mBuffers.size());
    mBuffers.push_back({id, name, desc, creatorPass, {}});
    return id;
}

void RenderGraph::RecordTextureAccess(PassID pass, ResourceID resource,
                                      ResourceUsage usage) {
    mPasses[pass].TextureAccesses.push_back({resource, usage});

    if (usage == ResourceUsage::ColorAttachment) {
        mPasses[pass].ColorOutputs.push_back(resource);
    }
}

void RenderGraph::RecordBufferAccess(PassID pass, BufferID resource,
                                     ResourceUsage usage) {
    mPasses[pass].BufferAccesses.push_back({resource, usage});
}

void RenderGraph::AddDependencyEdge(PassID producer, PassID consumer) {
    if (producer != static_cast<PassID>(-1) && producer != consumer) {
        mPasses[producer].Consumers.push_back(consumer);
    }
}

PassID RenderGraph::GetTextureProducer(ResourceID id) const {
    return mTextures[id].ProducerPass;
}

void RenderGraph::SetTextureProducer(ResourceID id, PassID producer) {
    mTextures[id].ProducerPass = producer;
}

void RenderGraph::SetPassDepthOutput(PassID pass, ResourceID handle) {
    if (!mPasses[pass].DepthOutput) {
        mPasses[pass].DepthOutput = handle;
    }
}

PassID RenderGraph::GetBufferProducer(BufferID id) const {
    return mBuffers[id].ProducerPass;
}

void RenderGraph::SetBufferProducer(BufferID id, PassID producer) {
    mBuffers[id].ProducerPass = producer;
}

b8 RenderGraph::ValidateTextureAccess(PassID pass, ResourceID handle,
                                      ResourceUsage usage, b8 write) {
    if (handle >= mTextures.size()) {
        LOG_ERROR("RenderGraph: pass {} accesses invalid texture handle {}.",
                  pass, handle);
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR("RenderGraph: pass {} accesses texture '{}' with usage "
                  "None.",
                  pass, mTextures[handle].Name);
        return false;
    }

    PassID producer = GetTextureProducer(handle);
    if (write && producer != static_cast<PassID>(-1) && producer != pass &&
        !mTextures[handle].Desc.MultiWriter) {
        LOG_ERROR("RenderGraph: texture '{}' is already written by pass {}; "
                  "pass {} overwrites it. Create a new transient resource "
                  "instead.",
                  mTextures[handle].Name, producer, pass);
        return false;
    } else if (!write && producer == static_cast<PassID>(-1) &&
               !mImportedResources.contains(handle)) {
        LOG_ERROR("RenderGraph: pass {} reads texture '{}' before it "
                  "is ever written.",
                  pass, mTextures[handle].Name);
        return false;
    }

    return true;
}

b8 RenderGraph::ValidateBufferAccess(PassID pass, BufferID handle,
                                     ResourceUsage usage, b8 write) {
    if (handle >= mBuffers.size()) {
        LOG_ERROR("RenderGraph: pass {} accesses invalid buffer handle {}.",
                  pass, handle);
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR("RenderGraph: pass {} accesses buffer '{}' with usage "
                  "None.",
                  pass, mBuffers[handle].Name);
        return false;
    }

    PassID producer = GetBufferProducer(handle);
    if (write && producer != static_cast<PassID>(-1) && producer != pass &&
        !mBuffers[handle].Desc.MultiWriter) {
        LOG_ERROR("RenderGraph: buffer '{}' is already written by pass {}; "
                  "pass {} overwrites it. Create a new transient resource "
                  "instead.",
                  mBuffers[handle].Name, producer, pass);
        return false;
    } else if (!write && producer == static_cast<PassID>(-1) &&
               !mImportedBuffers.contains(handle)) {
        LOG_ERROR("RenderGraph: pass {} reads buffer '{}' before it is "
                  "ever written.",
                  pass, mBuffers[handle].Name);
        return false;
    }

    return true;
}

void RenderGraph::CalculateResourceLifetimes(
    const std::vector<PassID> &passes) {
    mTextureLifetimes.assign(mTextures.size(), {});
    mBufferLifetimes.assign(mBuffers.size(), {});

    for (u32 order = 0; order < static_cast<u32>(passes.size()); ++order) {
        const PassNode &pass = mPasses[passes[order]];

        for (const auto &access : pass.TextureAccesses) {
            ResourceLifetime &life = mTextureLifetimes[access.Handle];
            if (!life.Live) {
                life.Live = true;
                life.FirstUse = order;
                life.FirstLayout = DefaultLayoutForUsage(access.Usage);
            }
            life.LastUse = order;
        }

        for (const auto &access : pass.BufferAccesses) {
            ResourceLifetime &life = mBufferLifetimes[access.Handle];
            if (!life.Live) {
                life.Live = true;
                life.FirstUse = order;
            }
            life.LastUse = order;
        }
    }
}

void RenderGraph::AllocateTransientMemory(u32 frameCount) {
    frameCount = frameCount == 0 ? 1 : frameCount;

    mPhysicalTextures.assign(mTextures.size(), {});
    for (ResourceID id = 0; id < static_cast<ResourceID>(mTextures.size());
         id++) {
        if (!mTextureLifetimes[id].Live) {
            continue;
        }

        if (mImportedResources.contains(id)) {
            auto &frames = mPhysicalTextures[id];
            std::shared_ptr<Image> shared =
                frames.empty() ? nullptr : frames.front();
            frames.assign(frameCount, shared);
            continue;
        }

        const TextureDesc &desc = mTextures[id].Desc;
        std::vector<std::shared_ptr<Image>> frames;
        frames.reserve(frameCount);
        for (u32 i = 0; i < frameCount; ++i) {
            frames.push_back(std::shared_ptr<Image>(Image::Create(
                desc.Size.x, desc.Size.y, desc.Format,
                mTextureLifetimes[id].FirstLayout, desc.ArrayLayers,
                desc.MipLevels, desc.SeparateViews)));
        }
        mPhysicalTextures[id] = std::move(frames);
    }

    mPhysicalBuffers.assign(mBuffers.size(), {});
    for (BufferID id = 0; id < static_cast<BufferID>(mBuffers.size()); ++id) {
        if (!mBufferLifetimes[id].Live) {
            continue;
        }

        if (mImportedBuffers.contains(id)) {
            auto &frames = mPhysicalBuffers[id];
            std::shared_ptr<StorageBufferImpl> shared =
                frames.empty() ? nullptr : frames.front();
            frames.assign(frameCount, shared);
            continue;
        }

        const BufferDesc &desc = mBuffers[id].Desc;
        std::vector<std::shared_ptr<StorageBufferImpl>> frames;
        frames.reserve(frameCount);
        for (u32 i = 0; i < frameCount; ++i) {
            frames.push_back(std::shared_ptr<StorageBufferImpl>(
                StorageBufferImpl::Create(static_cast<u32>(desc.Size))));
        }
        mPhysicalBuffers[id] = std::move(frames);
    }
}

void RenderGraph::CompileBarriers(const std::vector<PassID> &passes) {
    mBarrierOps.assign(mPasses.size(), {});
    std::vector<ImageLayout> currentLayout(mTextures.size(),
                                           ImageLayout::Undefined);
    std::vector<b8> textureWritten(mTextures.size(), false);
    std::vector<b8> bufferWritten(mBuffers.size(), false);

    for (PassID passId : passes) {
        const PassNode &pass = mPasses[passId];
        std::unordered_map<ResourceID, ImageLayout> passLayouts;

        for (const auto &access : pass.TextureAccesses) {
            ImageLayout desired = DefaultLayoutForUsage(access.Usage);
            if (desired == ImageLayout::Undefined) {
                continue;
            }

            auto it = passLayouts.find(access.Handle);
            if (it == passLayouts.end()) {
                passLayouts[access.Handle] = desired;
            } else if (it->second != desired) {
                it->second = ImageLayout::General;
            }
        }

        std::vector<BarrierOp> &ops = mBarrierOps[passId];
        for (const auto &[handle, layout] : passLayouts) {
            if (currentLayout[handle] != layout) {
                ops.push_back({BarrierKind::ImageLayout, handle, layout});
                currentLayout[handle] = layout;
            } else if (textureWritten[handle]) {
                ops.push_back({BarrierKind::ImageDependency, handle, layout});
            }
        }

        for (const auto &access : pass.BufferAccesses) {
            if (bufferWritten[access.Handle]) {
                ops.push_back({BarrierKind::BufferDependency, access.Handle,
                               ImageLayout::Undefined});
            }
        }

        for (const auto &access : pass.TextureAccesses) {
            if (IsWriteUsage(access.Usage)) {
                textureWritten[access.Handle] = true;
            }
        }
        for (const auto &access : pass.BufferAccesses) {
            if (IsWriteUsage(access.Usage)) {
                bufferWritten[access.Handle] = true;
            }
        }
    }
}

std::vector<PassID> RenderGraph::CullDeadPasses() {
    std::vector<b8> keep(mPasses.size(), false);
    std::vector<PassID> stack;

    for (const auto &pass : mPasses) {
        bool anchored = false;

        for (const auto &access : pass.TextureAccesses) {
            if (mImportedResources.contains(access.Handle) &&
                IsWriteUsage(access.Usage)) {
                anchored = true;
                break;
            }
        }

        for (const auto &access : pass.BufferAccesses) {
            if (mImportedBuffers.contains(access.Handle) &&
                IsWriteUsage(access.Usage)) {
                anchored = true;
                break;
            }
        }

        if (anchored) {
            keep[pass.Id] = true;
            stack.push_back(pass.Id);
        }
    }

    if (stack.empty() && !mPasses.empty()) {
        stack.push_back(mPasses.back().Id);
        keep[mPasses.back().Id] = true;
    }

    while (!stack.empty()) {
        PassID current = stack.back();
        stack.pop_back();

        for (const auto &access : mPasses[current].TextureAccesses) {
            PassID producer = GetTextureProducer(access.Handle);

            if (producer != static_cast<PassID>(-1) && !keep[producer]) {
                keep[producer] = true;
                stack.push_back(producer);
            }
        }

        for (const auto &access : mPasses[current].BufferAccesses) {
            PassID producer = GetBufferProducer(access.Handle);

            if (producer != static_cast<PassID>(-1) && !keep[producer]) {
                keep[producer] = true;
                stack.push_back(producer);
            }
        }
    }

    std::vector<PassID> livePasses;
    for (PassID i = 0; i < static_cast<PassID>(mPasses.size()); ++i) {
        if (keep[i]) {
            livePasses.push_back(i);
        }
    }

    return livePasses;
}

std::vector<PassID>
RenderGraph::TopologicalSort(const std::vector<PassID> &passes) {
    std::vector<PassID> sorted;
    std::unordered_map<PassID, u32> inDegree;
    std::unordered_map<PassID, std::vector<PassID>> adjList;

    for (const auto &passId : passes) {
        inDegree[passId] = 0;
    }

    for (const auto &passId : passes) {
        for (PassID consumer : mPasses[passId].Consumers) {
            if (inDegree.contains(consumer)) {
                adjList[passId].push_back(consumer);
                inDegree[consumer]++;
            }
        }
    }

    std::queue<PassID> zeroInDegree;
    for (const auto &[id, degree] : inDegree) {
        if (degree == 0) {
            zeroInDegree.push(id);
        }
    }

    while (!zeroInDegree.empty()) {
        PassID current = zeroInDegree.front();
        zeroInDegree.pop();
        sorted.push_back(current);

        for (PassID neighbor : adjList[current]) {
            inDegree[neighbor]--;
            if (inDegree[neighbor] == 0) {
                zeroInDegree.push(neighbor);
            }
        }
    }

    if (sorted.size() != passes.size()) {
        LOG_ERROR(
            "RenderGraph: cycle detected, topological sort produced {} of {} "
            "passes.",
            sorted.size(), passes.size());
        return {};
    }

    return sorted;
}

RenderGraphBuilder::RenderGraphBuilder(RenderGraph &graph, PassID pass)
    : mGraph(graph), mPass(pass) {}

ResourceID RenderGraphBuilder::CreateTexture(const std::string &name,
                                             const TextureDesc &desc) {
    return mGraph.RegisterTexture(name, desc, mPass);
}

BufferID RenderGraphBuilder::CreateBuffer(const std::string &name,
                                          const BufferDesc &desc) {
    return mGraph.RegisterBuffer(name, desc, mPass);
}

void RenderGraphBuilder::ReadTexture(ResourceID handle, ResourceUsage usage) {
    if (!mGraph.ValidateTextureAccess(mPass, handle, usage, false)) {
        return;
    }
    mGraph.AddDependencyEdge(mGraph.GetTextureProducer(handle), mPass);
    mGraph.RecordTextureAccess(mPass, handle, usage);
}

void RenderGraphBuilder::WriteTexture(ResourceID handle, ResourceUsage usage) {
    if (!mGraph.ValidateTextureAccess(mPass, handle, usage, true)) {
        return;
    }
    mGraph.SetTextureProducer(handle, mPass);
    mGraph.RecordTextureAccess(mPass, handle, usage);
    if (usage == ResourceUsage::DepthStencilAttachment) {
        mGraph.SetPassDepthOutput(mPass, handle);
    }
}

void RenderGraphBuilder::ReadBuffer(BufferID handle, ResourceUsage usage) {
    if (!mGraph.ValidateBufferAccess(mPass, handle, usage, false)) {
        return;
    }
    mGraph.AddDependencyEdge(mGraph.GetBufferProducer(handle), mPass);
    mGraph.RecordBufferAccess(mPass, handle, usage);
}

void RenderGraphBuilder::WriteBuffer(BufferID handle, ResourceUsage usage) {
    if (!mGraph.ValidateBufferAccess(mPass, handle, usage, true)) {
        return;
    }
    mGraph.SetBufferProducer(handle, mPass);
    mGraph.RecordBufferAccess(mPass, handle, usage);
}
} // namespace SnowEngine::RenderGraph
