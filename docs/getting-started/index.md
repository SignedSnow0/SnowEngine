# Getting Started

This guide covers prerequisites, repository layout, building **SnowEngine** and **SnowEditor**, running the headless self-test, and regenerating C# interop bindings.

## Prerequisites

| Dependency                    | Requirement                                                                                                                                                   | Purpose                                                                |
| :---------------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------ | :--------------------------------------------------------------------- |
| **Vulkan SDK**                | Vulkan 1.4-capable SDK (`VULKAN_SDK` set) with `volk`, `VMA`, `shaderc`, and `spirv-cross-core`                                                               | Core graphics backend, runtime GLSL compilation, and shader reflection |
| **GPU / Driver**              | Vulkan 1.4 with `VK_EXT_mesh_shader`, `VK_KHR_acceleration_structure`, `VK_KHR_ray_query`, `VK_KHR_ray_tracing_pipeline`, `VK_KHR_ray_tracing_position_fetch` | Meshlet rendering and ray-queried global illumination                  |
| **CMake & Ninja**             | CMake `>= 3.22` and `ninja`                                                                                                                                   | Native C++23 engine build via `CMakePresets.json`                      |
| **C++23 Compiler**            | MSVC x64 (Windows) or Clang/GCC with C++23 support (Linux/macOS)                                                                                              | Compiling `SnowEngine`                                                 |
| **.NET SDK**                  | `.NET 11.0` SDK                                                                                                                                               | Building and running `SnowEditor` and `ClangSharpPInvokeGenerator`     |
| **Docs Tooling _(optional)_** | `uv` (or `zensical`), `doxygen`, and optionally Graphviz `dot`                                                                                                | Building and previewing documentation locally                          |

## Cloning the Repository

Clone with submodules so all bundled C++ dependencies are populated:

```bash
git clone --recursive https://github.com/SignedSnow0/SnowEngine.git
cd SnowEngine
```

If you already cloned without `--recursive`, initialize submodules with:

```bash
git submodule update --init --recursive
```

!!! note "Bundled Third-Party Libraries"
`assimp`, `meshoptimizer`, `yaml-cpp`, `glm`, `stb`, and `entt` are bundled as Git submodules under `SnowEngine/external/` and linked statically into `SnowEngine` so the resulting shared library is self-contained (apart from the system Vulkan loader).

## Building SnowEngine

`SnowEngine` uses `CMakePresets.json` (Ninja generator, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`) with OS-conditioned presets:

| Platform           | Debug Preset    | Release Preset    |
| :----------------- | :-------------- | :---------------- |
| Windows (x64 MSVC) | `windows-debug` | `windows-release` |
| Linux              | `linux-debug`   | `linux-release`   |
| macOS              | `macos-debug`   | `macos-release`   |

=== "Windows (PowerShell)"

    Run from a Visual Studio x64 Developer prompt (or let `SnowEditor`'s MSBuild target locate MSVC automatically via `vswhere.exe`):

    ```powershell
    cmake --preset windows-debug
    cmake --build --preset windows-debug
    ```

=== "Linux"

    ```bash
    cmake --preset linux-debug
    cmake --build --preset linux-debug
    ```

=== "macOS"

    ```bash
    cmake --preset macos-debug
    cmake --build --preset macos-debug
    ```

### Build Outputs

- **Intermediates**: `SnowEngine/obj/<Config>/` (`Debug` or `Release`)
- **Shared Library**: `SnowEngine/bin/<Config>/SnowEngine.dll` (+ `.pdb`), `libSnowEngine.so`, or `libSnowEngine.dylib`

## Building & Running SnowEditor

`SnowEditor/SnowEditor.csproj` orchestrates the entire stack automatically:

1. **`GenerateSnowEngineBindings`** runs `ClangSharpPInvokeGenerator` whenever `SnowEngine/include/SnowEngine/SnowEngine.h` or interop config changes.
2. **`BuildSnowEngine`** invokes the matching CMake preset (`windows|linux|macos-debug|release`) to build the native engine.
3. **`CopySnowEngine`** copies `SnowEngine.dll` / `.so` / `.dylib` next to the managed executable.

```bash
dotnet build SnowEditor/SnowEditor.csproj -c Debug
dotnet run --project SnowEditor/SnowEditor.csproj -c Debug
```

Useful MSBuild switches during rapid UI iteration:

```bash
# Skip native CMake build when only C# files changed
dotnet build SnowEditor/SnowEditor.csproj -p:SkipSnowEngineBuild=true

# Skip ClangSharp binding regeneration
dotnet build SnowEditor/SnowEditor.csproj -p:SkipSnowEngineBindingGeneration=true
```

## Regenerating C# Interop Bindings

The pinned `ClangSharpPInvokeGenerator` tool (`.config/dotnet-tools.json`) generates `SnowEditor/src/Engine/Interop/Generated/SnowEngine.Generated.cs` directly from `SnowEngine/include/SnowEngine/SnowEngine.h` using `tools/interop/ClangSharp.rsp`.

To regenerate bindings manually from the repository root:

=== "Windows (PowerShell)"

    ```powershell
    .\tools\interop\regenerate.ps1
    ```

=== "Linux / macOS"

    ```bash
    ./tools/interop/regenerate.sh
    ```

## Building Documentation Locally

Documentation uses **Zensical** for architecture/editor guides and **Doxygen + Doxygen Awesome** for the `/api/` reference:

=== "Windows (PowerShell)"

    ```powershell
    # Instant live-reload while editing Markdown
    .\tools\docs\serve.ps1

    # Full build + preview including /api/
    .\tools\docs\serve.ps1 -Full

    # Static build into site/
    .\tools\docs\build.ps1
    ```

=== "Linux / macOS"

    ```bash
    # Instant live-reload while editing Markdown
    ./tools/docs/serve.sh

    # Full build + preview including /api/
    ./tools/docs/serve.sh --full

    # Static build into site/
    ./tools/docs/build.sh
    ```
