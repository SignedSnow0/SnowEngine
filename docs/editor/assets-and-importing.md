# Assets & Importing

The **Asset Browser** (bottom-right, tabbed with **Output Log** and **Performance**) lets you browse project and engine files, import raw 3D models into SnowEngine's manifest format, drag and drop models into the active scene, and open materials for editing.

## Layout & Asset Scopes

- **Toolbar**: Navigate to Parent Folder, **Refresh Assets**, **Import Model into Project...**, clickable path breadcrumb, and a **Project / Engine** scope toggle.
  - Automatically switches to **Project Assets** (`<ProjectRoot>/Assets`) when a project is open, and falls back to **Engine Assets** (`SnowEngine/assets`) when no project is loaded.
- **Two-Pane View**: Left folder tree (up to 4 levels deep with item counts) paired with a searchable file/folder list on the right.

### Recognized Asset Categories

| Category | Extensions |
| :--- | :--- |
| **Model Manifest** | `*.model.yaml` |
| **Material Manifest** | `*.material.yaml` |
| **Material Instance** | `*.instance.yaml` |
| **Texture** | `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp`, `.hdr`, `.ktx`, `.ktx2` |
| **Source Model** | `.glb`, `.gltf`, `.obj`, `.fbx`, `.stl`, `.dae`, `.ply` |
| **Shader** | `.vert`, `.frag`, `.comp`, `.mesh`, `.task`, `.geom`, `.glsl`, `.hlsl`, `.spv` |

## Importing 3D Models

Because SnowEngine loads project entities strictly through `.model.yaml` manifests, raw 3D assets (`.glb`, `.gltf`, `.fbx`, `.obj`, etc.) are imported once into the project:

1. Open an active project, then choose **File → Import Model...**, click the toolbar/Asset Browser **Import** button, or right-click a source model in the Asset Browser and select **Import Source Model into Project**.
2. `SnowEngine_AssetImportModel` copies the source mesh (and any `.gltf`/`.obj`/`.dae` companion files) into `Assets/Models/<Name>/Source/`, extracts textures into `Textures/`, generates `.material.yaml` files under `Assets/Materials/`, and writes `<Name>.model.yaml`.
3. The Asset Browser refreshes automatically so the new `.model.yaml` can be spawned right away.

## Common Asset Actions

- **Drag `*.model.yaml` into Viewport**: Creates a new root entity with that model in the active scene.
- **Drag `*.model.yaml` into Scene Outliner**: Creates a sub-entity with that model parented to the hovered entity (or the currently selected entity when dropped on empty space, or at root when dropped on the scene root).
- **Double-Click a Folder**: Navigates into that directory (asset files do not trigger actions on double-click).
- **Right-Click Context Menu**: **Add Model to Scene**, **Reimport Model**, **Import Source Model into Project**, **Edit Material in Properties**, and **Reveal in Explorer** (Windows).
