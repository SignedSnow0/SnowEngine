# SnowEngine Overview

**SnowEngine** is the main component of the prpoject, containing all the fundamental systems. It is built as a shared library in modern **C++23** and other apps can interact with it via the simple **C ABI**.

## Layered Architecture

SnowEngine enforces strict dependency inversion principles so that each subsystem is independent and fully modular, allowing for an extensible architecture and separation of responsabilities. For example we have: `Application -> Graphics -> Vulkan`.

```mermaid
flowchart TD
    Host["Host Application / SnowEditor\n(C# .NET 11 · ClangSharp P/Invoke)"]
    CAPI["Public C API\n(include/SnowEngine/SnowEngine.h)"]
    Core["Core & Assets\n(src/Core · src/Core/Assets)"]
    Graphics["Graphics & RenderGraph\n(src/Graphics)"]
    Renderer["Abstract Renderer Layer\n(src/Graphics/Renderer)"]
    RHI["Vulkan 1.4 RHI\n(src/RHI)"]

    Host --> CAPI
    CAPI --> Core
    CAPI --> Graphics
    Core --> Renderer
    Graphics --> Core
    Graphics --> Renderer
    Renderer --> RHI
```

| Layer                     | Directory                         | Responsibility                                                                                                                                                                                                                           |
| :------------------------ | :-------------------------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Public C API & Bridge** | `include/SnowEngine/`, `src/Api/` | Stable C ABI (`v3`), exception boundary, headless `FrameMailbox` readback ring, and `EditorCamera`.                                                                                                                                      |
| **Core**                  | `src/Core/`                       | `Application` lifecycle, phase-driven `ISystem` loop, `JobSystem` work-stealing DAG scheduler, `Logger`, `EnginePaths`, `Project`, and EnTT-backed `Scene` / `Components` / `TransformPropagationSystem`.                                |
| **Assets**                | `src/Core/Assets/`                | Offline Assimp importer, `meshoptimizer` meshlet builder, atomic YAML manifests (`.model.yaml`, `.material.yaml`, `.instance.yaml`), 3-stage parallel `AssetLoader`, and non-owning `AssetPool<T>`.                                      |
| **Graphics**              | `src/Graphics/`                   | Declarative `RenderGraph` with transient memory aliasing, 18-pass deferred/GPU-driven pipeline (`Graphics`), `GpuScene`, `GpuCulling`, `ShadowMapping`, `RayTracing`, `GlobalIllumination`, `Postprocessing`, and GPU resource managers. |
| **Abstract Renderer**     | `src/Graphics/Renderer/`          | Backend-agnostic `IRenderDevice`, `CommandBuffer`, `Pipeline`, `Buffers`, `MemoryPool`, `VirtualBuffer`, `ImageHeap`, `Texture`, `DescriptorSet`, `AccelerationStructure`, and `ShaderManifest`.                                         |
| **Vulkan RHI**            | `src/RHI/`                        | Concrete Vulkan 1.4 implementation on Volk + VMA, Dynamic Rendering, Synchronization2, Mesh Shaders, Ray Tracing / Ray Query, bindless descriptor indexing, and dual-pass `shaderc` + `SPIRV-Cross` compilation/caching.                 |

## Core Design Principles

1. **Headless by Construction**: SnowEngine owns no OS window or swapchain. It renders to an offscreen `R8G8B8A8_UNORM` composite target and hands frames to the host via an asynchronous GPU-to-CPU readback ring (`FrameMailbox`), letting any desktop UI (like Avalonia) or automated test harness host it cleanly.
2. **Strict RHI Isolation**: Neither `Core`, `Assets`, `Graphics`, nor `Api` includes Vulkan headers. Every GPU allocation, barrier, and dispatch routes through `IRenderDevice` and `CommandBuffer`.
3. **Frame-in-Flight Safety Without Pipeline Stalls**: Dynamic GPU buffers (`MeshManager`, `MaterialManager`, `LightManager`, `TLAS` instance buffers) are replicated per frame-in-flight (`2..4`) and paired with a tick-based deferred deletion queue in `VkCore`, avoiding `vkDeviceWaitIdle` during normal scene mutations.
4. **Reversed-Z Coordinate Convention**: Cameras project into Vulkan `[0, 1]` clip-space depth (`GLM_FORCE_DEPTH_ZERO_TO_ONE`) with **Reversed-Z** (`near = 1.0`, `far = 0.0`) and `GreaterEqual` depth testing for high precision at long view distances and conservative `min` HZB occlusion culling.
5. **Parallel CPU Work, Deterministic GPU Commits**: Heavy CPU work (Assimp parsing, meshlet construction, `stb_image` decoding, large transform hierarchies) fans out across the `JobSystem` worker pool, while GPU uploads and registry mutations commit cleanly on the engine render thread.

## Subsystem Guides

- **[Core Architecture](architecture.md)** — `Application`, `EngineMode`, 6-phase `ISystem` loop, `JobSystem`, `Logger`, `IEvent`, `EnginePaths`, and `Project` layout.
- **[ECS & Scene](ecs-and-scene.md)** — EnTT `Scene` registry, `Entity`, components, `TransformPropagationSystem`, and `ICamera` frustum planes.
- **[Asset Pipeline](assets.md)** — Assimp import, `meshoptimizer` meshlets, YAML manifests, 3-stage `AssetLoader`, and weak `AssetPool<T>`.
- **[Render Graph](render-graph.md)** — `RgBuilder`, resource versioning, dead-pass culling, transient `ImageHeap` aliasing, and Sync2 barrier compilation.
- **[Rendering Pipeline](rendering-pipeline.md)** — End-to-end 18-pass frame graph, GPU culling, mesh shaders, CSM shadows, ray-queried GI, deferred PBR, bloom, and AgX composite.
- **[RHI & Shaders](rhi-and-shaders.md)** — Abstract `Renderer` boundary, Vulkan 1.4 features, VMA virtual/placed memory, bindless descriptors, and `shaderc` / `SPIRV-Cross` caching.
- **[C API & Interop](c-api-and-interop.md)** — `SnowEngine.h` conventions, `FrameMailbox` leasing, `EditorCamera`, and ClangSharp P/Invoke generation.
