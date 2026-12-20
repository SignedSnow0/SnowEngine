# C API & Interop

`SnowEngine/include/SnowEngine/SnowEngine.h` defines the **only** exported binary surface of `SnowEngine` (all C++ symbols are hidden). `SnowEngine/src/Api/` implements this C ABI, the headless `FrameMailbox`, and `EditorCamera`, while `tools/interop/` generates C# P/Invoke bindings automatically for **SnowEditor**.

## Public C ABI Design (`SnowEngine.h`)

- **Strict Version Gate**: `SNOWENGINE_API_VERSION = 4u`. `SnowEngine_EngineCreate` validates `config->ApiVersion` and returns `SE_ERROR_UNSUPPORTED` on mismatch.
- **Opaque Handle & Process Singleton**: `SnowEngine_Engine*` hides all C++ state behind an opaque pointer. Creation is serialized by a process-wide mutex/atomic guard enforcing a single live engine instance per process (`SE_ERROR_ALREADY_EXISTS` on duplicate creation).
- **Exception Boundary**: Every post-creation entrypoint runs inside `GuardApi(...) noexcept`, catching C++ exceptions into `SnowEngine_Result` (`SE_ERROR_OUT_OF_MEMORY`, `SE_ERROR_INTERNAL`, etc.) and storing human-readable diagnostics retrieved via `SnowEngine_GetLastError` (which intentionally bypasses `GuardApi` so size queries never clobber the message).
- **Conventions**:
  - **Two-Call Sizing**: Variable-length UTF-8 outputs and entity/material arrays return required sizes when called with `buffer == NULL` (or return `SE_ERROR_BUFFER_TOO_SMALL` with the required byte count).
  - **UTF-8 Boundary Safety**: Fixed-size `char[]` struct fields truncate strictly on UTF-8 codepoint boundaries (never splitting continuation bytes).
  - **Explicit GPU Idle Points**: Destructive or structural mutations (`EngineDestroy`, `SetViewport`, `ProjectCreate`/`Load`/`Close`, `EntityDestroy`, `EntitySetModel`, `AssetReimportModel`) wait for GPU idle internally so hosts never need to manage Vulkan synchronization.

### API Functional Groups

| Area | Representative Entrypoints |
| :--- | :--- |
| **Lifecycle & Frame Loop** | `EngineCreate`, `EngineDestroy`, `SetViewport`, `Step`, `TryAcquireFrame`, `ReleaseFrame`, `SetLogCallback`, `GetLastError` |
| **Projects & Multi-Scene** | `ProjectCreate`, `ProjectLoad`, `ProjectSave`, `ProjectClose`, `ProjectGetInfo`, `SceneGetInfo`, `SceneCreate`, `SceneSetActive`, `SceneRename`, `SceneDelete` |
| **Editor Camera** | `CameraGetState`, `CameraSetState`, `CameraOrbit`, `CameraPan`, `CameraZoom`, `CameraFocus`, `CameraGetMatrices` |
| **Entities & Components** | `SceneGetEntities` *(includes `ParentId` / `SNOWENGINE_INVALID_ENTITY_ID`)*, `EntityCreate`, `EntityDestroy`, `EntityDuplicate`, `EntitySetTag`, `EntitySetVisible`, `EntitySetParent`, `EntityAddComponent`, `EntityRemoveComponent`, `EntityGetTransform`/`SetTransform`, `EntityGetLight`/`SetLight` |
| **Models & Materials** | `EntityGetModelPath`/`SetModel`, `EntityGetMaterialSlots`, `EntitySetMaterialSettings`/`Texture`, `EntityCreateMaterialInstance`, `EntityAssignMaterial`, `MaterialGetManifestInfo`/`SetManifestSettings`/`SetManifestTexture` |
| **Assets & Telemetry** | `AssetImportModel`, `AssetReimportModel`, `GraphicsGetSettings`/`SetSettings`, `GraphicsGetPerformanceStats` |

!!! tip "Deferred Material Persistence (`SnowEngine_WriteFlags`)"
    Passing `SE_WRITE_NONE` updates GPU and in-memory material properties immediately and marks the material dirty; `SnowEngine_ProjectSave` automatically flushes all dirty materials to disk. Passing `SE_WRITE_SAVE_TO_DISK` writes `.material.yaml` / `.instance.yaml` immediately.

## Headless Frame Transport (`FrameMailbox`)

`Api::FrameMailbox` decouples the native Vulkan render thread from the host UI thread using a **triple-buffered CPU mailbox** (`3` `FrameSlot`s: `Free`, `Writing`, `Ready`, `Leased`) paired with a **per-frame-in-flight GPU readback ring** (`mPendingReadbacks`):

```mermaid
sequenceDiagram
    participant Host as Host UI Thread (SnowEditor)
    participant MB as FrameMailbox (3 Slots + Generation)
    participant Render as Engine Render Thread (SnowEngine_Step)
    participant GPU as Vulkan GPU (Composite Image)

    Render->>GPU: WaitForFrame(frameIndex)
    Render->>MB: HarvestCompleted(frameIndex) -> FetchReadback()
    Note over MB: Copies completed RGBA8 pixels into Free/oldest Ready slot (lock released during memcpy)
    Render->>GPU: Execute RenderGraph + RecordReadback(cmd) -> Submit
    Render->>MB: TrackPending(frameIndex) + HarvestAnyReady(other slots)

    Host->>MB: TryAcquireFrame() -> SnowEngine_FrameView (LeaseId)
    Note over MB: Picks highest FrameId Ready slot, frees older Ready slots, marks Leased
    Host->>Host: Copy RGBA8 Data into WriteableBitmap
    Host->>MB: ReleaseFrame(LeaseId) -> slot becomes Free
```

- **Zero-Copy Lease**: `SnowEngine_FrameView::Data` points directly into the leased `FrameSlot`'s tightly packed `SE_PIXEL_FORMAT_RGBA8_UNORM` buffer (`Stride = Width * 4`), guaranteed valid until `SnowEngine_ReleaseFrame(engine, frame.LeaseId)`.
- **Low-Latency Non-Blocking Harvest**: At the end of `SnowEngine_Step`, `HarvestAnyReady` polls other in-flight slots' Vulkan fences non-blockingly on the render thread, shaving up to a full frame off display latency.
- **Resize Generation Guard**: `SetViewport` calls `WaitGpuIdle()` and `FrameMailbox::Invalidate()`, incrementing `mGeneration` and discarding unleased stale frames while allowing any currently `Leased` UI frame to finish safely.

## `EditorCamera` (`src/Api/EditorCamera.h`)

`Api::EditorCamera` implements `SnowEngine::ICamera` as a spherical-orbit camera around a world-space `Target`:

- **Bounds**: `Distance ∈ [0.1, 5000.0]`, `Pitch ∈ [-89°, 89°]`, `Fov ∈ [10°, 120°]`.
- **Reversed-Z Projection**: `glm::perspective(rad(Fov), aspect, far, near)` mapping near → `1.0` and far → `0.0`.
- **Host Mapping**: `Orbit(dx, dy)` (`0.3°/px`), `Pan(dx, dy)` (scales by `0.002 * Distance`), `Zoom(delta)` (exponential `0.88^delta`), and `Focus(target, distance)`.

## C# P/Invoke Generation (`ClangSharp`)

`tools/interop/ClangSharp.rsp` configures the pinned `ClangSharpPInvokeGenerator` `.NET` tool (`.config/dotnet-tools.json`) to parse `SnowEngine/include/SnowEngine/SnowEngine.h` into `SnowEditor/src/Engine/Interop/Generated/SnowEngine.Generated.cs`:

- Remaps C types (`SnowEngine_*`) and `SE_*` enums into idiomatic C# names under `SnowEditor.Engine.Interop.SnowEngineNative` with `[Flags]` on bitmask enums.
- Triggered automatically by MSBuild (`GenerateSnowEngineBindings`) whenever `SnowEngine.h` changes, or manually via `tools/interop/regenerate.ps1` / `tools/interop/regenerate.sh`.
- Wrapped by thin `unsafe` helpers (`SnowEngineApi.cs` / `SnowEngineApi.Helpers.cs`) providing RAII `NativeUtf8` marshaling and automatic two-call buffer retries.
