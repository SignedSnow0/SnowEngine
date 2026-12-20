# SnowEditor Overview

**SnowEditor** is a cross-platform desktop scene and material editor built with **.NET 11.0**, **Avalonia 12.2** (`FluentTheme` Dark, compact density), **Dock.Avalonia**, and **CommunityToolkit.Mvvm**. It drives **SnowEngine** exclusively through the C ABI (`SnowEngine.h`), keeping UI responsiveness isolated from Vulkan rendering.

## High-Level Architecture

```mermaid
flowchart LR
    subgraph UI["Avalonia UI Thread (MVVM + Dock.Avalonia)"]
        Views["Views & ViewModels\n(Outliner, Properties, Assets, Render Settings, Output, Perf)"]
        VP["ViewportControl\n(WriteableBitmap + 3D Grid + Transform Gizmo)"]
        Svc["EditorEngineService\n(Typed DTOs & Dirty Tracking)"]
    end

    subgraph Host["EngineHost (Dedicated Native Render Thread)"]
        Queue["ConcurrentQueue Commands\n(PostCommand / InvokeAsync)"]
        Loop["120 Hz Render Loop\nResize -> Step -> CameraMatrices -> FrameReady"]
        RDoc["RenderDocCapture\n(API 1.1.2 · F12)"]
    end

    subgraph Native["SnowEngine Native Library"]
        CAPI["SnowEngineApi -> SnowEngineNative\n(ClangSharp P/Invoke)"]
        MB["FrameMailbox\n(TryAcquireFrame / ReleaseFrame)"]
    end

    Views --> Svc
    Svc --> Queue
    Queue --> Loop
    Loop --> CAPI
    Loop --> RDoc
    Loop -- "FrameReady (coalesced)" --> VP
    VP -- "IFrameSource / FrameLease" --> MB
```

### Key Components

- **`EngineHost` (`IFrameSource`)**: Spawns a dedicated background thread (`"SnowEngine.RenderThread"`) that owns the native `SnowEngine_Engine*` handle (`Backend = Vulkan`, `FramesInFlight = 2`, validation enabled in Debug builds). All engine calls are marshaled onto this thread via fire-and-forget `PostCommand` or async RPC `InvokeAsync<T>`, ensuring Vulkan thread safety.
- **Coalesced Frame Presentation (`ViewportControl` & `FrameLease`)**: When `EngineHost` fires `FrameReady`, `ViewportControl` coalesces UI repaints onto `Dispatcher.UIThread`, acquires a ref-counted `FrameLease` (`TryAcquireFrame`), copies the `RGBA8` frame into an Avalonia `WriteableBitmap`, immediately releases the lease, and draws the Avalonia-rendered 3D ground grid and transform gizmos on top using `LatestCameraMatrices`.
- **`EditorEngineService`**: High-level managed facade translating native C structs into immutable C# DTOs (`ProjectSummary`, `SceneSummary`, `EntitySnapshot`, `RenderSettingsDto`, `PerformanceStatsDto`, etc.), tracking `IsProjectDirty`, and raising change events to all Dock ViewModels.
- **Native Logging Bridge**: Hooks `SnowEngine_SetLogCallback` into the editor's **Output Log** panel (`[Engine]`, `[Engine][Warning]`, `[Engine][Error]`, `[Engine][Trace]`).
- **Headless Self-Test (`EngineSelfTest`)**: Running `SnowEditor --self-test [--validation]` bypasses Avalonia completely to execute an automated Vulkan + project + asset + frame-readback test suite.

## Usage Guides

- **[Interface & Layout](interface-and-layout.md)** — Window chrome, top menus, toolbar, docking layout, and status indicators.
- **[Projects & Scenes](projects-and-scenes.md)** — Creating, opening, saving, recent projects, and multi-scene management.
- **[Viewport & Camera](viewport-and-camera.md)** — Orbit/pan/zoom navigation, transform gizmos (`Q`/`W`/`E`/`R`), 3D grid, and pause/resume.
- **[Scene & Inspector](scene-and-inspector.md)** — Scene Outliner entity creation, `FloatDragBox` editing, components, and per-slot PBR materials.
- **[Assets & Importing](assets-and-importing.md)** — Project/Engine asset scopes, model importing, and manifest workflows.
- **[Render Settings & Diagnostics](render-settings-and-diagnostics.md)** — Live sky/bloom/CSM/GPU-culling settings, debug views, Performance panel, Output Log, and RenderDoc (`F12`).
