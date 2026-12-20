# Interface & Layout

SnowEditor uses a borderless dark window (`1600×960`, minimum `900×540`) with an integrated 32 px title bar, a compact action toolbar, a dockable **Dock.Avalonia** workspace, and a 24 px bottom status bar.

## Default Workspace Layout

All panels can be rearranged, tabbed, or floated into separate windows (`CanFloat = true`, `CanClose = false`). Use **View → Reset Layout** (or the toolbar Reset Layout icon) to restore the default layout:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│ Title Bar: [Logo] [File | Scene | Engine | View]         <Project*>     │
│ Toolbar:   [Save][Import][Refresh] | [Play/Pause] | [Reset]     [Scene] │
├─────────────────────┬───────────────────────────────────────────────────┤
│   Scene Outliner    │                                                   │
│       (36%)         │                     Viewport                      │
│                     │                      (66%)                        │
├─────────────────────┤                                                   │
│     Properties      │                                                   │
│    (Inspector)      ├───────────────────────────────────────────────────┤
│         +           │  Output Log  |  Performance  |  Asset Browser     │
│  Render Settings    │                      (34%)                        │
│       (64%)         │                      (73%)                        │
│       (27%)         │                                                   │
├─────────────────────┴───────────────────────────────────────────────────┤
│ Status Bar: <Engine Status>           [Selected] [WxH] [FPS] [Vulkan]   │
└─────────────────────────────────────────────────────────────────────────┘
```

## Top Menu Bar & Global Shortcuts

| Menu | Key Actions | Shortcut |
| :--- | :--- | :--- |
| **File** | New Project, Open Project, Open Recent, Save Project, Close Project, Import Model, Refresh Assets, Exit | ++ctrl+n++ / ++ctrl+o++ / ++ctrl+s++ |
| **Scene** | New Scene, Delete Active Scene, Create Empty Entity, Create Model Entity, Create Directional / Point / Spot Light | — |
| **Engine** | Pause / Resume Rendering, Focus Selected / Reset Camera | ++f++ *(in Viewport)* |
| **View** | Reset Layout, Toggle 3D Grid | — |
| **Global Diagnostics** | Capture next Vulkan frame in RenderDoc *(when launched via RenderDoc)* | ++f12++ |

## Secondary Toolbar & Status Indicators

- **Toolbar (Left → Right)**: Save Project, Import Model, Refresh Assets, Play/Pause Engine toggle, Reset Dock Layout, active **Scene** selector + `+` New Scene button (when a project is open), and current Viewport Resolution (`W × H`).
- **Status Bar (Left → Right)**: Current engine status message on the left; currently selected entity name, viewport resolution, smoothed FPS / frame time (`ms`), and active backend (`Vulkan x64`) on the right.
