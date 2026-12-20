# Render Graph

`SnowEngine/src/Graphics/RenderGraph.h/.cpp` provides a declarative, compiled frame graph that automates **pass ordering**, **dead-pass culling**, **placed transient memory aliasing**, **Vulkan Synchronization2 barriers**, and **dynamic rendering setup**.

## Core Abstractions

- **Opaque Handles**: Strongly typed 32-bit indices (`ResourceHandle` for textures, `BufferHandle` for storage buffers, `PassHandle` for passes, `AllocationHandle` for physical memory blocks).
- **`RgBuilder`**: Passed to each pass's setup lambda in `RenderGraph::AddPass<PassData>(name, PassType, setup, execute)`. Passes declare:
  - `CreateTexture(name, TextureDescription)` / `CreateBuffer(name, BufferDescription)` (transient resources managed per frame-in-flight).
  - `ReadTexture` / `WriteTexture` (with `ResourceUsage`, optional `AttachmentInfo` for load/store/clear/mip/layer, and `SubresourceRange`).
  - `ReadBuffer` / `WriteBuffer`.
  - `SetSideEffect(true)` (marks a pass as a culling root, e.g., `Composite`) and `SetAutoRendering(bool)` (controls whether `RenderGraph::Execute` wraps the pass in `BeginRendering`/`EndRendering` automatically).
- **`RgContext`**: Passed at execution time (`GetTexture`, `GetBuffer`, `GetRenderTargets`).

### Transient vs. Imported Resources & Hazard Versioning

- **Created (Transient)** resources are allocated per frame-in-flight during `Compile(frameCount)` and may alias physical GPU memory with non-overlapping resources.
- **Imported (Persistent)** resources (`ImportTexture` / `ImportBuffer`) are owned externally (e.g., GI temporal history buffers), are never aliased into transient blocks, and any write to an imported resource automatically anchors that pass against culling.
- **Resource Versioning**: Every texture and buffer entry tracks a chain of `ResourceVersion { WriterPass, ReaderPasses }`:
  - A **read** adds a RAW edge from `Versions.back().WriterPass` and validates that transient resources are never read before being written.
  - A **write** adds WAW (from prior writer) and WAR (from all prior readers) edges and appends a new `ResourceVersion`.

## Atomic Compilation Pipeline (`RenderGraph::Compile`)

`RenderGraph` compiles once at startup and on viewport/settings rebuilds, caching a reusable `CompiledPlan` executed every frame:

```mermaid
flowchart LR
    V["1. Validate\nHandles & R/W Rules"] --> C["2. Dead-Pass Cull\nReverse DFS from\nSideEffect & Imported Writes"]
    C --> E["3. Build DAG Edges\nDeduplicate Dependents"]
    E --> T["4. Topological Sort\nMin-Heap Kahn (by PassID)\nCycle Detection"]
    T --> L["5. Lifetime Scan\n[FirstUse, LastUse]\nAccumulate ImageUsage"]
    L --> A["6. Transient Memory\nGreedy First-Fit Aliasing\nImageHeap & Buffer Blocks"]
    A --> B["7. Compile Barriers\nAliasing Barriers + Per-(Mip,Layer)\nLayout & Hazard Transitions"]
```

1. **Validation**: Rejects invalid handles, `ResourceUsage::None`, mismatched read/write calls, or reads of unwritten transients before touching the existing plan.
2. **Dead-Pass Culling**: Reverse DFS from passes with `SideEffect == true` or writes to imported resources marks only reachable producers `Alive`.
3. **Deterministic Topological Sort**: Kahn's algorithm backed by a min-heap ordered by `PassHandle::mID` guarantees deterministic execution order and detects dependency cycles.
4. **Lifetime Scan**: Computes each live resource's `[FirstUse, LastUse]` pass interval and OR-accumulates its `ImageUsage` flags across all live consumers.
5. **Transient Memory Allocation & Aliasing**:
   - Retains two persistent 256 MiB pools across graph rebuilds (`mTransientImagePool` and `mTransientBufferPool`) to eliminate VRAM churn on viewport resizes.
   - Sorts live resources by `FirstUse` and assigns them **greedy first-fit** into `PhysicalBlock`s whose `AvailableAfter < life.FirstUse`:
     - **Textures (Placed Aliasing)**: Creates unbound driver images (`Image::CreateUnbound`) per frame slot to query exact `RequiredMemorySize`, `RequiredAlignment`, and `RequiredMemoryTypeBits`, then binds each image at offset `0` into shared `ImageHeap`s (`BindToHeap`) whenever capacity, alignment, and memory type bits match.
     - **Buffers**: Reuses the same `StorageBufferImpl` directly across non-overlapping transient buffer lifetimes when capacity is sufficient.
6. **Barrier Compilation**:
   - **Phase 1 — Aliasing Barriers**: Whenever ownership of a shared `PhysicalBlock` changes between passes (including across the frame wrap-around boundary via `kAliasedFrameStart`), emits an aliasing barrier (`ALL_COMMANDS`) and resets the incoming image's tracked layout to `Undefined`.
   - **Phase 2 — State & Layout Transitions**: Tracks per-`(mip, layer)` `SubresourceState { Layout, HasAccess, LastAccessRead }`. Promotes conflicting intra-pass usages to `ImageLayout::General`, skips redundant read-after-read barriers when layouts match, coalesces contiguous array layers, and collapses uniform mip ranges into a single barrier.

## Frame Execution (`RenderGraph::Execute`)

For each live pass in `CompiledPlan::SortedPasses`:

1. Emits aliasing barriers in their own `cmd->PipelineBarrier(...)` batch **before** state/layout transition barriers.
2. Opens a GPU debug marker (`cmd->BeginDebugLabel(pass.Name)`) for RenderDoc / profiler visibility.
3. Calls `cmd->BeginRendering(ctx.GetRenderTargets(), extent, {0, 0})` automatically when `AutoRendering == true` and `PassType == Graphics`.
4. Invokes the pass execute lambda, closes `EndRendering` (if auto), and ends the debug label.
