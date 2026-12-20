# Core Architecture

`SnowEngine/src/Core/` provides the runtime backbone of the engine: singleton lifecycle orchestration (`Application`), a 6-phase system loop (`ISystem`), a work-stealing DAG scheduler (`JobSystem`), virtual path mounts (`EnginePaths`), thread-safe logging (`Logger`), observer events (`IEvent`), and project serialization (`Project`).

## `Application` Lifecycle & Execution Modes

`Application` (`Application.h/.cpp`) is a process singleton (`Application::Get()`) that owns the `IRenderDevice`, multi-frame `CommandBuffer`, `JobSystem`, built-in `TransformPropagationSystem`, registered `ISystem`s, and the active `Scene`.

### Initialization & Strict Shutdown Order

`Application::Initialize(extent, imageCount, enableValidation)` boots systems in dependency order:

1. Initializes `Logger` (`SnowEngine.log`).
2. Creates the Vulkan `IRenderDevice` and configures `SetFrameCount(imageCount)`.
3. Creates the per-frame `CommandBuffer`, default `JobSystem`, built-in `TransformPropagationSystem`, and an initial empty `Scene`.

`Application::Shutdown()` tears down in strict reverse order so GPU resources never outlive the Vulkan device or singleton managers:

1. Flushes `AssetLoader::WaitAndFlushAsyncLoads()`, `JobSystem::WaitAll()`, and `IRenderDevice::WaitIdle()`.
2. Calls `OnDetach()` and deletes all registered `ISystem` instances in **reverse registration order**.
3. Detaches `TransformPropagationSystem`, releases `CommandBuffer`, scene snapshots, and active `Scene`.
4. Calls `AssetLoader::ClearPools()` followed by `IRenderDevice::FlushAllDeletions()` to drain deferred GPU deletions while singleton GPU managers (`MeshManager`, `MaterialManager`) are still alive.
5. Executes `mShutdownHooks` in **reverse registration order**, tears down `JobSystem`, runs a final `WaitIdle()`, resets `IRenderDevice`, and shuts down `Logger`.

### `EngineMode` (`Edit`, `Play`, `Paused`)

`Application` supports an editor-friendly play-in-editor state machine:

- **`Edit`**: Authoring mode; `FixedUpdate` does not run.
- **`Play`**: `EnterPlayMode()` snapshots `mEditSceneSnapshot`, switches to `Scene::Clone()`, resets the fixed-timestep accumulator, and notifies all systems via `ISystem::OnModeChanged`.
- **`Paused`**: Suspends `Play` simulation without discarding the runtime scene (`PausePlayMode()` / `ResumePlayMode()`).
- Exiting play mode (`ExitPlayMode()`) waits for GPU idle and restores `mEditSceneSnapshot`.

## 6-Phase `ISystem` Loop

Every call to `Application::Step(frameIndex, dt, postRenderRecord, waitBeforeBegin)` drives all registered `ISystem` instances through six deterministic `UpdatePhase` stages inside a single `StepContext` (`DeltaTime`, `FixedDeltaTime`, `InterpolationAlpha`, `FrameIndex`, `Mode`, `ActiveScene`):

```mermaid
flowchart LR
    Wait["WaitForFrame\n+ Cmd Begin"] --> Pre["1. PreUpdate\n(Async asset commits)"]
    Pre --> Fixed["2. FixedUpdate\n(Play mode only · 60 Hz)"]
    Fixed --> Upd["3. Update\n(Camera & UBOs)"]
    Upd --> Post["4. PostUpdate\n(TransformPropagationSystem first)"]
    Post --> Ext["5. Extract\n(GpuScene, Lights, Stats)"]
    Ext --> Ren["6. Render\n(BLAS/TLAS, SyncFrame, RenderGraph)"]
    Ren --> Sub["postRenderRecord\n(Readback) + Submit"]
```

| Phase | Purpose | Engine Hook Highlights |
| :--- | :--- | :--- |
| **1. `PreUpdate`** | Frame setup and background completions | Commits up to `8` completed async asset uploads via `AssetLoader::ProcessCompletedAsyncLoads(8)`. |
| **2. `FixedUpdate`** | Deterministic simulation (`Play` mode only) | Fixed `1/60 s` step with accumulator clamped to `4` steps/frame; computes `InterpolationAlpha`. |
| **3. `Update`** | Variable-rate per-frame logic | `Graphics::OnUpdate` uploads camera, froxel, sky, and GI UBOs. |
| **4. `PostUpdate`** | Post-simulation convergence | Built-in `TransformPropagationSystem::OnPostUpdate` runs **first**, updating `WorldTransformComponent` matrices before user systems inspect them. |
| **5. `Extract`** | Render-world snapshotting | `Graphics::OnExtract` builds `GpuScene` entities, syncs light world transforms, and reads back completed GPU stats. |
| **6. `Render`** | GPU command recording | `Graphics::OnRender` updates RT acceleration structures, syncs per-frame buffers, and executes `RenderGraph`. |

*(A legacy `ILayer` adapter derives from `ISystem` and forwards `OnUpdate(StepContext)` / `OnRender(StepContext)` to simpler `f32 dt` signatures.)*

## `JobSystem` (Work-Stealing DAG Scheduler)

`JobSystem` (`JobSystem.h/.cpp`) is a **thread-pool work-stealing DAG task scheduler** (non-fiber) that defaults to `max(1, hardware_concurrency - 1)` workers so the main/render thread retains a dedicated core.

```mermaid
flowchart TD
    Main["Main / External Thread"] -- "Submit / ParallelFor" --> Inject["Shared Injection Queue\n(FIFO · mutex-guarded)"]
    W0["Worker 0\nChase-Lev Deque (1024)"]
    W1["Worker 1\nChase-Lev Deque (1024)"]
    WN["Worker N\nChase-Lev Deque (1024)"]

    Inject -- "Pop FIFO" --> W0
    Inject -- "Pop FIFO" --> W1
    W0 -- "Push/Pop LIFO (local)" --> W0
    W1 -. "Random-victim Steal FIFO" .-> W0
    WN -. "Random-victim Steal FIFO" .-> W1
```

- **Chase-Lev Deques**: Each worker owns a lock-free bounded 1024-slot ring buffer with cache-line-aligned `mTop` / `mBottom` indices. Owners push/pop LIFO for cache locality; thieves CAS-steal FIFO from random victims. External submissions and overflows route through a shared FIFO injection queue.
- **DAG Dependencies**: Each pooled `JobTask` carries an atomic `OpenPrereqs` counter (initialized to `1` for the submitter's hold) and a `Dependents` list. Tasks enqueue automatically the instant `OpenPrereqs` drops `1 → 0`.
- **Deadlock-Free Work-Helping**: Calling `Wait(JobHandle)` or `WaitAll()` from inside a worker thread actively executes ready tasks until the target completes instead of blocking the worker thread.
- **High-Level Primitives**: `Submit(fn, prereqs)`, `ParallelFor(count, batchSize, fn, prereqs)` (returns a join `JobHandle`), `Wait`, `WaitAll`, and per-worker `GetStats()`.

## `EnginePaths`, `FileUtils`, `Logger` & `IEvent`

- **`EnginePaths`**: Thread-safe virtual mount resolver avoiding process-wide CWD changes:
  - `engine://` → `<EngineAssetsRoot>/` (fallback `SnowEngine/assets/`)
  - `project://` → `<ProjectRoot>/`
  - `cache://` → `<CacheRoot>/` (defaults to `<repoRoot>/.snow/cache` for pipeline & shader caches)
- **`FileUtils`**: Provides `WriteFileAtomic` / `WriteTextFileAtomic` (`<path>.tmp` + flush + `MoveFileExW` / POSIX `rename`) used by all project and asset YAML writes, plus 64-bit FNV-1a `HashFile`.
- **`Logger`**: Mutex-protected static logger (`LOG_TRACE`, `LOG_INFO`, `LOG_WARNING`, `LOG_ERROR` via `std::format`) routing to stdout/stderr, `SnowEngine.log`, and an external callback (`Logger::SetCallback`, invoked **outside** the mutex to prevent re-entrancy deadlocks and used to forward logs to `SnowEditor`'s Output panel).
- **`IEvent<Sender, Args...>`**: Header-only observer event (e.g., `SceneChangedEvent`) that snapshots its subscriber map before invocation so handlers can safely subscribe or unsubscribe mid-dispatch.

## `Project` Persistence & On-Disk Layout

A SnowEngine project stores all scenes, render settings, editor camera states, and entity hierarchies inside a single atomic YAML manifest at `.snow/project.yaml`, while imported assets and material overrides live under `Assets/`:

```text
<ProjectRoot>/
├── .snow/
│   └── project.yaml              # Project name, scenes[], render settings, editorCamera, entities[]
└── Assets/
    ├── Models/
    │   └── <ModelName>/
    │       ├── <ModelName>.model.yaml
    │       ├── Source/           # Copied source mesh + companion files (.bin, .mtl, etc.)
    │       └── Textures/         # Extracted embedded (.png) or copied external textures
    └── Materials/
        ├── <Model>_<Mat>.material.yaml
        └── Instances/
            └── <Name>.instance.yaml
```

During `Project::Load`, the engine pre-scans every scene in `project.yaml`, batches all referenced `.model.yaml` and material override paths into `AssetLoader::PreloadModels` / `PreloadMaterials` (parallelizing Assimp/meshoptimizer/texture decode across `JobSystem`), constructs entities, resolves parent UUIDs, applies per-entity material overrides via shell clones, and runs an immediate `TransformPropagationSystem::Propagate`.
