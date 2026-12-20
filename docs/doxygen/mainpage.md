# SnowEngine API Reference {#mainpage}

Welcome to the generated C and C++23 API reference for **SnowEngine**.

> Looking for high-level architecture guides or the **SnowEditor** user manual?
> Return to the [SnowEngine Documentation](../index.html).

## API Layers

- **Public C API** — `include/SnowEngine/SnowEngine.h`: Stable C ABI consumed by `SnowEditor` via ClangSharp P/Invoke bindings and external hosts.
- **Engine API Bridge** — `src/Api/`: C API implementation, headless `FrameMailbox`, and `EditorCamera`.
- **Core & Assets** — `src/Core/` & `src/Core/Assets/`: `Application`, `ILayer`, `ISystem`, `JobSystem`, `Logger`, `Project`, `Scene` (EnTT), `Components`, `TransformPropagationSystem`, and YAML-backed asset manifests/loaders/importers.
- **Graphics** — `src/Graphics/`: `RenderGraph`, `Graphics` orchestrator, `GpuScene`, `GpuCulling`, `ShadowMapping`, `RayTracing`, `GlobalIllumination`, `Postprocessing`, and resource managers (`LightManager`, `MaterialManager`, `MeshManager`, `Model`).
- **Abstract Renderer** — `src/Graphics/Renderer/`: Backend-agnostic interfaces for `RenderDevice`, `CommandBuffer`, `Pipeline`, `Buffers`, `Texture`, `DescriptorSet`, `MemoryPool`, `AccelerationStructure`, `Shader`, and `ShaderManifest`.
- **Vulkan RHI** — `src/RHI/`: Concrete Vulkan implementation built on Volk, VMA, shaderc, and SPIRV-Cross.

## Quick Links

- [Files](files.html) — Browse headers by directory (`include/SnowEngine/SnowEngine.h`, `src/Core`, `src/Graphics`, `src/RHI`).
- [Classes & Structs](annotated.html) — Complete index of C structs and C++ classes.
- [Namespaces](namespaces.html) — Browse the `SnowEngine` C++ namespace hierarchy.
