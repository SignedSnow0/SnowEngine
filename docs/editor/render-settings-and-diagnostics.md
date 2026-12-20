# Render Settings & Diagnostics

SnowEditor provides live runtime controls for SnowEngine's rendering pipeline alongside real-time performance telemetry, structured logs, and single-key RenderDoc captures.

## Render Settings Panel

Tabbed beside **Properties** in the bottom-left dock, **Render Settings** pushes updates live to `SnowEngine_GraphicsSetSettings`, marks the project dirty, and saves with `.snow/project.yaml`:

- **Sky & Atmosphere**: `Sun Azimuth` (`0..360°`), `Sun Elevation` (`-15..90°`), normalized `Sun Vector` (`X`/`Y`/`Z`), `Sun Intensity`, and `Time`.
- **Post Processing**: `Exposure`, `Bloom Intensity`, `Bloom Threshold`, `Bloom Radius`, and **Debug View**:
  - `Final` — Full lit + bloom + indirect GI AgX composite.
  - `Motion` — Screen-space motion vectors (reveals `Motion Scale`).
  - `Albedo` — Raw G-Buffer base color.
  - `Normal` — Decoded octahedral world normals.
  - `Metallic / Roughness / AO` — Channel-masked MRAO view (reveals toggles for `Ambient Occlusion (R)`, `Metalness (G)`, and `Roughness (B)`).
  - `Emissive` — HDR emissive buffer.
  - `Indirect Light` — Temporally accumulated screen-space GI (`TemporalRadiance`).
- **Shadows (CSM)**: `Split Lambda` (`0..1`) controlling logarithmic vs. linear cascade distribution.
- **GPU-Driven Rendering**:
  - **GPU Culling (Meshlet / Frustum)** — Toggles `gpuCull.comp` + `DrawMeshTasksIndirectCount` vs. the CPU indirect fallback path.
  - **HZB Occlusion Culling** — Toggles the `Depth Prepass` + Reversed-Z `HZB Build` occlusion pass (available when GPU Culling is enabled).

## Performance Panel

Tabbed beside **Output Log** and **Asset Browser** in the bottom-right dock and polled every `250 ms`:

- **Profiler Timings (`ms`)**: `GPU Wait`, `Global Update`, `Global Render`, `Graphics Update`, and `Graphics Render`.
- **GPU Render Statistics**: Shows the active culling mode (`GPU Culling + HZB Occlusion Active`, `GPU Culling Active (HZB Off)`, or `CPU fallback path`) and exact `Drawn / Total` **vertices**, **instances**, and **meshlets** for:
  - **Main View** (`G-Pass`)
  - **Depth Prepass**
  - **Shadows** (aggregated across all 4 CSM cascades)
  - **Total Drawn** aggregate

## Output Log

Retains up to `500` timestamped entries combining both managed `[Editor]` and native C++ `[Engine]` logs:

- Toggleable severity filters with live counters for **Messages**, **Warnings**, and **Errors**.
- Real-time substring **Find** filter matching log text or source category.
- **Clear Output Log** button.

## RenderDoc GPU Frame Capture

Because SnowEngine renders offscreen without a presentation swapchain, SnowEditor integrates directly with the **RenderDoc in-process API (v1.1.2)**:

1. Launch `SnowEditor.exe` from **RenderDoc**.
2. On startup, `Program.Main` detects `renderdoc.dll` (Windows) or `librenderdoc.so` (Linux), switches Avalonia's Windows compositor to software rendering so RenderDoc's hooks stay focused on SnowEngine's Vulkan device, and disables RenderDoc's default hotkeys.
3. Press ++f12++ anywhere in SnowEditor to capture the next Vulkan `SnowEngine_Step` frame cleanly (works even while the engine is paused). Capture status is logged in the **Output Log**.
