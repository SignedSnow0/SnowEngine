#include "RenderGraph.h"

#include <algorithm>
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

RenderTargets ExecuteContext::GetRenderTargets() const {
    RenderTargets targets;

    if (!Graph || Pass == InvalidPass || Pass >= Graph->mPasses.size()) {
        return targets;
    }

    const PassNode &pass = Graph->mPasses[Pass];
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

ResourceID RenderGraph::ImportTexture(const std::string &name,
                                      const TextureDesc &desc,
                                      std::shared_ptr<Image> image) {
    return ImportTexture(name, desc,
                         std::vector<std::shared_ptr<Image>>{std::move(image)});
}

ResourceID
RenderGraph::ImportTexture(const std::string &name, const TextureDesc &desc,
                           std::vector<std::shared_ptr<Image>> images) {
    ResourceID id = static_cast<ResourceID>(mTextures.size());

    mTextures.push_back({id, name, desc, InvalidPass, {}});
    mImportedTextures[id] = std::move(images);
    mImportedResources.insert(id);
    mCompiled = false;

    return id;
}

BufferID RenderGraph::ImportBuffer(const std::string &name,
                                   const BufferDesc &desc,
                                   std::shared_ptr<StorageBufferImpl> buffer) {
    return ImportBuffer(
        name, desc,
        std::vector<std::shared_ptr<StorageBufferImpl>>{std::move(buffer)});
}

BufferID RenderGraph::ImportBuffer(
    const std::string &name, const BufferDesc &desc,
    std::vector<std::shared_ptr<StorageBufferImpl>> buffers) {
    BufferID id = static_cast<BufferID>(mBuffers.size());

    mBuffers.push_back({id, name, desc, InvalidPass, {}});
    mImportedBuffersData[id] = std::move(buffers);
    mImportedBuffers.insert(id);
    mCompiled = false;

    return id;
}

b8 RenderGraph::Compile(u32 frameCount) {
    mCompiled = false;
    frameCount = frameCount == 0 ? 1 : frameCount;

    if (mValidationErrorCount > 0) {
        LOG_ERROR("RenderGraph: compilation aborted: {} validation error(s) "
                  "were reported while building the graph.",
                  mValidationErrorCount);
        return false;
    }

    const std::vector<PassID> livePasses = CullDeadPasses();
    if (!mPasses.empty() && livePasses.empty()) {
        LOG_ERROR("RenderGraph: compilation aborted: no pass is anchored to "
                  "an output. Mark the final pass with SetSideEffect() or "
                  "write to an imported resource.");
        return false;
    }

    std::vector<PassID> sortedPasses;
    if (!TopologicalSort(livePasses, sortedPasses)) {
        LOG_ERROR(
            "RenderGraph: compilation aborted. The graph contains a cycle.");
        return false;
    }

    mSortedPasses = std::move(sortedPasses);
    CalculateResourceLifetimes(mSortedPasses);
    AllocateTransientMemory(frameCount);
    CompileBarriers(mSortedPasses);

    mCompiled = true;

    u32 barrierCount = 0;
    for (const auto &ops : mBarrierOps) {
        barrierCount += static_cast<u32>(ops.size());
    }

    LOG_INFO("RenderGraph: compiled {} of {} passes ({} culled) across {} "
             "frames with {} barrier(s).",
             mSortedPasses.size(), mPasses.size(),
             mPasses.size() - mSortedPasses.size(), frameCount, barrierCount);

    return true;
}

void RenderGraph::Execute(const std::shared_ptr<CommandBuffer> &cmd) const {
    if (!mCompiled) {
        LOG_ERROR(
            "RenderGraph: Execute() called before a successful Compile().");
        return;
    }

    u32 frameIndex = cmd->GetCurrentFrameIndex();
    ExecuteContext ctx{this, frameIndex, InvalidPass};

    std::vector<ImageBarrierInfo> imageBarriers;
    std::vector<const StorageBufferImpl *> bufferBarriers;

    for (PassID id : mSortedPasses) {
        const PassNode &pass = mPasses[id];

        if (id < mBarrierOps.size() && !mBarrierOps[id].empty()) {
            const std::vector<BarrierOp> &ops = mBarrierOps[id];
            imageBarriers.clear();
            bufferBarriers.clear();
            imageBarriers.reserve(ops.size());
            bufferBarriers.reserve(ops.size());

            for (const BarrierOp &op : ops) {
                if (op.Kind == BarrierKind::Buffer) {
                    auto buffer = GetBuffer(op.Handle, frameIndex);
                    if (buffer) {
                        bufferBarriers.push_back(buffer.get());
                    }
                    continue;
                }

                auto image = GetTexture(op.Handle, frameIndex);
                if (image) {
                    imageBarriers.push_back({
                        image.get(),
                        op.NewLayout,
                        op.Range.BaseMipLevel,
                        op.Range.MipLevelCount,
                        op.Range.BaseArrayLayer,
                        op.Range.ArrayLayerCount,
                    });
                }
            }

            if (!imageBarriers.empty() || !bufferBarriers.empty()) {
                cmd->PipelineBarrier(imageBarriers, bufferBarriers);
            }
        }

        ctx.Pass = id;

        b8 rendering = false;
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
            cmd->BeginDebugLabel(pass.Name);
            pass.ExecuteCallback(ctx, cmd);
            cmd->EndDebugLabel();
        } else {
            LOG_WARNING("RenderGraph: pass '{}' has no execute callback and "
                        "will be skipped.",
                        pass.Name);
        }

        if (rendering) {
            cmd->EndRendering();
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
    mImportedTextures.clear();
    mImportedResources.clear();
    mTextureLifetimes.clear();

    mBuffers.clear();
    mPhysicalBuffers.clear();
    mImportedBuffersData.clear();
    mImportedBuffers.clear();
    mBufferLifetimes.clear();

    mPasses.clear();
    mSortedPasses.clear();
    mBarrierOps.clear();
    mValidationErrorCount = 0;
    mCompiled = false;
}

ResourceID RenderGraph::RegisterTexture(const std::string &name,
                                        const TextureDesc &desc,
                                        PassID creatorPass) {
    ResourceID id = static_cast<ResourceID>(mTextures.size());
    mTextures.push_back({id, name, desc, InvalidPass, {}});
    return id;
}

BufferID RenderGraph::RegisterBuffer(const std::string &name,
                                     const BufferDesc &desc,
                                     PassID creatorPass) {
    BufferID id = static_cast<BufferID>(mBuffers.size());
    mBuffers.push_back({id, name, desc, InvalidPass, {}});
    return id;
}

void RenderGraph::RecordTextureAccess(PassID pass, ResourceID resource,
                                      ResourceUsage usage,
                                      const AttachmentInfo &attachment,
                                      b8 hasAttachment,
                                      const SubresourceRange &range) {
    mPasses[pass].TextureAccesses.push_back(
        {resource, usage, attachment, hasAttachment, range});
}

void RenderGraph::RecordBufferAccess(PassID pass, BufferID resource,
                                     ResourceUsage usage) {
    mPasses[pass].BufferAccesses.push_back({resource, usage});
}

void RenderGraph::RegisterTextureRead(PassID pass, ResourceID resource) {
    VirtualTexture &texture = mTextures[resource];
    AddDependencyEdge(texture.LastWriter, pass);

    if (std::find(texture.Readers.begin(), texture.Readers.end(), pass) ==
        texture.Readers.end()) {
        texture.Readers.push_back(pass);
    }
}

void RenderGraph::RegisterTextureWrite(PassID pass, ResourceID resource) {
    VirtualTexture &texture = mTextures[resource];

    // Write-after-write: the new version must not overlap the old one.
    AddDependencyEdge(texture.LastWriter, pass);

    // Write-after-read: wait for every pass that consumed the old version.
    for (PassID reader : texture.Readers) {
        if (reader != pass) {
            AddDependencyEdge(reader, pass);
        }
    }

    texture.Readers.clear();
    texture.LastWriter = pass;
}

void RenderGraph::RegisterBufferRead(PassID pass, BufferID resource) {
    VirtualBuffer &buffer = mBuffers[resource];
    AddDependencyEdge(buffer.LastWriter, pass);

    if (std::find(buffer.Readers.begin(), buffer.Readers.end(), pass) ==
        buffer.Readers.end()) {
        buffer.Readers.push_back(pass);
    }
}

void RenderGraph::RegisterBufferWrite(PassID pass, BufferID resource) {
    VirtualBuffer &buffer = mBuffers[resource];

    AddDependencyEdge(buffer.LastWriter, pass);

    for (PassID reader : buffer.Readers) {
        if (reader != pass) {
            AddDependencyEdge(reader, pass);
        }
    }

    buffer.Readers.clear();
    buffer.LastWriter = pass;
}

void RenderGraph::AddDependencyEdge(PassID producer, PassID consumer) {
    if (producer == InvalidPass || producer == consumer) {
        return;
    }

    std::vector<PassID> &consumers = mPasses[producer].Consumers;
    if (std::find(consumers.begin(), consumers.end(), consumer) !=
        consumers.end()) {
        return;
    }

    consumers.push_back(consumer);
    mPasses[consumer].Producers.push_back(producer);
}

b8 RenderGraph::ValidateTextureAccess(PassID pass, ResourceID handle,
                                      ResourceUsage usage, b8 write) {
    if (handle >= mTextures.size()) {
        LOG_ERROR("RenderGraph: pass '{}' accesses invalid texture handle {}.",
                  mPasses[pass].Name, handle);
        ++mValidationErrorCount;
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR("RenderGraph: pass '{}' accesses texture '{}' with usage "
                  "None.",
                  mPasses[pass].Name, mTextures[handle].Name);
        ++mValidationErrorCount;
        return false;
    }
    if (write && !IsWriteUsage(usage)) {
        LOG_ERROR("RenderGraph: pass '{}' declares a write to texture '{}' "
                  "with read-only usage {}.",
                  mPasses[pass].Name, mTextures[handle].Name,
                  static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }
    if (!write && IsWriteUsage(usage)) {
        LOG_ERROR("RenderGraph: pass '{}' declares a read of texture '{}' "
                  "with write usage {}.",
                  mPasses[pass].Name, mTextures[handle].Name,
                  static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }

    if (!write && mTextures[handle].LastWriter == InvalidPass &&
        !mImportedResources.contains(handle)) {
        LOG_ERROR("RenderGraph: pass '{}' reads texture '{}' before it is "
                  "ever written.",
                  mPasses[pass].Name, mTextures[handle].Name);
        ++mValidationErrorCount;
        return false;
    }

    return true;
}

b8 RenderGraph::ValidateBufferAccess(PassID pass, BufferID handle,
                                     ResourceUsage usage, b8 write) {
    if (handle >= mBuffers.size()) {
        LOG_ERROR("RenderGraph: pass '{}' accesses invalid buffer handle {}.",
                  mPasses[pass].Name, handle);
        ++mValidationErrorCount;
        return false;
    }
    if (usage == ResourceUsage::None) {
        LOG_ERROR("RenderGraph: pass '{}' accesses buffer '{}' with usage "
                  "None.",
                  mPasses[pass].Name, mBuffers[handle].Name);
        ++mValidationErrorCount;
        return false;
    }
    if (write && !IsWriteUsage(usage)) {
        LOG_ERROR("RenderGraph: pass '{}' declares a write to buffer '{}' "
                  "with read-only usage {}.",
                  mPasses[pass].Name, mBuffers[handle].Name,
                  static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }
    if (!write && IsWriteUsage(usage)) {
        LOG_ERROR("RenderGraph: pass '{}' declares a read of buffer '{}' with "
                  "write usage {}.",
                  mPasses[pass].Name, mBuffers[handle].Name,
                  static_cast<int>(usage));
        ++mValidationErrorCount;
        return false;
    }

    if (!write && mBuffers[handle].LastWriter == InvalidPass &&
        !mImportedBuffers.contains(handle)) {
        LOG_ERROR("RenderGraph: pass '{}' reads buffer '{}' before it is "
                  "ever written.",
                  mPasses[pass].Name, mBuffers[handle].Name);
        ++mValidationErrorCount;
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
            const auto it = mImportedTextures.find(id);
            if (it == mImportedTextures.end() || it->second.empty()) {
                LOG_ERROR("RenderGraph: imported texture '{}' has no image.",
                          mTextures[id].Name);
                continue;
            }

            std::vector<std::shared_ptr<Image>> frames = it->second;
            if (frames.size() == 1) {
                frames.resize(frameCount, frames.front());
            } else if (frames.size() != frameCount) {
                LOG_ERROR("RenderGraph: imported texture '{}' provides {} "
                          "image(s) for {} frame slot(s).",
                          mTextures[id].Name, frames.size(), frameCount);
                frames.resize(frameCount, frames.front());
            }
            mPhysicalTextures[id] = std::move(frames);
            continue;
        }

        const TextureDesc &desc = mTextures[id].Desc;
        std::vector<std::shared_ptr<Image>> frames;
        std::string debugName = mTextures[id].Name + "_";
        frames.reserve(frameCount);
        for (u32 i = 0; i < frameCount; ++i) {
            frames.push_back(std::shared_ptr<Image>(Image::Create(
                desc.Size.x, desc.Size.y, desc.Format,
                mTextureLifetimes[id].FirstLayout, desc.ArrayLayers,
                desc.MipLevels, desc.SeparateViews, desc.SampleCount,
                ImageUsage::None, debugName + std::to_string(i))));
        }
        mPhysicalTextures[id] = std::move(frames);
    }

    mPhysicalBuffers.assign(mBuffers.size(), {});
    for (BufferID id = 0; id < static_cast<BufferID>(mBuffers.size()); ++id) {
        if (!mBufferLifetimes[id].Live) {
            continue;
        }

        if (mImportedBuffers.contains(id)) {
            const auto it = mImportedBuffersData.find(id);
            if (it == mImportedBuffersData.end() || it->second.empty()) {
                LOG_ERROR("RenderGraph: imported buffer '{}' has no buffer.",
                          mBuffers[id].Name);
                continue;
            }

            std::vector<std::shared_ptr<StorageBufferImpl>> frames = it->second;
            if (frames.size() == 1) {
                frames.resize(frameCount, frames.front());
            } else if (frames.size() != frameCount) {
                LOG_ERROR("RenderGraph: imported buffer '{}' provides {} "
                          "buffer(s) for {} frame slot(s).",
                          mBuffers[id].Name, frames.size(), frameCount);
                frames.resize(frameCount, frames.front());
            }
            mPhysicalBuffers[id] = std::move(frames);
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
    for (ResourceID id = 0; id < static_cast<ResourceID>(mTextures.size());
         ++id) {
        if (!mTextureLifetimes[id].Live) {
            continue;
        }
        const auto &desc = mTextures[id].Desc;
        const u32 mips = std::max(1u, desc.MipLevels);
        const u32 layers = std::max(1u, desc.ArrayLayers);
        textureSchedules[id] = {
            mips,
            layers,
            std::vector<SubresourceState>(static_cast<size_t>(mips) * layers),
        };
    }

    std::vector<BufferScheduleState> bufferStates(mBuffers.size());

    struct SliceAccess {
        ImageLayout Layout{ImageLayout::Undefined};
        b8 Write{false};
        b8 Touched{false};
    };

    struct PassTextureAccess {
        ResourceID Handle;
        std::vector<SliceAccess> Slices;
    };

    struct MergedBufferAccess {
        BufferID Handle;
        b8 Write{false};
    };

    for (PassID passId : passes) {
        const PassNode &pass = mPasses[passId];
        std::vector<BarrierOp> &ops = mBarrierOps[passId];

        std::vector<PassTextureAccess> textures;
        std::unordered_map<ResourceID, size_t> textureLookup;
        textures.reserve(pass.TextureAccesses.size());
        textureLookup.reserve(pass.TextureAccesses.size());

        for (const ResourceAccess &access : pass.TextureAccesses) {
            const ImageLayout desired = DefaultLayoutForUsage(access.Usage);
            if (desired == ImageLayout::Undefined) {
                continue;
            }

            const TextureSchedule &sched = textureSchedules[access.Handle];
            auto [it, inserted] =
                textureLookup.try_emplace(access.Handle, textures.size());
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
            TextureSchedule &sched = textureSchedules[passTex.Handle];
            const size_t opStartIdx = ops.size();

            for (u32 mip = 0; mip < sched.MipCount; ++mip) {
                u32 runStart = sched.LayerCount;
                ImageLayout runLayout = ImageLayout::Undefined;

                auto flushRun = [&](u32 runEnd) {
                    if (runStart < runEnd) {
                        ops.push_back({
                            BarrierKind::Image,
                            passTex.Handle,
                            runLayout,
                            mip,
                            1,
                            runStart,
                            runEnd - runStart,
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

            const size_t emitted = ops.size() - opStartIdx;
            if (sched.MipCount > 1 && emitted == sched.MipCount) {
                const ImageLayout firstLayout = ops[opStartIdx].NewLayout;
                b8 canCollapse = true;
                for (u32 m = 0; m < sched.MipCount; ++m) {
                    const BarrierOp &op = ops[opStartIdx + m];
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
                    ops.push_back({
                        BarrierKind::Image,
                        passTex.Handle,
                        firstLayout,
                        0,
                        sched.MipCount,
                        0,
                        sched.LayerCount,
                    });
                }
            }
        }

        // --- Buffers ---
        std::vector<MergedBufferAccess> buffers;
        std::unordered_map<BufferID, size_t> bufferLookup;
        buffers.reserve(pass.BufferAccesses.size());
        bufferLookup.reserve(pass.BufferAccesses.size());

        for (const ResourceAccess &access : pass.BufferAccesses) {
            const b8 write = IsWriteUsage(access.Usage);
            auto [it, inserted] =
                bufferLookup.try_emplace(access.Handle, buffers.size());
            if (inserted) {
                buffers.push_back({access.Handle, write});
            } else {
                buffers[it->second].Write = buffers[it->second].Write || write;
            }
        }

        for (const MergedBufferAccess &access : buffers) {
            BufferScheduleState &state = bufferStates[access.Handle];

            const b8 readAfterRead = state.LastAccessRead && !access.Write;
            if (!state.HasAccess || !readAfterRead) {
                ops.push_back({
                    BarrierKind::Buffer,
                    access.Handle,
                    ImageLayout::Undefined,
                    0,
                    1,
                    0,
                    1,
                });
            }

            state.HasAccess = true;
            state.LastAccessRead = !access.Write;
        }
    }
}

std::vector<PassID> RenderGraph::CullDeadPasses() const {
    std::vector<b8> keep(mPasses.size(), false);
    std::vector<PassID> stack;

    for (const auto &pass : mPasses) {
        b8 anchored = pass.SideEffect;

        if (!anchored) {
            for (const auto &access : pass.TextureAccesses) {
                if (mImportedResources.contains(access.Handle) &&
                    IsWriteUsage(access.Usage)) {
                    anchored = true;
                    break;
                }
            }
        }

        if (!anchored) {
            for (const auto &access : pass.BufferAccesses) {
                if (mImportedBuffers.contains(access.Handle) &&
                    IsWriteUsage(access.Usage)) {
                    anchored = true;
                    break;
                }
            }
        }

        if (anchored) {
            keep[pass.Id] = true;
            stack.push_back(pass.Id);
        }
    }

    while (!stack.empty()) {
        PassID current = stack.back();
        stack.pop_back();

        for (PassID producer : mPasses[current].Producers) {
            if (!keep[producer]) {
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

b8 RenderGraph::TopologicalSort(const std::vector<PassID> &passes,
                                std::vector<PassID> &sorted) const {
    sorted.clear();
    sorted.reserve(passes.size());

    if (passes.empty()) {
        return true;
    }

    std::vector<b8> live(mPasses.size(), false);
    for (PassID passId : passes) {
        live[passId] = true;
    }

    std::vector<u32> inDegree(mPasses.size(), 0);
    for (PassID passId : passes) {
        for (PassID consumer : mPasses[passId].Consumers) {
            if (live[consumer]) {
                ++inDegree[consumer];
            }
        }
    }

    // Deterministic order: always process the lowest ready pass ID so the
    // result only depends on the graph declaration, never on hash layout.
    std::priority_queue<PassID, std::vector<PassID>, std::greater<PassID>>
        ready;
    for (PassID passId : passes) {
        if (inDegree[passId] == 0) {
            ready.push(passId);
        }
    }

    while (!ready.empty()) {
        const PassID current = ready.top();
        ready.pop();
        sorted.push_back(current);

        for (PassID consumer : mPasses[current].Consumers) {
            if (!live[consumer]) {
                continue;
            }
            if (--inDegree[consumer] == 0) {
                ready.push(consumer);
            }
        }
    }

    if (sorted.size() != passes.size()) {
        LOG_ERROR(
            "RenderGraph: cycle detected, topological sort produced {} of "
            "{} live passes.",
            sorted.size(), passes.size());
        sorted.clear();
        return false;
    }

    return true;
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

void RenderGraphBuilder::ReadTexture(ResourceID handle, ResourceUsage usage,
                                     const SubresourceRange &range) {
    if (!mGraph.ValidateTextureAccess(mPass, handle, usage, false)) {
        return;
    }
    mGraph.RegisterTextureRead(mPass, handle);
    mGraph.RecordTextureAccess(mPass, handle, usage, {}, false, range);
}

void RenderGraphBuilder::WriteTexture(ResourceID handle, ResourceUsage usage,
                                      const SubresourceRange &range) {
    WriteTexture(handle, usage, {}, range);
}

void RenderGraphBuilder::WriteTexture(ResourceID handle, ResourceUsage usage,
                                      const AttachmentInfo &attachment,
                                      const SubresourceRange &range) {
    if (!mGraph.ValidateTextureAccess(mPass, handle, usage, true)) {
        return;
    }
    mGraph.RegisterTextureWrite(mPass, handle);
    mGraph.RecordTextureAccess(mPass, handle, usage, attachment, true, range);
}

void RenderGraphBuilder::ReadBuffer(BufferID handle, ResourceUsage usage) {
    if (!mGraph.ValidateBufferAccess(mPass, handle, usage, false)) {
        return;
    }
    mGraph.RegisterBufferRead(mPass, handle);
    mGraph.RecordBufferAccess(mPass, handle, usage);
}

void RenderGraphBuilder::WriteBuffer(BufferID handle, ResourceUsage usage) {
    if (!mGraph.ValidateBufferAccess(mPass, handle, usage, true)) {
        return;
    }
    mGraph.RegisterBufferWrite(mPass, handle);
    mGraph.RecordBufferAccess(mPass, handle, usage);
}

void RenderGraphBuilder::SetSideEffect(b8 sideEffect) {
    mGraph.mPasses[mPass].SideEffect = sideEffect;
}

void RenderGraphBuilder::SetAutoRendering(b8 autoRendering) {
    mGraph.mPasses[mPass].AutoRendering = autoRendering;
}
} // namespace SnowEngine::RenderGraph
