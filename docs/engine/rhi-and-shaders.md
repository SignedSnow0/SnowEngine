# RHI & Shaders

SnowEngine separates backend-agnostic GPU concepts in **`SnowEngine/src/Graphics/Renderer/`** from the concrete **Vulkan 1.4** implementation in **`SnowEngine/src/RHI/`**, paired with a runtime GLSL compiler, SPIRV-Cross reflection pipeline, and atomic on-disk shader cache.

```mermaid
flowchart LR
    Gfx["Graphics & Core\n(Zero Vulkan Includes)"] --> RD["Abstract Renderer\n(IRenderDevice, CommandBuffer, Pipeline,\nBuffers, MemoryPool, ImageHeap, Shader)"]
    RD --> Vk["Vulkan 1.4 RHI\n(Volk, VMA, Dynamic Rendering,\nSync2, Mesh Shaders, Ray Tracing)"]
    GLSL["assets/shaders/*.comp|mesh|task|frag"] --> SC["shaderc Dual-Pass\n(O0 Reflection + Perf SPIR-V)"]
    SC --> SX["SPIRV-Cross\nShaderManifest IR"]
    SC --> Cache["cache://shaders/\n(.spv + .manifest v4)"]
    SX --> Vk
```

## Abstract Renderer Layer (`src/Graphics/Renderer/`)

No header outside `src/RHI/` includes Vulkan headers. All GPU resources instantiate through `IRenderDevice::Create(GraphicsBackend::Vulkan, enableValidation)` and static `Create*` factories:

| Abstraction | Role |
| :--- | :--- |
| **`IRenderDevice`** | Device lifecycle (`SetFrameCount`, `Submit`, `WaitIdle`), tick-based deferred deletion (`EnqueueDeletion`, `FlushDeletions`, `FlushAllDeletions`), and GPU resource factories. |
| **`CommandBuffer`** | Per-frame-in-flight command recording, Dynamic Rendering (`BeginRendering`/`EndRendering`), indirect & mesh-task draws (`DrawMeshTasksIndirectCount`), debug markers, and batched `PipelineBarrier` (including `ImageBarrierInfo::Aliasing`). |
| **`Pipeline` / `ComputePipeline` / `RayTracingPipeline`** | Dynamic-rendering graphics pipelines (`CreateDynamic`, no legacy render pass object), compute pipelines (`Dispatch`), and ray tracing pipelines (`TraceRays` with SBT). Supports binding descriptor sets and pushing constants by **reflected name**. |
| **`Buffers` & `Vertex`** | `VertexBuffer` (64-byte `alignas(16)` PBR `Vertex`), `IndexBuffer`, and typed `UniformBuffer<T>`, `StorageBuffer<T>` (BDA + dynamic growth), and `IndirectBuffer<T>` (also SSBO-bindable for GPU culling). |
| **`MemoryPool`, `VirtualBuffer` & `ImageHeap`** | Dedicated host-visible dynamic pools (64 MiB default) and device-local buffer/image pools (256 MiB default); `VirtualBuffer` offset sub-allocation with batched staging uploads (`UploadBatch`); `ImageHeap` raw placed allocations for RenderGraph aliasing. |
| **`Image` & `Texture`** | Regular, pooled, and unbound (`CreateUnbound` + `BindToHeap`) images; synchronous `Readback` and pipelined async `RecordReadback` / `FetchReadback`. |
| **`DescriptorSet`** | Reflected-name and binding-index updates for UBOs, SSBOs, textures, storage images, and TLAS handles, including variable-count bindless arrays. |
| **`AccelerationStructure`** | `BottomLevelAccelerationStructure` (from buffers or raw BDA) and `TopLevelAccelerationStructure` (inline per-frame `RecordUpdateInstances`). |
| **`Shader` & `ShaderManifest`** | Backend-agnostic reflected IR covering 14 shader stages, descriptor bindings, push constants, specialization constants, and stage metadata. |

## Vulkan 1.4 RHI (`src/RHI/`)

### Initialization, Volk & Required Features (`VkCore`)
- **Dynamic Function Loading**: Uses **Volk** (`VK_NO_PROTOTYPES`) and dynamic VMA bindings (`VMA_DYNAMIC_VULKAN_FUNCTIONS 1`), loading instance and device entry points at runtime.
- **Target API**: **`VK_API_VERSION_1_4`**. Validation layers (`VK_LAYER_KHRONOS_validation`) and `VkDebugUtilsMessengerEXT` are toggled by `enableValidation`; `VK_EXT_debug_utils` is enabled whenever available for RenderDoc debug labels.
- **Required Features & Extensions**:
  - **Core 1.1–1.3**: `dynamicRendering`, `synchronization2`, `bufferDeviceAddress`, `scalarBlockLayout`, `drawIndirectCount`, `multiDrawIndirect`, `drawIndirectFirstInstance`, `depthClamp`, `maintenance4`, `shaderDemoteToHelperInvocation`, `storageBuffer8BitAccess`, and full descriptor indexing (`UPDATE_AFTER_BIND`, `PARTIALLY_BOUND`, `VARIABLE_DESCRIPTOR_COUNT`, runtime arrays).
  - **Extensions**: `VK_EXT_mesh_shader`, `VK_KHR_acceleration_structure`, `VK_KHR_ray_tracing_pipeline`, `VK_KHR_ray_query`, `VK_KHR_deferred_host_operations`, `VK_KHR_ray_tracing_position_fetch`.
- **Core RHI Services**:
  - **Tick-Based Deferred Deletion Queue**: Retires destroyed GPU resources after `mFrameCount` completed frames in `WaitForFrame`, draining cascading destructions on `WaitIdle`.
  - **Immutable Sampler Cache**: Deduplicates `VkSampler` objects by packed 64-bit state key.
  - **Persistent Pipeline Cache**: Loaded from and atomically saved to `cache://pipeline_cache.bin`.

### VMA Memory, Placed Aliasing & Synchronization2
- **VMA Allocator**: Created with `VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT` and automatic leak dumps (`vma_leak_dump.json`) on teardown.
- **`VkVirtualBuffer`**: Pairs a BDA-enabled mega-buffer with a `VmaVirtualBlock` (`MIN_TIME` strategy). Static pools pack `UploadBatch` regions (16-byte aligned) into a single staging buffer and single `vkCmdCopyBuffer`.
- **`VkImageHeap` & `VkImage`**: Unbound images set `VK_IMAGE_CREATE_ALIAS_BIT` and bind at offset `0` via `vmaBindImageMemory2` into 64 KB-aligned `VkImageHeap` allocations (with 12.5% headroom). Pipelined readbacks (`RecordReadback` / `FetchReadback`) use a per-frame host-cached staging buffer ring (`HOST_CACHED_BIT`) with zero GPU stalls.
- **Dynamic Rendering & Sync2**: `VkPipeline` chains `VkPipelineRenderingCreateInfo`, applies a negative-height Vulkan Y-flip viewport, and omits vertex/input-assembly state automatically when `VK_SHADER_STAGE_MESH_BIT_EXT` is present. `VkCommandBuffer` emits `vkCmdPipelineBarrier2` and defers `vkResetFences` until `VkCore::Submit` so recording errors cannot deadlock subsequent frames.

### Acceleration Structures & Bindless Descriptors
- **BLAS & TLAS**: BLAS builds enable `PREFER_FAST_TRACE_BIT_KHR | ALLOW_DATA_ACCESS_BIT_KHR` (supporting `ray_tracing_position_fetch`). TLAS maintains a per-frame 16-byte-aligned host-visible instance buffer ring and executes inline `vkCmdBuildAccelerationStructuresKHR` directly inside the frame command buffer—automatically choosing **in-place refit** (`MODE_UPDATE_KHR`) when instance count is unchanged and full rebuild (`MODE_BUILD_KHR`) otherwise.
- **Automatic Bindless Layouts**: Whenever SPIRV-Cross detects an unbounded runtime array (`resource.Count == 0`), `VkShader` allocates up to `16384` descriptors with `PARTIALLY_BOUND | VARIABLE_DESCRIPTOR_COUNT | UPDATE_AFTER_BIND`, automatically merging cross-stage bindings and push constant ranges in `VkPipeline`.

## Runtime Shader Compilation, Reflection & Caching

`VkShader` compiles GLSL shaders on demand via `shaderc` (`shaderc_env_version_vulkan_1_4`) and caches both bytecode and reflection metadata under `cache://shaders/<relpath>`:

1. **Cache Lookup**: `IsShaderCacheUpToDate` checks source modification times against `<name>.manifest`, and `LoadShaderArtifacts` verifies `kYamlManifestVersion == 4`, FNV-1a source hash equality, and valid `.spv` bounds.
2. **Dual-Pass Compilation on Miss**:
   - **Pass 1 (`shaderc_optimization_level_zero`)**: Preserves `OpName` symbols so `SPIRV-Cross` (`VkShaderManifest::Create`) can reflect exact descriptor names, push constant names, resource types, read/write access flags, workgroup sizes, task payload sizes, and mesh output limits.
   - **Pass 2 (`shaderc_optimization_level_performance`)**: Generates optimized SPIR-V bytecode used for `VkShaderModule` creation and persisted to disk.
3. **Atomic Cache Write**: Saves `<name>.spv` (deduplicated across entry points) and `<name>.manifest` (YAML v4) atomically via `.tmp` + replace so interrupted runs never leave corrupt shader caches.
