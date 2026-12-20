# Rendering Pipeline

`SnowEngine/src/Graphics/Graphics.h/.cpp` orchestrates an **18-pass RenderGraph** combining GPU-driven meshlet rendering, Reversed-Z HZB occlusion culling, 4-cascade CSM shadows, clustered deferred GGX PBR lighting, hardware ray-queried screen-space Global Illumination, Jimenez mip-chain bloom, and AgX filmic tonemapping.

## End-to-End Frame Data Flow

```mermaid
flowchart TD
    Scene["ECS Scene + TransformPropagation"] --> Extract["Graphics::OnExtract\nGpuScene Entities + LightManager Sync"]
    Extract --> Depth["0. Depth Prepass\n(gpuCull + meshletCuller + shadow.mesh)"]
    Depth --> HZB["1. HZB Build\n(hzbDownsample.comp · Reversed-Z Min)"]
    HZB --> GPass["2. G-Pass\n(gpuCull + HZB + meshletCuller + default.mesh + gBuffers.frag)"]

    GPass --> GI["3–12. Screen-Space RT GI Chain\nReset -> Place Probes (16/8/4) -> Flood Fill\n-> RayQuery Trace -> Project SH -> Filter SH\n-> Light Gather -> Temporal Accumulate"]
    GPass --> Cluster["14. Cluster Light Cull\n(16x9x24 Froxels)"]
    Extract --> Shadows["13. Shadow Mapping\n(4-Cascade CSM · 2048x2048)"]

    GPass --> PBR["15. Pbr (Deferred)\n(GGX Direct + CSM + Clustered Lights + Sky)"]
    Shadows --> PBR
    Cluster --> PBR

    PBR --> Bloom["16. Bloom\n(Jimenez 13-Tap Downsample + 3x3 Tent Upsample)"]
    PBR --> Comp["17. Composite\n(Direct + Bloom + Indirect GI -> Exposure -> AgX -> sRGB)"]
    Bloom --> Comp
    GI --> Comp
    GPass --> Comp
```

## Per-Frame CPU Phases

1. **`OnUpdate`**: Advances sky time and uploads per-frame-in-flight camera UBOs (`VertexCameraData`, `FragmentCameraData` with log-depth froxel parameters, `ClusterCameraData`, `SkySettings`, `TaskCameraData` with 6 frustum planes and backface cone flag) plus `GlobalIllumination::OnUpdate` camera/jitter state.
2. **`OnExtract`**: Syncs `LightManager` world transforms (version-checked against `WorldTransformComponent::Version`), reads back GPU draw statistics from the completed prior use of `frameIndex` (zero stall), and flattens visible scene entities into `GpuScene::Update(frameIndex, entities)`.
3. **`OnRender`**: Updates `RayTracing` BLAS/TLAS (`RecordUpdateInstances` inline refit/rebuild), runs stall-free `SyncFrame(frameIndex)` on `MaterialManager`, `MeshManager`, and `LightManager`, and executes `mRenderGraph.Execute(commandBuffer)`.

## The 18 RenderGraph Passes

| # | Pass | Type | Shaders | Key Outputs & Formats |
| :-: | :--- | :--- | :--- | :--- |
| **0** | `Depth Prepass` | Graphics | `gpuCull.comp`, `meshletCuller.task`, `shadow.mesh` | `DepthPrepass` (`D32_SFLOAT`, Reversed-Z clear `0.0`, `GreaterEqual`) — skipped if GPU or occlusion culling is disabled. |
| **1** | `HZB Build` | Compute | `hzbDownsample.comp` | `Hzb` (`R32_SFLOAT`, half-res full mip chain, conservative **min** reduction). |
| **2** | `G-Pass` | Graphics | `gpuCull.comp`, `meshletCuller.task`, `default.mesh`, `gBuffers.frag` | `GPassColor` (`RGBA8_SRGB`), `GPassNormal` (`RG16F` octahedral), `GPassMotion` (`RG16F`), `GPassDepth` (`D32_SFLOAT`), `GPassMetallicRoughnessAo` (`RGBA8_UNORM`), `GPassEmissive` (`R11G11B10F`). |
| **3** | `Reset Probes` | Compute | Command clear / `FillBuffer` | Resets `ProbeIndirection` (`R32_UINT`), `ProbeErrorMask` (`R8_UINT`), and `ProbesBuffer`. |
| **4–6** | `Place Probes 16 / 8 / 4` | Compute | `gi/placeProbes.comp` | Adaptive 3-level jittered screen-space probe placement (`MaxProbes = 16384`). |
| **7** | `Flood Fill Probes` | Compute | `gi/floodFill.comp` | `ProbeIndirectionDensified` (`R32_UINT`) via plane-error & normal-aware flood fill. |
| **8** | `Ray Trace` | Compute | `gi/rayTrace.comp` | `RayRadianceAtlas` (`RGBA16F`, `1024x1024`: 64 stratified `GL_EXT_ray_query` hemisphere rays/probe + `ray_tracing_position_fetch`). |
| **9** | `Project To SH` | Compute | `gi/projectToSH.comp` | `ProbeSH` (9-band L2 Spherical Harmonics per probe). |
| **10** | `Filter Probe SH` | Compute | `gi/filterProbeSH.comp` | `ProbeSHFiltered` (spatial bilateral SH denoiser across neighboring screen probes). |
| **11** | `Light Gather` | Compute | `gi/evaluateRadiance.comp` | `GatherRadiance` (`RGBA16F`, per-pixel bilateral SH irradiance evaluation). |
| **12** | `Temporal Accumulate` | Compute | `gi/temporalAccumulate.comp` | `TemporalRadiance` (`RGBA16F`) reprojected via `GPassMotion` against ping-pong `HistoryState` (up to `32` samples). |
| **13** | `Shadow Mapping` | Graphics | `gpuCull.comp`, `meshletCuller.task`, `shadow.mesh` | `ShadowMap` (`D16_UNORM`, `2048x2048` × 4 texel-snapped CSM layers, `DepthClamp`, `CullMode::None`). |
| **14** | `Cluster Light Cull` | Compute | `clusterCull.comp` | `16 × 9 × 24 = 3,456` logarithmic-depth froxels (up to 64 point + 64 spot lights/cluster). |
| **15** | `Pbr (Deferred)` | Compute | `pbrDeferred.comp` | `SceneColor` (`RGBA16F`): Cook-Torrance GGX direct lighting, CSM PCF shadows, clustered lights, emissive, procedural sky. |
| **16** | `Bloom` | Compute | `bloomDownsample.comp`, `bloomUpsample.comp` | `Bloom` (`RGBA16F`, up to 10 mips): 13-tap Jimenez threshold downsample + 3×3 tent additive upsample. |
| **17** | `Composite` | Compute | `composite.comp` (`SideEffect=true`) | `Composite` (`RGBA8_UNORM`): combines direct + bloom + indirect GI, exposure, AgX tonemap, sRGB, or debug views. |

## GPU-Driven Culling, Mega-Buffers & Bindless Data

### `GpuScene` & `GpuCulling`
- **`GpuScene`** flattens visible scene nodes into 224-byte `GpuEntity` records (`Model`, `TransposeInverseModel`, `PrevModel`, object-space `Bounds` sphere, `MeshletCount`, `MaterialIndex`, `MeshIndex`) uploaded into per-frame-in-flight dynamic storage buffers.
- **`GpuCulling`** maintains independent culling `View` slots: `kMainView (0)`, `kPrepassView (1)`, and `kFirstCascadeView + 0..3 (2..5)`. Each view dispatches `gpuCull.comp` (frustum + optional Reversed-Z HZB occlusion) to compact surviving `MeshDrawInstance` records and `MeshTasksIndirectCommand` structs alongside an atomic draw counter, feeding `vkCmdDrawMeshTasksIndirectCountEXT`.
- **Two-Level Culling & Exact GPU Telemetry**: `meshletCuller.task` (32 lanes/workgroup) performs per-meshlet sphere frustum and normal-cone backface culling via BDA, compacts surviving meshlets with subgroup intrinsics, and accumulates exact drawn meshlet and vertex counts (`subgroupAdd` + `atomicAdd` into `drawCounts[1..2]`) read back lock-free on the next cycle of that frame slot.
- **CPU Fallback Path**: Disabling GPU culling switches `G-Pass` and `Shadow Mapping` cleanly onto per-frame `DrawBufferSet` host-visible indirect buffers.

### `MeshManager`, `MaterialManager` & `LightManager`
- **`MeshManager`**: Sub-allocates all 6 geometry streams (`Vertices`, `Indices`, `Meshlets`, `MeshletVertices`, `MeshletTriangles`, `MeshletBounds`) into 64 MiB `VirtualBuffer` mega-buffers backed by a 256 MiB device-local pool, publishing per-mesh 64-bit GPU pointers (`MeshBufferAddresses`) synced per frame-in-flight into Set 0 Binding 15. Also exposes raw vertex/index device addresses for `RayTracing` BLAS builds.
- **`MaterialManager`**: Stores 64-byte `GpuMaterial` records in per-frame Set 0 SSBOs (`SyncFrame` bumps `mFrameBufferGenerations` on growth with zero `WaitIdle`) and maintains a global bindless texture array on **Set 1** (`uTextures[]`, up to `16384` textures, deduplicated with refcounting, slot `0` reserved for a 1×1 white fallback).
- **`LightManager`**: Subscribes to EnTT light component signals using $O(1)$ swap-with-last compaction, syncs world transforms via `WorldTransformComponent::Version`, and maintains per-frame SSBOs for directional, point, and spot lights.

## Debug Visualization Modes

`composite.comp` supports 7 runtime visualization modes (`CompositeDebugView`, exposed directly in SnowEditor's Render Settings):

| Value | Mode | Description |
| :-: | :--- | :--- |
| `0` | **Final** | Full direct + bloom + indirect GI with exposure, AgX tonemapping, and sRGB conversion. |
| `1` | **Motion** | Screen-space NDC motion vectors scaled by `MotionScale`. |
| `2` | **Albedo** | Raw G-Buffer base color. |
| `3` | **Normal** | Decoded octahedral world-space normals (`n * 0.5 + 0.5`). |
| `4` | **Metallic / Roughness / AO** | Channel-masked MRAO buffer (`R=AO`, `G=Roughness`, `B=Metallic`). |
| `5` | **Emissive** | G-Buffer HDR emissive target. |
| `6` | **Indirect Light** | Temporally accumulated screen-space GI irradiance (`TemporalRadiance`). |
