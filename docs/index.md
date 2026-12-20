# SnowEngine

**SnowEngine** is a modern game engine developed with modern state of the art technolgies. It is targeted towards relistic rendering with modern features, so compatibility is not one of the main targets as of now.

The engine is composed of different projects:

- **SnowEngine**: the main engine. It contains all the core subsystems like projects management, assests, resources and graphics. It is writtent in modern **C++23** and currently targets **Vulkan 1.4**, although a **RHI** has been implemented to add other APIs in the future, like **Directx 12**.
- **SnowEditor**: the editor for the engine. It is writtent in **C#** using **Avalonia UI** for portability towards linux.

```mermaid
flowchart LR
    Editor["SnowEditor"] -- "ClangSharp P/Invoke" --> CAPI["SnowEngine C API\n(SnowEngine.h)"]
    CAPI --> Core["Core & Assets\n(Application, ECS, JobSystem, ecc..)"]
    CAPI --> Graphics["Graphics"]
    Core --> Graphics
    Graphics --> Renderer["Renderer Hardware Interface"]
    Renderer --> RHI["Vulkan 1.4"]
```

## Key Architectural Components

- **Clear separation**: `SnowEngine` compiles as a self-contained shared library with a simple C API. `SnowEditor` binds to it automatically via ClangSharp P/Invoke and receives rendered frames through a triple-buffered headless `FrameMailbox`.
- **Declarative Render Graph**: All frame passes declare resource reads/writes through the render graph builder. The render graph then culls dead passes, sorts topologically, aliases transient textures on placed, and emits batched fences automatically. This allows for easy future extension of graphical effects and also will allow for a custom scriptable render pipeline.
- **GPU-Driven Meshlet Pipeline**: Geometry is preprocessed via `meshoptimizer` into meshlets stored into a single geometry buffer. The system also uses optized GPU driven rendering via frustim culling, HZB and meshlet culling.
- **Asynchrous Jobs**: All resource intensive jobs are deferred to a parallel `JobSystem`: a work-stealing DAG used, for example, for resource loading and preprocessing. Once the work has been complete dynamic buffers transfer the data to the engine and GPU in a single frame.

## Where to Go Next

- **[Getting Started](getting-started/index.md)** — Prerequisites, CMake presets, building SnowEngine and SnowEditor, and regenerating C# bindings.
- **[SnowEngine Architecture](engine/index.md)** — Deep dive into Core, ECS, Assets, Render Graph, Rendering Pipeline, RHI/Shaders, and the C API.
- **[SnowEditor Guide](editor/index.md)** — Editor architecture, workspace layout, camera & gizmo controls, scene/material editing, and RenderDoc capture.
- **[API Reference](api-reference.md)** — Generated Doxygen reference for both `SnowEngine.h` and the internal C++23 subsystems.
