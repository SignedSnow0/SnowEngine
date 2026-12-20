# API Reference

The complete C and C++23 API reference for **SnowEngine** is generated directly from source headers with **Doxygen** and styled with **Doxygen Awesome**.

[Open Full API Reference](api/index.html){ .md-button .md-button--primary }

!!! note "Previewing `/api/` Locally"
    Running `tools/docs/serve.ps1` (or `./tools/docs/serve.sh`) in default live-reload mode serves Markdown pages only.
    Use `tools/docs/serve.ps1 -Full` (or `./tools/docs/serve.sh --full`) to build and serve the combined site including `/api/`.

## Direct Entry Points

| Section | Scope | Link |
| :--- | :--- | :--- |
| **API Home** | Generated Doxygen landing page & module summary | [api/index.html](api/index.html) |
| **Public C API** | Versioned external C ABI (`SnowEngine/include/SnowEngine/SnowEngine.h`) | [SnowEngine.h](api/SnowEngine_8h.html) |
| **Classes & Structs** | Complete index of C structs and C++ classes | [annotated.html](api/annotated.html) |
| **Namespaces** | `SnowEngine` and `SnowEngine::Vulkan` namespace hierarchy | [namespaces.html](api/namespaces.html) |
| **Files** | Browse headers by directory (`include/`, `src/Api/`, `src/Core/`, `src/Graphics/`, `src/RHI/`) | [files.html](api/files.html) |

## API Stability & Boundaries

SnowEngine intentionally separates its external ABI from its internal C++23 implementation:

- **Public C API (`SnowEngine/include/SnowEngine/SnowEngine.h`)** — The only exported binary surface of `SnowEngine.dll` / `libSnowEngine.so` / `libSnowEngine.dylib` (all internal C++ symbols are built with hidden visibility). Guarded by `SNOWENGINE_API_VERSION` and consumed by `SnowEditor` via ClangSharp P/Invoke bindings. See [C API & Interop](engine/c-api-and-interop.md) for ABI conventions and leasing semantics.
- **Engine API Bridge (`SnowEngine/src/Api/`)** — Internal implementation of the C ABI, the triple-buffered `FrameMailbox`, and `EditorCamera`.
- **Core & Assets (`SnowEngine/src/Core/`, `SnowEngine/src/Core/Assets/`)** — `Application`, `ISystem`, `JobSystem`, `Logger`, `Project`, EnTT `Scene`/`Entity`/`Components`, `TransformPropagationSystem`, `ICamera`, and the YAML-backed asset pipeline.
- **Graphics (`SnowEngine/src/Graphics/`)** — `RenderGraph`, `Graphics`, `GpuScene`, `GpuCulling`, `ShadowMapping`, `RayTracing`, `GlobalIllumination`, `Postprocessing`, and GPU managers (`MeshManager`, `MaterialManager`, `LightManager`).
- **Abstract Renderer (`SnowEngine/src/Graphics/Renderer/`)** — Backend-agnostic GPU abstraction (`IRenderDevice`, `CommandBuffer`, `Pipeline`, `Buffers`, `MemoryPool`, `VirtualBuffer`, `ImageHeap`, `Texture`, `DescriptorSet`, `AccelerationStructure`, `ShaderManifest`).
- **Vulkan RHI (`SnowEngine/src/RHI/`)** — Concrete Vulkan 1.4 implementation (`VkCore`, Volk, VMA, Synchronization2, Dynamic Rendering, Mesh Shaders, Ray Tracing, `shaderc` + `SPIRV-Cross`).
