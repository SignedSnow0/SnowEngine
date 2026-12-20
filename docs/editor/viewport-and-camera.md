# Viewport & Camera

The **Viewport** panel displays the live RGBA8 image streamed from SnowEngine's `FrameMailbox`, overlaid with an optional Avalonia-rendered 3D ground grid and interactive transform gizmos. Viewport resizing is DPI-aware (`Bounds × RenderScaling`) and updates SnowEngine's offscreen targets automatically. You can also drag and drop `*.model.yaml` assets from the **Asset Browser** directly onto the Viewport to spawn a new root entity in the active scene.

## Camera Navigation

SnowEditor uses a **Blender-style spherical-orbit camera** (`EditorCamera`) with convenient `Alt` and right-mouse alternatives:

| Action | Controls |
| :--- | :--- |
| **Orbit** | Middle-Mouse Drag, Right-Mouse Drag, or ++alt++ + Left-Mouse Drag |
| **Pan** | ++shift++ + Middle-Mouse Drag, ++alt++ + Middle-Mouse Drag, ++shift++ + Right-Mouse Drag, or ++alt+shift++ + Left-Mouse Drag |
| **Zoom** | Mouse Wheel or ++ctrl++ + Middle-Mouse Vertical Drag |
| **Focus Selected / Reset Camera** | ++f++ *(with Viewport focused)*, top-right target button, or **Engine → Focus Selected / Reset Camera** |

- Pressing ++f++ with a transformed entity selected focuses the camera on its position (auto-scaled to entity size). With nothing selected, it resets to the default overview (`Target = (0,0,0)`, `Distance = 8`, `Yaw = 45°`, `Pitch = 25°`, `Fov = 45°`).

!!! note "Entity Selection"
    Entities are currently selected in the **Scene Outliner** rather than by clicking in the 3D viewport. Plain Left-Mouse Drag inside the viewport is reserved for interacting with the active transform gizmo.

## Transform Gizmos & Viewport Shortcuts

When an entity with a `Transform` component is selected, use the top-left floating toolbar or single-key shortcuts (while the Viewport is focused):

| Shortcut | Mode | Interaction |
| :---: | :--- | :--- |
| ++q++ | **Select** | Hides the transform gizmo. |
| ++w++ | **Translate** *(default)* | Drag X/Y/Z axis arrows or XY/XZ/YZ plane quads with Left-Mouse. |
| ++e++ | **Rotate** | Drag X/Y/Z rotation rings with Left-Mouse. |
| ++r++ | **Scale** | Drag X/Y/Z axis handles or the center white square (uniform scale) with Left-Mouse. |
| ++delete++ | **Delete Entity** | Deletes the currently selected entity from the active scene. |

Gizmos scale automatically with camera distance, highlight hovered handles in yellow, and sync transforms live to both SnowEngine and the **Properties** panel.

## Ground Grid, Overlays & Pause Mode

- **3D Ground Grid**: Off by default; toggle via the top-left grid button or **View → Toggle 3D Grid**. Renders a `60 × 60` world-unit grid on `Y = 0` that recenters around the camera in 10-unit steps, with minor (`1u`), major (`5u`), and world-origin X (red) / Z (blue) axes.
- **Top-Right Viewport HUD**: Displays current resolution (`W × H`), Focus/Reset camera button, and Pause/Resume button.
- **Smart Pause Mode**: Pausing stops simulation stepping (`dt = 0`) and idles the GPU loop to save power, while automatically rendering on-demand frames whenever you orbit the camera, drag a gizmo, edit properties, resize the viewport, or trigger a RenderDoc capture.
