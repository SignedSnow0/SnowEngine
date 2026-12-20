# Scene & Inspector

Entity management and component/material authoring are split between the **Scene Outliner** (top-left) and **Properties** inspector (right).

## Scene Outliner

The **Scene Outliner** displays the active scene root (with entity count badge) and all entities in the scene:

- **Search & Filter**: Filter entities in real time by name or type (`DirectionalLight`, `PointLight`, `SpotLight`, `Model`, `Entity`, `Empty`).
- **Visibility Toggle**: Click the eye icon on any entity row to hide or show it in `GpuScene` immediately.
- **Create Entities**: Use the `+` toolbar button, **Scene** menu, or right-click context menu to spawn:
  - **Empty Entity** (`Tag` + `Transform`)
  - **Model Entity...** (picks a `*.model.yaml` manifest)
  - **Directional Light**, **Point Light**, or **Spot Light**
- **Context Menu Actions**: Add components (`Transform`, `Model...`, lights), **Duplicate Entity**, or **Delete Entity**.

## Properties (Inspector)

The **Properties** panel operates in two modes: inspecting the selected **Scene Entity**, or inspecting a **Standalone Material Asset** (`.material.yaml` / `.instance.yaml`) opened by double-clicking it in the **Asset Browser**.

### `FloatDragBox` Numeric Scrubbing

Numeric fields (vectors, colors, light intensities, roughness/metallic) use SnowEditor's `FloatDragBox` control:

- **Direct Entry**: Click the value, type a number, and press ++enter++ (or click away) to commit, or ++escape++ to revert.
- **Drag Scrubbing**: Left-click and drag horizontally on the colored axis handle (`X`/`Y`/`Z` or `R`/`G`/`B`):
  - Hold ++shift++ for `0.1×` fine precision.
  - Hold ++ctrl++ for `5.0×` coarse speed.

### Component Sections

Use the top search bar to filter component sections, click `×` on a section header to remove a component, or click **`+ Add Component`** at the bottom to attach missing components:

- **Identity**: Editable entity **Name**, visibility checkbox, read-only `#EntityId`, and Delete Entity button.
- **Transform**: `Position`, Euler `Rotation` (degrees), `Scale`, and a `Reset` button (`0,0,0` / `0,0,0` / `1,1,1`).
- **Model & Materials**:
  - Displays the assigned `.model.yaml` manifest with **Change Model...** and **Reimport** buttons.
  - Expandable **Materials (N)** list (auto-expands for `<= 4` slots; large models initially display 20 slots with a *Show all* button and lazy-load 48 px texture thumbnails when expanded).
  - Each slot displays its name, node path, albedo swatch, and **`Shared`** vs. **`Instance`** badge, with buttons to **Save** directly to disk, **Create Instance** (generates an `.instance.yaml` override on a cloned model shell), or **Assign...** another `.material.yaml` / `.instance.yaml`.
  - Live PBR controls: `Albedo` RGB, `Metallic`, `Roughness`, `Emissive` RGB, `Emissive Str`, plus 5 texture pickers (`uAlbedoMap`, `uNormalMap`, `uMetallicRoughnessMap`, `uAmbientOcclusionMap`, `uEmissionMap`) with individual clear (`×`) buttons.
- **Directional Light**: `Color` RGB and `Intensity` *(direction is driven by the entity's Transform Rotation)*.
- **Point Light**: `Color` RGB, `Intensity`, `Radius`, and `Falloff` *(position follows Transform)*.
- **Spot Light**: `Color` RGB, `Intensity`, `Radius`, `Falloff`, `Inner °`, and `Outer °` *(position and direction follow Transform)*.
