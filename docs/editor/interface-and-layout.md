# Interface & Layout

SnowEditor uses a borderless dark window (`1600×960`, minimum `900×540`) with an integrated 32 px title bar, a compact action toolbar, a dockable **Dock.Avalonia** workspace, and a 24 px bottom status bar.

## Default Workspace Layout

All panels can be rearranged, tabbed, or floated into separate windows (`CanFloat = true`, `CanClose = false`). Use **View → Reset Layout** (or the toolbar Reset Layout icon) to restore the default layout:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│ Title Bar: [Logo] [File | Scene | Engine | View]   <Project*>   [State] │
│ Toolbar:   [Save][Import][Refresh] | [Play/Pause] | [HUD][Reset] [Scene]│
├───────────────┬─────────────────────────────────────────┬───────────────┤
│ Scene Outliner│                                         │  Properties   │
│    (56%)      │                Viewport                 │  (Inspector)  │
│               │                 (76%)                   │      +        │
├───────────────┤                                         │Render Settings│
│ Asset Browser ├─────────────────────────────────────────┤    (24%)      │
│    (44%)      │      Output Log  |  Performance (24%)   │               │
│    (20%)      │                 (56%)                   │               │
├───────────────┴─────────────────────────────────────────┴───────────────┤
│ Status Bar: <Engine Status>    [State] [Selected] [WxH] [FPS] [Vulkan]  │
└─────────────────────────────────────────────────────────────────────────┘
```

## Top Menu Bar & Global Shortcuts

| Menu | Key Actions | Shortcut |
| :--- | :--- | :--- |
| **File** | New Project, Open Project, Open Recent, Save Project, Close Project, Import Model, Refresh Assets, Exit | ++ctrl+n++ / ++ctrl+o++ / ++ctrl+s++ |
| **Scene** | New Scene, Delete Active Scene, Create Empty Entity, Create Model Entity, Create Directional / Point / Spot Light | — |
| **Engine** | Pause / Resume Rendering, Focus Selected / Reset Camera | ++f++ *(in Viewport)* |
| **View** | Reset Layout, Toggle Stats Overlay, Toggle 3D Grid | — |
| **Global Diagnostics** | Capture next Vulkan frame in RenderDoc *(when launched via RenderDoc)* | ++f12++ |

## Secondary Toolbar & Status Indicators

- **Toolbar (Left → Right)**: Save Project, Import Model, Refresh Assets, Play/Pause Engine toggle, Viewport Telemetry Overlay toggle, Reset Dock Layout, active **Scene** selector + `+` New Scene button (when a project is open), and current Viewport Resolution (`W × H`).
- **Connection / Engine State Pill** (Title Bar & Status Bar):
  - **Green (`Connected`)** — Native Vulkan render thread is stepping normally.
  - **Yellow (`Paused`)** — Simulation is paused (`dt = 0`); renders on-demand frames whenever camera, transform, or settings change.
  - **Red (`Faulted`)** — Engine encountered an error (details appear in the Viewport error banner and **Output Log**).
  - **Blue (`Starting` / Idle)** — Engine initialization in progress.
- **Status Bar (Right)**: Active connection badge, currently selected entity name, viewport resolution, smoothed FPS / frame time (`ms`), and active backend (`Vulkan x64`).
