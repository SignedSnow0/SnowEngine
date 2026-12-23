#include "RenderGraph.h"

#include <algorithm>
#include <functional>
#include <queue>
#include <unordered_map>
#include <unordered_set>

#include "Core/Logger.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/MemoryPool.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
std::shared_ptr<Image> RgContext::GetTexture(ResourceHandle handle) const {
    return Graph->GetTexture(handle, FrameIndex);
}

std::shared_ptr<StorageBufferImpl>
RgContext::GetBuffer(BufferHandle handle) const {
    return Graph->GetBuffer(handle, FrameIndex);
}

RenderTargets RgContext::GetRenderTargets() const {
    RenderTargets targets;

    if (!Graph || !Pass.IsValid() || Pass.mID >= Graph->mPasses.size()) {
        return targets;
    }

    const RgPass &pass = Graph->mPasses[Pass.mID];
    for (const ResourceAccess &access : pass.TextureAccesses) {
        if (!access.HasAttachment || !IsAttachmentUsage(access.Usage)) {
            continue;
        }

        std::shared_ptr<Image> image =
            Graph->GetTexture(access.Handle, FrameIndex);
        if (!image) {
            continue;
        }

        RenderImage target{
            .Image = image.get(),
            .ClearValue = access.Attachment.Clear,
            .MipLevel = access.Attachment.MipLevel,
            .ArrayLayer = access.Attachment.ArrayLayer,
            .LoadOp = access.Attachment.Load,
            .StoreOp = access.Attachment.Store,
        };

        if (access.Usage == ResourceUsage::ColorAttachment) {
            targets.ColorTargets.push_back(target);
        } else {
            targets.DepthTarget = target;
        }
    }

    return targets;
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

b8 IsAttachmentUsage(ResourceUsage usage) {
    return usage == ResourceUsage::ColorAttachment ||
           usage == ResourceUsage::DepthStencilAttachment;
}

ImageLayout DefaultLayoutForUsage(ResourceUsage usage) {
    switch (usage) {
    case ResourceUsage::ColorAttachment:
    case ResourceUsage::Resolve:
        return ImageLayout::ColorAttachment;
    case ResourceUsage::DepthStencilAttachment:
        return ImageLayout::DepthStencilAttachment;
    case ResourceUsage::InputAttachment:
    case ResourceUsage::ShaderRead:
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

ResourceHandle RenderGraph::CreateTexture(const std::string &name,
                                          const TextureDescription &desc) {
    return RegisterTexture(name, desc);
}

ResourceHandle RenderGraph::ImportTexture(const std::string &name,
                                          const TextureDescription &desc,
                                          std::shared_ptr<Image> image) {
    return ImportTexture(name, desc,
                         std::vector<std::shared_ptr<Image>>{std::move(image)});
}

ResourceHandle
RenderGraph::ImportTexture(const std::string &name,
                           const TextureDescription &desc,
                           std::vector<std::shared_ptr<Image>> images) {
    ResourceHandle handle = RegisterTexture(name, desc);

    mImportedTextures[handle.mID] = std::move(images);
    mTextures[handle.mID].IsImported = true;
    mCompiled = false;

    return handle;
}

BufferHandle RenderGraph::CreateBuffer(const std::string &name,
                                       const BufferDescription &desc) {
    return RegisterBuffer(name, desc);
}

BufferHandle
RenderGraph::ImportBuffer(const std::string &name,
                          const BufferDescription &desc,
                          std::shared_ptr<StorageBufferImpl> buffer) {
    return ImportBuffer(
        name, desc,
        std::vector<std::shared_ptr<StorageBufferImpl>>{std::move(buffer)});
}

BufferHandle RenderGraph::ImportBuffer(
    const std::string &name, const BufferDescription &desc,
    std::vector<std::shared_ptr<StorageBufferImpl>> buffers) {
    BufferHandle handle = RegisterBuffer(name, desc);

    mImportedBuffersData[handle.mID] = std::move(buffers);
    mBuffers[handle.mID].IsImported = true;
    mCompiled = false;

    return handle;
}

void RenderGraph::ReadTexture(PassHandle pass, ResourceHandle resource,
                              ResourceUsage usage,
                              const SubresourceRange &range) {
    if (!ValidateTextureAccess(pass, resource, usage, false)) {
        return;
    }
    RegisterTextureRead(pass, resource);
    RecordTextureAccess(pass, resource, usage, {}, false, range);
}

void RenderGraph::WriteTexture(PassHandle pass, ResourceHandle resource,
                               ResourceUsage usage,
                               const SubresourceRange &range) {
    if (!ValidateTextureAccess(pass, resource, usage, true)) {
        return;
    }
    RegisterTextureWrite(pass, resource);
    RecordTextureAccess(pass, resource, usage, {}, false, range);
}

void RenderGraph::WriteTexture(PassHandle pass, ResourceHandle resource,
                               ResourceUsage usage,
                               const AttachmentInfo &attachment,
                               const SubresourceRange &range) {
    if (!ValidateTextureAccess(pass, resource, usage, true)) {
        return;
    }
    RegisterTextureWrite(pass, resource);
    RecordTextureAccess(pass, resource, usage, attachment, true, range);
}

void RenderGraph::ReadBuffer(PassHandle pass, BufferHandle resource,
                             ResourceUsage usage) {
    if (!ValidateBufferAccess(pass, resource, usage, false)) {
        return;
    }
    RegisterBufferRead(pass, resource);
    RecordBufferAccess(pass, resource, usage);
}

void RenderGraph::WriteBuffer(PassHandle pass, BufferHandle resource,
                              ResourceUsage usage) {
    if (!ValidateBufferAccess(pass, resource, usage, true)) {
        return;
    }
    RegisterBufferWrite(pass, resource);
    RecordBufferAccess(pass, resource, usage);
}

void RenderGraph::SetSideEffect(PassHandle pass, b8 sideEffect) {
    if (!pass.IsValid() || pass.mID >= mPasses.size()) {
        return;
    }
    mPasses[pass.mID].SideEffect = sideEffect;
    mCompiled = false;
}

void RenderGraph::SetAutoRendering(PassHandle pass, b8 autoRendering) {
    if (!pass.IsValid() || pass.mID >= mPasses.size()) {
        return;
    }
    mPasses[pass.mID].AutoRendering = autoRendering;
    mCompiled = false;
}

b8 RenderGraph::Compile(u32 frameCount) {
    mCompiled = false;
    frameCount = frameCount == 0 ? 1 : frameCount;

    if (mValidationErrorCount > 0) {
        LOG_ERROR(
            "Rendergraph: compilation aborted: {} validation error(s) were "
            "reported while building the graph.",
            mValidationErrorCount);
        return false;
    }

    const std::vector<PassHandle> livePasses = CullDeadPasses();
    if (!mPasses.empty() && livePasses.empty()) {
        LOG_ERROR("Rendergraph: compilation aborted: no pass is anchored to an "
                  "output. Mark the final pass with SetSideEffect() or write "
                  "to an imported resource.");
        return false;
    }

    BuildEdges();

    std::vector<PassHandle> sortedPasses;
    if (!TopologicalSort(livePasses, sortedPasses)) {
        LOG_ERROR(
            "Rendergraph: compilation aborted. The graph contains a cycle.");
        return false;
    }

    mPlan = {};
    mPlan.SortedPasses = std::move(sortedPasses);
    ScanLifetimes(mPlan.SortedPasses);
    AllocateTransientMemory(frameCount);
    mPlan.Allocations = mTextureAllocations;
    mPlan.BufferAllocations = mBufferAllocations;
    CompileBarriers(mPlan.SortedPasses);

    mCompiled = true;

    u32 barrierCount = 0;
    u32 aliasingCount = 0;
    for (const auto &ops : mPlan.Barriers) {
        for (const Barrier &op : ops) {
            ++barrierCount;
            aliasingCount += op.IsAliasing ? 1 : 0;
        }
    }

    u64 aliasedBytes = 0;
    for (const PhysicalBlock &block : mPhysicalBlocks) {
        if (!block.IsBuffer && !block.Imported) {
            aliasedBytes += block.SizeBytes;
        }
    }

    u32 culledCount =
        static_cast<u32>(mPasses.size() - mPlan.SortedPasses.size());
    LOG_INFO(
        "Rendergraph: compiled {} of {} passes ({} culled) across {} frame(s) "
        "with {} barrier(s) ({} aliasing) in {} image block(s) "
        "({} MB aliased).",
        mPlan.SortedPasses.size(), mPasses.size(), culledCount, frameCount,
        barrierCount, aliasingCount,
        std::count_if(mPhysicalBlocks.begin(), mPhysicalBlocks.end(),
                      [](const PhysicalBlock &block) {
                          return !block.IsBuffer && !block.Imported;
                      }),
        aliasedBytes / (1024 * 1024));

    return true;
}

void RenderGraph::Execute(const std::shared_ptr<CommandBuffer> &cmd) const {
    if (!mCompiled) {
        LOG_ERROR(
            "Rendergraph: Execute() called before a successful Compile().");
        return;
    }

    Execute(cmd, mPlan);
}

void RenderGraph::Execute(const std::shared_ptr<CommandBuffer> &cmd,
                          const CompiledPlan &plan) const {
    u32 frameIndex = cmd->GetCurrentFrameIndex();
    RgContext ctx{this, frameIndex, PassHandle{}};

    for (u32 orderId{0}; orderId < plan.SortedPasses.size(); ++orderId) {
        PassHandle passHandle = plan.SortedPasses[orderId];
        const RgPass &pass = mPasses[passHandle.mID];

        if (!pass.Alive) {
            continue;
        }

        EmitBarriers(cmd, plan.Barriers[orderId], frameIndex);

        ctx.Pass = passHandle;

        b8 rendering = false;
        cmd->BeginDebugLabel(pass.Name);
        if (pass.AutoRendering && pass.Type == PassType::Graphics) {
            const RenderTargets targets = ctx.GetRenderTargets();
            if (!targets.ColorTargets.empty() || targets.DepthTarget.Image) {
                uvec2 extent{0, 0};
                if (!targets.ColorTargets.empty() &&
                    targets.ColorTargets.front().Image) {
                    extent = targets.ColorTargets.front().Image->GetExtent();
                } else if (targets.DepthTarget.Image) {
                    extent = targets.DepthTarget.Image->GetExtent();
                }

                cmd->BeginRendering(targets, extent, ivec2{0, 0});
                rendering = true;
            }
        }

        if (pass.ExecuteCallback) {
            pass.ExecuteCallback(ctx, cmd);
        } else {
            LOG_WARNING(
                "Rendergraph: pass '{}' has no execute callback and will be "
                "skipped.",
                pass.Name);
        }

        if (rendering) {
            cmd->EndRendering();
        }
        cmd->EndDebugLabel();
    }
}

std::shared_ptr<Image> RenderGraph::GetTexture(ResourceHandle handle,
                                               u32 frameIndex) const {
    if (!handle.IsValid() || handle.mID >= mTextureImages.size()) {
        return nullptr;
    }

    const std::vector<std::shared_ptr<Image>> &frames =
        mTextureImages[handle.mID];
    return frameIndex < frames.size() ? frames[frameIndex] : nullptr;
}

std::shared_ptr<StorageBufferImpl>
RenderGraph::GetBuffer(BufferHandle handle, u32 frameIndex) const {
    if (!handle.IsValid() || handle.mID >= mBufferAllocations.size()) {
        return nullptr;
    }

    AllocationHandle allocation = mBufferAllocations[handle.mID];
    if (!allocation.IsValid() || allocation.mID >= mPhysicalBlocks.size()) {
        return nullptr;
    }

    const PhysicalBlock &block = mPhysicalBlocks[allocation.mID];
    return frameIndex < block.Buffers.size() ? block.Buffers[frameIndex]
                                             : nullptr;
}

b8 RenderGraph::IsCompiled() const { return mCompiled; }

RenderGraph::~RenderGraph() { ReleaseTransientMemory(); }

void RenderGraph::Reset() {
    ReleaseTransientMemory();

    mTextures.clear();
    mBuffers.clear();
    mImportedTextures.clear();
    mImportedBuffersData.clear();

    mPasses.clear();

    mTextureLifetimes.clear();
    mBufferLifetimes.clear();

    mTextureAllocations.clear();
    mBufferAllocations.clear();

    mPlan = {};
    mValidationErrorCount = 0;
    mCompiled = false;
}

ResourceHandle RenderGraph::RegisterTexture(const std::string &name,
                                            const TextureDescription &desc) {
    ResourceHandle handle(static_cast<u32>(mTextures.size()));

    ResourceEntry entry;
    entry.Name = name;
    entry.Description = desc;
    entry.Versions.emplace_back();
    entry.IsImported = false;
    mTextures.push_back(std::move(entry));

    return handle;
}

BufferHandle RenderGraph::RegisterBuffer(const std::string &name,
                                         const BufferDescription &desc) {
    BufferHandle handle(static_cast<u32>(mBuffers.size()));

    BufferEntry entry;
    entry.Name = name;
    entry.Description = desc;
    entry.Versions.emplace_back();
    entry.IsImported = false;
    mBuffers.push_back(std::move(entry));

    return handle;
}

void RenderGraph::RecordTextureAccess(PassHandle pass, ResourceHandle resource,
                                      ResourceUsage usage,
                                      const AttachmentInfo &attachment,
                                      b8 hasAttachment,
                                      const SubresourceRange &range) {
    mPasses[pass.mID].TextureAccesses.push_back(
        {resource, usage, attachment, hasAttachment, range});
}

void RenderGraph::RecordBufferAccess(PassHandle pass, BufferHandle resource,
                                     ResourceUsage usage) {
    mPasses[pass.mID].BufferAccesses.push_back({resource, usage});
}

void RenderGraph::RegisterTextureRead(PassHandle pass,
                                      ResourceHandle resource) {
    ResourceEntry &texture = mTextures[resource.mID];
    AddDependencyEdge(texture.Versions.back().WriterPass, pass);

    if (std::find(texture.Versions.back().ReaderPasses.begin(),
                  texture.Versions.back().ReaderPasses.end(),
                  pass) == texture.Versions.back().ReaderPasses.end()) {
        texture.Versions.back().ReaderPasses.push_back(pass);
    }
}

void RenderGraph::RegisterTextureWrite(PassHandle pass,
                                       ResourceHandle resource) {
    ResourceEntry &texture = mTextures[resource.mID];
    ResourceVersion &version = texture.Versions.back();

    // Write-after-write: the new version must not overlap the old one.
    AddDependencyEdge(version.WriterPass, pass);

    // Write-after-read: wait for every pass that consumed the old version.
    for (PassHandle reader : version.ReaderPasses) {
        if (reader != pass) {
            AddDependencyEdge(reader, pass);
        }
    }

    texture.Versions.emplace_back();
    texture.Versions.back().WriterPass = pass;
}

void RenderGraph::RegisterBufferRead(PassHandle pass, BufferHandle resource) {
    BufferEntry &buffer = mBuffers[resource.mID];
    AddDependencyEdge(buffer.Versions.back().WriterPass, pass);

    if (std::find(buffer.Versions.back().ReaderPasses.begin(),
                  buffer.Versions.back().ReaderPasses.end(),
                  pass) == buffer.Versions.back().ReaderPasses.end()) {
        buffer.Versions.back().ReaderPasses.push_back(pass);
    }
}

void RenderGraph::RegisterBufferWrite(PassHandle pass, BufferHandle resource) {
    BufferEntry &buffer = mBuffers[resource.mID];
    ResourceVersion &version = buffer.Versions.back();

    AddDependencyEdge(version.WriterPass, pass);

    for (PassHandle reader : version.ReaderPasses) {
        if (reader != pass) {
            AddDependencyEdge(reader, pass);
        }
    }

    buffer.Versions.emplace_back();
    buffer.Versions.back().WriterPass = pass;
}

void RenderGraph::AddDependencyEdge(PassHandle producer, PassHandle consumer) {
    if (!producer.IsValid() || producer == consumer) {
        return;
    }

    std::vector<PassHandle> &dependencies = mPasses[consumer.mID].Dependencies;
    if (std::find(dependencies.begin(), dependencies.end(), producer) !=
        dependencies.end()) {
        return;
    }

    dependencies.push_back(producer);
}

b8 RenderGraph::ValidateTextureAccess(PassHandle pass, ResourceHandle handle,
                                      ResourceUsage usage, b8 write) {
    if (!pass.IsValid() || pass.mID >= mPasses.size()) {
        LOG_ERROR("Rendergraph: texture access uses invalid pass handle.");
        ++mValidationErrorCount;
        return false;
    }
    if (!handle.IsValid() || handle.mID >= mTextures.size()) {
        LOG_ERROR("Rendergraph: pass '{}' accesses invalid texture handle {}.",
                  mPasses[pass.mID].Name,
                  handle.IsValid() ? handle.mID : static_cast<u32>(-1));
        ++mValidationErrorCount;
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR(
            "Rendergraph: pass '{}' accesses texture '{}' with usage None.",
            mPasses[pass.mID].Name, mTextures[handle.mID].Name);
        ++mValidationErrorCount;
        return false;
    }
    if (write && !IsWriteUsage(usage)) {
        LOG_ERROR(
            "Rendergraph: pass '{}' declares a write to texture '{}' with "
            "read-only usage {}.",
            mPasses[pass.mID].Name, mTextures[handle.mID].Name,
            static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }
    if (!write && IsWriteUsage(usage)) {
        LOG_ERROR(
            "Rendergraph: pass '{}' declares a read of texture '{}' with write "
            "usage {}.",
            mPasses[pass.mID].Name, mTextures[handle.mID].Name,
            static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }

    if (!write && !mTextures[handle.mID].Versions.back().HasWriter() &&
        !mTextures[handle.mID].IsImported) {
        LOG_ERROR("Rendergraph: pass '{}' reads texture '{}' before it is ever "
                  "written.",
                  mPasses[pass.mID].Name, mTextures[handle.mID].Name);
        ++mValidationErrorCount;
        return false;
    }

    return true;
}

b8 RenderGraph::ValidateBufferAccess(PassHandle pass, BufferHandle handle,
                                     ResourceUsage usage, b8 write) {
    if (!pass.IsValid() || pass.mID >= mPasses.size()) {
        LOG_ERROR("Rendergraph: buffer access uses invalid pass handle.");
        ++mValidationErrorCount;
        return false;
    }
    if (!handle.IsValid() || handle.mID >= mBuffers.size()) {
        LOG_ERROR("Rendergraph: pass '{}' accesses invalid buffer handle {}.",
                  mPasses[pass.mID].Name,
                  handle.IsValid() ? handle.mID : static_cast<u32>(-1));
        ++mValidationErrorCount;
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR(
            "Rendergraph: pass '{}' accesses buffer '{}' with usage None.",
            mPasses[pass.mID].Name, mBuffers[handle.mID].Name);
        ++mValidationErrorCount;
        return false;
    }
    if (write && !IsWriteUsage(usage)) {
        LOG_ERROR("Rendergraph: pass '{}' declares a write to buffer '{}' with "
                  "read-only usage {}.",
                  mPasses[pass.mID].Name, mBuffers[handle.mID].Name,
                  static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }
    if (!write && IsWriteUsage(usage)) {
        LOG_ERROR(
            "Rendergraph: pass '{}' declares a read of buffer '{}' with write "
            "usage {}.",
            mPasses[pass.mID].Name, mBuffers[handle.mID].Name,
            static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }

    if (!write && !mBuffers[handle.mID].Versions.back().HasWriter() &&
        !mBuffers[handle.mID].IsImported) {
        LOG_ERROR("Rendergraph: pass '{}' reads buffer '{}' before it is ever "
                  "written.",
                  mPasses[pass.mID].Name, mBuffers[handle.mID].Name);
        ++mValidationErrorCount;
        return false;
    }

    return true;
}

std::vector<PassHandle> RenderGraph::CullDeadPasses() {
    std::vector<b8> keep(mPasses.size(), false);
    std::vector<PassHandle> stack;

    for (const RgPass &pass : mPasses) {
        b8 anchored = pass.SideEffect;

        if (!anchored) {
            for (const ResourceAccess &access : pass.TextureAccesses) {
                if (mTextures[access.Handle.mID].IsImported &&
                    IsWriteUsage(access.Usage)) {
                    anchored = true;
                    break;
                }
            }
        }

        if (!anchored) {
            for (const BufferAccess &access : pass.BufferAccesses) {
                if (mBuffers[access.Handle.mID].IsImported &&
                    IsWriteUsage(access.Usage)) {
                    anchored = true;
                    break;
                }
            }
        }

        if (anchored) {
            keep[pass.Id.mID] = true;
            stack.push_back(pass.Id);
        }
    }

    while (!stack.empty()) {
        PassHandle current = stack.back();
        stack.pop_back();

        for (PassHandle producer : mPasses[current.mID].Dependencies) {
            if (!keep[producer.mID]) {
                keep[producer.mID] = true;
                stack.push_back(producer);
            }
        }
    }

    std::vector<PassHandle> livePasses;
    for (u32 i = 0; i < static_cast<u32>(mPasses.size()); ++i) {
        mPasses[i].Alive = keep[i];
        if (keep[i]) {
            livePasses.push_back(PassHandle(i));
        }
    }

    return livePasses;
}

b8 RenderGraph::TopologicalSort(const std::vector<PassHandle> &passes,
                                std::vector<PassHandle> &sorted) const {
    sorted.clear();
    sorted.reserve(passes.size());

    if (passes.empty()) {
        return true;
    }

    std::vector<b8> live(mPasses.size(), false);
    for (PassHandle passHandle : passes) {
        live[passHandle.mID] = true;
    }

    std::vector<u32> inDegree(mPasses.size(), 0);
    for (PassHandle passHandle : passes) {
        for (PassHandle dependent : mPasses[passHandle.mID].Dependents) {
            if (live[dependent.mID]) {
                ++inDegree[dependent.mID];
            }
        }
    }

    // Deterministic order: always process the lowest ready pass ID so the
    // result only depends on the graph declaration, never on hash layout.
    std::priority_queue<u32, std::vector<u32>, std::greater<u32>> ready;
    for (PassHandle passHandle : passes) {
        if (inDegree[passHandle.mID] == 0) {
            ready.push(passHandle.mID);
        }
    }

    while (!ready.empty()) {
        const u32 current = ready.top();
        ready.pop();
        sorted.push_back(PassHandle(current));

        for (PassHandle dependent : mPasses[current].Dependents) {
            if (!live[dependent.mID]) {
                continue;
            }
            if (--inDegree[dependent.mID] == 0) {
                ready.push(dependent.mID);
            }
        }
    }

    if (sorted.size() != passes.size()) {
        LOG_ERROR("Rendergraph: cycle detected, topological sort produced {} "
                  "of {} live "
                  "passes.",
                  sorted.size(), passes.size());
        sorted.clear();
        return false;
    }

    return true;
}

void RenderGraph::BuildEdges() {
    for (RgPass &pass : mPasses) {
        pass.Dependents.clear();
        pass.InDegree = 0;
    }
    for (u32 i{0}; i < mPasses.size(); ++i) {
        PassHandle pass(i);
        std::unordered_set<PassHandle> seen;
        for (PassHandle dependency : mPasses[i].Dependencies) {
            if (seen.insert(dependency).second) {
                mPasses[dependency.mID].Dependents.push_back(pass);
                mPasses[i].InDegree++;
            }
        }
    }
}

static ImageUsage ImageUsageForAccess(ResourceUsage usage) {
    switch (usage) {
    case ResourceUsage::ColorAttachment:
    case ResourceUsage::Resolve:
        return ImageUsage::ColorAttachment;
    case ResourceUsage::DepthStencilAttachment:
        return ImageUsage::DepthStencilAttachment;
    case ResourceUsage::InputAttachment:
        return ImageUsage::InputAttachment | ImageUsage::Sampled;
    case ResourceUsage::ShaderRead:
        return ImageUsage::Sampled;
    case ResourceUsage::ShaderReadStorage:
    case ResourceUsage::ShaderWrite:
    case ResourceUsage::ComputeWrite:
        return ImageUsage::Storage | ImageUsage::TransferDst;
    case ResourceUsage::TransferSrc:
        return ImageUsage::TransferSrc;
    case ResourceUsage::TransferDst:
        return ImageUsage::TransferDst;
    default:
        return ImageUsage::None;
    }
}

void RenderGraph::ScanLifetimes(const std::vector<PassHandle> &passes) {
    mTextureLifetimes.assign(mTextures.size(), {});
    mBufferLifetimes.assign(mBuffers.size(), {});

    for (u32 order = 0; order < static_cast<u32>(passes.size()); ++order) {
        const RgPass &pass = mPasses[passes[order].mID];

        for (const ResourceAccess &access : pass.TextureAccesses) {
            Lifetime &life = mTextureLifetimes[access.Handle.mID];
            if (!life.Live) {
                life.Live = true;
                life.FirstUse = order;
                life.FirstLayout = DefaultLayoutForUsage(access.Usage);
            }
            life.Usage |= ImageUsageForAccess(access.Usage);
            life.LastUse = order;
        }

        for (const BufferAccess &access : pass.BufferAccesses) {
            Lifetime &life = mBufferLifetimes[access.Handle.mID];
            if (!life.Live) {
                life.Live = true;
                life.FirstUse = order;
            }
            life.LastUse = order;
        }
    }
}

void RenderGraph::ReleaseTransientMemory() {
    // Textures first: images bound into the block heaps must be destroyed
    // before their heaps are released. Heap memory is owned by shared_ptr,
    // so a heap is freed exactly when the last image bound to it (from this
    // graph or from outside, for example a Texture held by a consumer during
    // a graph rebuild) is destroyed. Heaps carved out of the retained pools
    // return their memory to the pool instead of releasing it, so the next
    // compile reuses the same VRAM.
    mTextureImages.clear();

    for (PhysicalBlock &block : mPhysicalBlocks) {
        block.Heaps.clear();
        block.Buffers.clear();
    }
    mPhysicalBlocks.clear();
}

void RenderGraph::AllocateTransientMemory(u32 frameCount) {
    frameCount = frameCount == 0 ? 1 : frameCount;

    // Each compilation starts a fresh allocation pool so repeated compiles
    // never reuse blocks from an older plan.
    ReleaseTransientMemory();

    // Create the retained pools once; they survive rebuilds so that heaps
    // and buffers released by an old plan are reused by the new one instead
    // of churning dedicated allocations (e.g. every window resize).
    if (!mTransientImagePool) {
        mTransientImagePool =
            MemoryPool::CreateStaticImage(256ull * 1024 * 1024);
    }
    if (!mTransientBufferPool) {
        mTransientBufferPool = MemoryPool::CreateStatic(256ull * 1024 * 1024);
    }

    mTextureAllocations.assign(mTextures.size(), AllocationHandle{});
    mBufferAllocations.assign(mBuffers.size(), AllocationHandle{});
    mTextureImages.assign(mTextures.size(), {});

    // Resources are processed in first-use order so that blocks freed by
    // earlier resources can be reused by later ones (greedy first-fit over
    // the free list of physical blocks).
    std::vector<u32> textureOrder;
    textureOrder.reserve(mTextures.size());
    for (u32 id = 0; id < static_cast<u32>(mTextures.size()); ++id) {
        if (mTextureLifetimes[id].Live) {
            textureOrder.push_back(id);
        }
    }
    std::stable_sort(textureOrder.begin(), textureOrder.end(),
                     [&](u32 a, u32 b) {
                         return mTextureLifetimes[a].FirstUse <
                                mTextureLifetimes[b].FirstUse;
                     });

    for (u32 id : textureOrder) {
        const Lifetime &life = mTextureLifetimes[id];
        const ResourceEntry &entry = mTextures[id];

        std::vector<std::shared_ptr<Image>> frames;
        frames.reserve(frameCount);

        if (entry.IsImported) {
            const auto it = mImportedTextures.find(id);
            if (it == mImportedTextures.end() || it->second.empty()) {
                LOG_ERROR("Rendergraph: imported texture '{}' has no image.",
                          entry.Name);
                continue;
            }

            frames = it->second;
            if (frames.size() == 1) {
                frames.resize(frameCount, frames.front());
            } else if (frames.size() != frameCount) {
                LOG_ERROR(
                    "Rendergraph: imported texture '{}' provides {} image(s) "
                    "for {} frame slot(s).",
                    entry.Name, frames.size(), frameCount);
                frames.resize(frameCount, frames.front());
            }

            // Imported textures are externally owned: they never occupy a
            // graph-managed block.
            mTextureImages[id] = std::move(frames);
            continue;
        }

        const TextureDescription &desc = entry.Description;
        std::string debugName = entry.Name + "_";

        // Create the images before choosing a block: the driver's real
        // memory requirements are only known once an image exists, and they
        // decide both how large a heap must be and which memory types can
        // serve it. Sizing heaps from these requirements (instead of a byte
        // estimate) is what guarantees every occupant fits its heap.
        u64 requiredSize = 0;
        u64 requiredAlignment = 1;
        u32 requiredTypeBits = frameCount > 0 ? ~0u : 0u;
        for (u32 i = 0; i < frameCount; ++i) {
            frames.push_back(std::shared_ptr<Image>(Image::CreateUnbound(
                desc.Width, desc.Height, desc.Format, life.FirstLayout,
                desc.ArrayLayers, desc.MipLevels, desc.SeparateViews,
                desc.SampleCount, life.Usage, debugName + std::to_string(i))));
            requiredSize =
                std::max(requiredSize, frames.back()->GetRequiredMemorySize());
            requiredAlignment = std::max(requiredAlignment,
                                         frames.back()->GetRequiredAlignment());
            requiredTypeBits &= frames.back()->GetRequiredMemoryTypeBits();
        }

        if (requiredSize == 0) {
            LOG_ERROR(
                "Rendergraph: texture '{}' has an invalid description and will "
                "not be allocated.",
                entry.Name);
            continue;
        }

        // Reuse a physical block whose previous occupant is no longer alive
        // at this resource's first use and whose heaps can hold the image
        // (capacity, alignment, and memory type).
        AllocationHandle allocation;
        for (u32 i = 0; i < static_cast<u32>(mPhysicalBlocks.size()); ++i) {
            const PhysicalBlock &block = mPhysicalBlocks[i];
            if (!block.IsBuffer && block.SizeBytes >= requiredSize &&
                block.Alignment >= requiredAlignment &&
                block.MemoryType != static_cast<u32>(-1) &&
                (requiredTypeBits & (1u << block.MemoryType)) != 0 &&
                block.AvailableAfter < life.FirstUse) {
                allocation = AllocationHandle(i);
                break;
            }
        }

        if (allocation.IsValid()) {
            // Aliased: bind this resource's own images into the block's
            // per-frame heaps at offset zero.
            PhysicalBlock &block = mPhysicalBlocks[allocation.mID];
            for (u32 i = 0; i < frameCount; ++i) {
                if (i < block.Heaps.size() &&
                    frames[i]->BindToHeap(block.Heaps[i])) {
                    continue;
                }
                LOG_ERROR("Rendergraph: texture '{}' frame {} does not fit "
                          "its aliased heap.",
                          entry.Name, i);
            }
        } else {
            // No fitting free block: allocate a new one. Every frame slot
            // gets its own heap sized to the image's real requirement, so
            // all occupants of the block fit by construction. Heaps come
            // from the retained transient image pool when its memory type
            // supports the image, otherwise from dedicated memory honoring
            // the image's requirements.
            b8 usePool = (requiredTypeBits &
                          (1u << mTransientImagePool->GetMemoryType())) != 0;

            PhysicalBlock block;
            block.Heaps.reserve(frameCount);
            for (u32 i = 0; i < frameCount; ++i) {
                std::shared_ptr<ImageHeap> heap;
                if (usePool) {
                    heap = ImageHeap::Create(requiredSize, mTransientImagePool);
                }
                if (!heap) {
                    heap = ImageHeap::Create(requiredSize, nullptr,
                                             requiredTypeBits);
                }
                if (!heap || !frames[i]->BindToHeap(heap)) {
                    LOG_ERROR("Rendergraph: failed to bind texture '{}' "
                              "frame {} into a new heap.",
                              entry.Name, i);
                }
                block.Heaps.push_back(std::move(heap));
            }

            // The heap is larger than requested (headroom for later
            // occupants); record its real capacity and memory type for
            // reuse decisions.
            if (block.Heaps[0]) {
                block.SizeBytes = block.Heaps[0]->GetSize();
                block.Alignment = block.Heaps[0]->GetAlignment();
                block.MemoryType = block.Heaps[0]->GetMemoryType();
                // Ensure all frame slots share the same memory type before
                // advertising this block for aliasing reuse.
                for (u32 i = 1; i < block.Heaps.size(); ++i) {
                    if (!block.Heaps[i] ||
                        block.Heaps[i]->GetMemoryType() != block.MemoryType) {
                        block.MemoryType = static_cast<u32>(-1);
                        break;
                    }
                    block.SizeBytes =
                        std::min(block.SizeBytes, block.Heaps[i]->GetSize());
                    block.Alignment = std::min(block.Alignment,
                                               block.Heaps[i]->GetAlignment());
                }
            }

            allocation =
                AllocationHandle(static_cast<u32>(mPhysicalBlocks.size()));
            mPhysicalBlocks.push_back(std::move(block));
        }

        mTextureAllocations[id] = allocation;
        mTextureImages[id] = std::move(frames);
        mPhysicalBlocks[allocation.mID].AvailableAfter = std::max(
            mPhysicalBlocks[allocation.mID].AvailableAfter, life.LastUse);
    }

    std::vector<u32> bufferOrder;
    bufferOrder.reserve(mBuffers.size());
    for (u32 id = 0; id < static_cast<u32>(mBuffers.size()); ++id) {
        if (mBufferLifetimes[id].Live) {
            bufferOrder.push_back(id);
        }
    }
    std::stable_sort(bufferOrder.begin(), bufferOrder.end(), [&](u32 a, u32 b) {
        return mBufferLifetimes[a].FirstUse < mBufferLifetimes[b].FirstUse;
    });

    for (u32 id : bufferOrder) {
        const Lifetime &life = mBufferLifetimes[id];
        const BufferEntry &entry = mBuffers[id];

        AllocationHandle allocation;
        if (entry.IsImported) {
            const auto it = mImportedBuffersData.find(id);
            if (it == mImportedBuffersData.end() || it->second.empty()) {
                LOG_ERROR("Rendergraph: imported buffer '{}' has no buffer.",
                          entry.Name);
                continue;
            }

            std::vector<std::shared_ptr<StorageBufferImpl>> frames = it->second;
            if (frames.size() == 1) {
                frames.resize(frameCount, frames.front());
            } else if (frames.size() != frameCount) {
                LOG_ERROR(
                    "Rendergraph: imported buffer '{}' provides {} buffer(s) "
                    "for {} frame slot(s).",
                    entry.Name, frames.size(), frameCount);
                frames.resize(frameCount, frames.front());
            }

            PhysicalBlock block;
            block.IsBuffer = true;
            block.Imported = true;
            block.Buffers = std::move(frames);
            block.AvailableAfter = life.LastUse;
            allocation =
                AllocationHandle(static_cast<u32>(mPhysicalBlocks.size()));
            mPhysicalBlocks.push_back(std::move(block));
        } else {
            for (u32 i = 0; i < static_cast<u32>(mPhysicalBlocks.size()); ++i) {
                PhysicalBlock &block = mPhysicalBlocks[i];
                if (block.IsBuffer && !block.Imported &&
                    block.SizeBytes >= entry.Description.Size &&
                    block.AvailableAfter < life.FirstUse) {
                    allocation = AllocationHandle(i);
                    break;
                }
            }

            if (!allocation.IsValid()) {
                const BufferDescription &desc = entry.Description;
                PhysicalBlock block;
                block.IsBuffer = true;
                block.SizeBytes = desc.Size;
                block.Buffers.reserve(frameCount);
                for (u32 i = 0; i < frameCount; ++i) {
                    block.Buffers.push_back(std::shared_ptr<StorageBufferImpl>(
                        StorageBufferImpl::Create(static_cast<u32>(desc.Size),
                                                  mTransientBufferPool.get(),
                                                  "TransientBuffer_" +
                                                      std::to_string(i))));
                }

                allocation =
                    AllocationHandle(static_cast<u32>(mPhysicalBlocks.size()));
                mPhysicalBlocks.push_back(std::move(block));
            }
        }

        mBufferAllocations[id] = allocation;
        mPhysicalBlocks[allocation.mID].AvailableAfter = std::max(
            mPhysicalBlocks[allocation.mID].AvailableAfter, life.LastUse);
    }
}

void RenderGraph::CompileBarriers(const std::vector<PassHandle> &passes) {
    mPlan.Barriers.assign(passes.size(), {});

    struct SubresourceState {
        ImageLayout Layout{ImageLayout::Undefined};
        b8 HasAccess{false};
        b8 LastAccessRead{true};
    };

    struct TextureSchedule {
        u32 MipCount{1};
        u32 LayerCount{1};
        std::vector<SubresourceState> Slices;
    };

    struct BufferScheduleState {
        b8 HasAccess{false};
        b8 LastAccessRead{true};
    };

    std::vector<TextureSchedule> textureSchedules(mTextures.size());
    for (u32 id = 0; id < static_cast<u32>(mTextures.size()); ++id) {
        if (!mTextureLifetimes[id].Live) {
            continue;
        }
        const TextureDescription &desc = mTextures[id].Description;
        const u32 mips = std::max(1u, desc.MipLevels);
        const u32 layers = std::max(1u, desc.ArrayLayers);
        textureSchedules[id] = {
            mips,
            layers,
            std::vector<SubresourceState>(static_cast<size_t>(mips) * layers),
        };
    }

    std::vector<BufferScheduleState> bufferStates(mBuffers.size());

    // Aliasing (Phase 1): track which resource currently occupies each
    // physical block while walking the sorted passes. Whenever a block
    // changes occupant, an aliasing barrier is recorded so all accesses of
    // the previous occupant complete and become visible before the new
    // occupant starts using the same memory. For blocks shared by >1 texture,
    // seed blockOwner with a sentinel so the first occupant also invalidates
    // the previous frame's final occupant across frame boundaries.
    constexpr u32 kUnoccupiedBlock = static_cast<u32>(-1);
    constexpr u32 kAliasedFrameStart = static_cast<u32>(-2);
    std::vector<u32> blockOccupantCount(mPhysicalBlocks.size(), 0);
    for (u32 texId = 0; texId < static_cast<u32>(mTextureAllocations.size());
         ++texId) {
        const AllocationHandle alloc = mTextureAllocations[texId];
        if (alloc.IsValid() && alloc.mID < blockOccupantCount.size()) {
            ++blockOccupantCount[alloc.mID];
        }
    }
    for (u32 bufId = 0; bufId < static_cast<u32>(mBufferAllocations.size());
         ++bufId) {
        const AllocationHandle alloc = mBufferAllocations[bufId];
        if (alloc.IsValid() && alloc.mID < blockOccupantCount.size()) {
            ++blockOccupantCount[alloc.mID];
        }
    }
    std::vector<u32> blockOwner(mPhysicalBlocks.size(), kUnoccupiedBlock);
    for (size_t i = 0; i < mPhysicalBlocks.size(); ++i) {
        if (blockOccupantCount[i] > 1) {
            blockOwner[i] = kAliasedFrameStart;
        }
    }

    struct SliceAccess {
        ImageLayout Layout{ImageLayout::Undefined};
        b8 Write{false};
        b8 Touched{false};
    };

    struct PassTextureAccess {
        ResourceHandle Handle;
        std::vector<SliceAccess> Slices;
    };

    struct MergedBufferAccess {
        BufferHandle Handle;
        b8 Write{false};
    };

    for (u32 order = 0; order < static_cast<u32>(passes.size()); ++order) {
        const RgPass &pass = mPasses[passes[order].mID];
        std::vector<Barrier> &ops = mPlan.Barriers[order];

        // ── Phase 1: aliasing barriers ──────────────────────────────────
        {
            std::unordered_set<u32> seen;
            for (const ResourceAccess &access : pass.TextureAccesses) {
                if (!seen.insert(access.Handle.mID).second) {
                    continue;
                }
                if (access.Handle.mID >= mTextureAllocations.size()) {
                    continue;
                }
                const AllocationHandle allocation =
                    mTextureAllocations[access.Handle.mID];
                if (!allocation.IsValid() ||
                    allocation.mID >= mPhysicalBlocks.size()) {
                    continue; // imported or not allocated, no aliasing
                }

                if (blockOwner[allocation.mID] != kUnoccupiedBlock &&
                    blockOwner[allocation.mID] != access.Handle.mID) {
                    ops.push_back(Barrier{
                        .IsBuffer = false,
                        .Texture = access.Handle,
                        .Buffer = {},
                        .NewLayout = ImageLayout::Undefined,
                        .Range = {0, 0, 0, 0},
                        .IsAliasing = true,
                        .AliasBefore = blockOwner[allocation.mID],
                    });
                    // The incoming occupant's memory was overwritten by an
                    // aliased resource; reset its tracked schedule state so
                    // Phase 2 always emits an UNDEFINED -> desired transition.
                    TextureSchedule &aliasedSched =
                        textureSchedules[access.Handle.mID];
                    for (SubresourceState &sliceState : aliasedSched.Slices) {
                        sliceState = SubresourceState{};
                    }
                }
                blockOwner[allocation.mID] = access.Handle.mID;
            }

            std::unordered_set<u32> seenBuffers;
            for (const BufferAccess &access : pass.BufferAccesses) {
                if (!seenBuffers.insert(access.Handle.mID).second) {
                    continue;
                }
                if (access.Handle.mID >= mBufferAllocations.size()) {
                    continue;
                }
                const AllocationHandle allocation =
                    mBufferAllocations[access.Handle.mID];
                if (!allocation.IsValid() ||
                    allocation.mID >= mPhysicalBlocks.size() ||
                    mPhysicalBlocks[allocation.mID].Imported) {
                    continue;
                }

                if (blockOwner[allocation.mID] != kUnoccupiedBlock &&
                    blockOwner[allocation.mID] != access.Handle.mID) {
                    ops.push_back(Barrier{
                        .IsBuffer = true,
                        .Texture = {},
                        .Buffer = access.Handle,
                        .NewLayout = ImageLayout::Undefined,
                        .Range = {0, 0, 0, 0},
                        .IsAliasing = true,
                        .AliasBefore = blockOwner[allocation.mID],
                    });
                    bufferStates[access.Handle.mID] = BufferScheduleState{};
                }
                blockOwner[allocation.mID] = access.Handle.mID;
            }
        }

        // ── Phase 2: state-transition barriers ──────────────────────────
        std::vector<PassTextureAccess> textures;
        std::unordered_map<u32, size_t> textureLookup;
        textures.reserve(pass.TextureAccesses.size());
        textureLookup.reserve(pass.TextureAccesses.size());

        for (const ResourceAccess &access : pass.TextureAccesses) {
            const ImageLayout desired = DefaultLayoutForUsage(access.Usage);
            if (desired == ImageLayout::Undefined) {
                continue;
            }

            const TextureSchedule &sched = textureSchedules[access.Handle.mID];
            auto [it, inserted] =
                textureLookup.try_emplace(access.Handle.mID, textures.size());
            if (inserted) {
                textures.push_back({access.Handle, std::vector<SliceAccess>(
                                                       sched.Slices.size())});
            }

            PassTextureAccess &passTex = textures[it->second];
            const b8 write = IsWriteUsage(access.Usage);

            const u32 baseMip =
                std::min(access.Range.BaseMipLevel, sched.MipCount);
            const u32 endMip =
                (access.Range.MipLevelCount == 0u)
                    ? sched.MipCount
                    : std::min(baseMip + access.Range.MipLevelCount,
                               sched.MipCount);

            const u32 baseLayer =
                std::min(access.Range.BaseArrayLayer, sched.LayerCount);
            const u32 endLayer =
                (access.Range.ArrayLayerCount == 0u)
                    ? sched.LayerCount
                    : std::min(baseLayer + access.Range.ArrayLayerCount,
                               sched.LayerCount);

            for (u32 mip = baseMip; mip < endMip; ++mip) {
                for (u32 layer = baseLayer; layer < endLayer; ++layer) {
                    SliceAccess &slice =
                        passTex.Slices[static_cast<size_t>(mip) *
                                           sched.LayerCount +
                                       layer];
                    if (!slice.Touched) {
                        slice.Touched = true;
                        slice.Layout = desired;
                        slice.Write = write;
                    } else {
                        if (slice.Layout != desired) {
                            slice.Layout = ImageLayout::General;
                        }
                        slice.Write = slice.Write || write;
                    }
                }
            }
        }

        for (const PassTextureAccess &passTex : textures) {
            TextureSchedule &sched = textureSchedules[passTex.Handle.mID];
            const size_t opStartIdx = ops.size();

            for (u32 mip = 0; mip < sched.MipCount; ++mip) {
                u32 runStart = sched.LayerCount;
                ImageLayout runLayout = ImageLayout::Undefined;

                auto flushRun = [&](u32 runEnd) {
                    if (runStart < runEnd) {
                        ops.push_back(Barrier{
                            .IsBuffer = false,
                            .Texture = passTex.Handle,
                            .Buffer = {},
                            .NewLayout = runLayout,
                            .Range = {mip, 1, runStart, runEnd - runStart},
                        });
                    }
                };

                for (u32 layer = 0; layer < sched.LayerCount; ++layer) {
                    const size_t idx =
                        static_cast<size_t>(mip) * sched.LayerCount + layer;
                    const SliceAccess &req = passTex.Slices[idx];
                    if (!req.Touched) {
                        flushRun(layer);
                        runStart = sched.LayerCount;
                        continue;
                    }

                    SubresourceState &state = sched.Slices[idx];

                    const b8 readAfterRead = state.LastAccessRead && !req.Write;
                    const b8 needsBarrier = !state.HasAccess ||
                                            state.Layout != req.Layout ||
                                            !readAfterRead;

                    if (needsBarrier) {
                        if (runStart == sched.LayerCount) {
                            runStart = layer;
                            runLayout = req.Layout;
                        } else if (runLayout != req.Layout) {
                            flushRun(layer);
                            runStart = layer;
                            runLayout = req.Layout;
                        }
                    } else {
                        flushRun(layer);
                        runStart = sched.LayerCount;
                    }

                    state.Layout = req.Layout;
                    state.HasAccess = true;
                    state.LastAccessRead = !req.Write;
                }

                flushRun(sched.LayerCount);
            }

            // Collapse a full set of identical per-mip barriers into one.
            const size_t emitted = ops.size() - opStartIdx;
            if (sched.MipCount > 1 && emitted == sched.MipCount) {
                const ImageLayout firstLayout = ops[opStartIdx].NewLayout;
                b8 canCollapse = true;
                for (u32 m = 0; m < sched.MipCount; ++m) {
                    const Barrier &op = ops[opStartIdx + m];
                    if (op.NewLayout != firstLayout ||
                        op.Range.BaseMipLevel != m ||
                        op.Range.MipLevelCount != 1 ||
                        op.Range.BaseArrayLayer != 0 ||
                        op.Range.ArrayLayerCount != sched.LayerCount) {
                        canCollapse = false;
                        break;
                    }
                }
                if (canCollapse) {
                    ops.resize(opStartIdx);
                    ops.push_back(Barrier{
                        .IsBuffer = false,
                        .Texture = passTex.Handle,
                        .Buffer = {},
                        .NewLayout = firstLayout,
                        .Range = {0, sched.MipCount, 0, sched.LayerCount},
                    });
                }
            }
        }

        // --- Buffers ---
        std::vector<MergedBufferAccess> buffers;
        std::unordered_map<u32, size_t> bufferLookup;
        buffers.reserve(pass.BufferAccesses.size());
        bufferLookup.reserve(pass.BufferAccesses.size());

        for (const BufferAccess &access : pass.BufferAccesses) {
            const b8 write = IsWriteUsage(access.Usage);
            auto [it, inserted] =
                bufferLookup.try_emplace(access.Handle.mID, buffers.size());
            if (inserted) {
                buffers.push_back({access.Handle, write});
            } else {
                buffers[it->second].Write = buffers[it->second].Write || write;
            }
        }

        for (const MergedBufferAccess &access : buffers) {
            BufferScheduleState &state = bufferStates[access.Handle.mID];

            const b8 readAfterRead = state.LastAccessRead && !access.Write;
            if (!state.HasAccess || !readAfterRead) {
                ops.push_back(Barrier{
                    .IsBuffer = true,
                    .Texture = {},
                    .Buffer = access.Handle,
                    .NewLayout = ImageLayout::Undefined,
                    .Range = {0, 1, 0, 1},
                });
            }

            state.HasAccess = true;
            state.LastAccessRead = !access.Write;
        }
    }
}

void RenderGraph::EmitBarriers(const std::shared_ptr<CommandBuffer> &cmd,
                               const std::vector<Barrier> &barriers,
                               u32 frameIndex) const {
    std::vector<ImageBarrierInfo> aliasingBarriers;
    std::vector<ImageBarrierInfo> imageBarriers;
    std::vector<const StorageBufferImpl *> bufferBarriers;
    aliasingBarriers.reserve(barriers.size());
    imageBarriers.reserve(barriers.size());
    bufferBarriers.reserve(barriers.size());

    for (const Barrier &barrier : barriers) {
        if (barrier.IsAliasing) {
            // Aliasing barrier between the previous occupant of a physical
            // block and its new occupant. Emitted in its own PipelineBarrier
            // batch BEFORE the incoming occupant's layout transition so the
            // transition is ordered after all prior occupant accesses.
            Image *aliasedImage = nullptr;
            if (!barrier.IsBuffer) {
                auto tex = GetTexture(barrier.Texture, frameIndex);
                aliasedImage = tex.get();
            }
            aliasingBarriers.push_back(ImageBarrierInfo{
                .Image = aliasedImage,
                .Aliasing = true,
            });
            continue;
        }

        if (barrier.IsBuffer) {
            auto buffer = GetBuffer(barrier.Buffer, frameIndex);
            if (buffer) {
                bufferBarriers.push_back(buffer.get());
            }
            continue;
        }

        auto image = GetTexture(barrier.Texture, frameIndex);
        if (image) {
            imageBarriers.push_back(ImageBarrierInfo{
                .Image = image.get(),
                .NewLayout = barrier.NewLayout,
                .BaseMipLevel = barrier.Range.BaseMipLevel,
                .MipLevelCount = barrier.Range.MipLevelCount,
                .BaseArrayLayer = barrier.Range.BaseArrayLayer,
                .LayerCount = barrier.Range.ArrayLayerCount,
            });
        }
    }

    if (!aliasingBarriers.empty()) {
        cmd->PipelineBarrier(aliasingBarriers, {});
    }

    if (!imageBarriers.empty() || !bufferBarriers.empty()) {
        cmd->PipelineBarrier(imageBarriers, bufferBarriers);
    }
}

RgBuilder::RgBuilder(RenderGraph &graph, PassHandle pass)
    : mGraph(graph), mPass(pass) {}

ResourceHandle RgBuilder::CreateTexture(const std::string &name,
                                        const TextureDescription &desc) {
    return mGraph.RegisterTexture(name, desc);
}

BufferHandle RgBuilder::CreateBuffer(const std::string &name,
                                     const BufferDescription &desc) {
    return mGraph.RegisterBuffer(name, desc);
}

void RgBuilder::ReadTexture(ResourceHandle handle, ResourceUsage usage,
                            const SubresourceRange &range) {
    mGraph.ReadTexture(mPass, handle, usage, range);
}

void RgBuilder::WriteTexture(ResourceHandle handle, ResourceUsage usage,
                             const SubresourceRange &range) {
    mGraph.WriteTexture(mPass, handle, usage, range);
}

void RgBuilder::WriteTexture(ResourceHandle handle, ResourceUsage usage,
                             const AttachmentInfo &attachment,
                             const SubresourceRange &range) {
    mGraph.WriteTexture(mPass, handle, usage, attachment, range);
}

void RgBuilder::ReadBuffer(BufferHandle handle, ResourceUsage usage) {
    mGraph.ReadBuffer(mPass, handle, usage);
}

void RgBuilder::WriteBuffer(BufferHandle handle, ResourceUsage usage) {
    mGraph.WriteBuffer(mPass, handle, usage);
}

void RgBuilder::SetSideEffect(b8 sideEffect) {
    mGraph.SetSideEffect(mPass, sideEffect);
}

void RgBuilder::SetAutoRendering(b8 autoRendering) {
    mGraph.SetAutoRendering(mPass, autoRendering);
}
} // namespace SnowEngine
