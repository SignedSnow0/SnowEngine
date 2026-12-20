# Asset Pipeline

`SnowEngine/src/Core/Assets/` implements an explicit, manifest-driven asset pipeline that cleanly separates **offline import** (`AssetImporter`), **multi-threaded CPU preparation & GPU commit** (`AssetLoader`), and **non-owning weak caching** (`AssetPool<T>`).

```mermaid
flowchart LR
    Src["Raw Source Mesh\n(.glb .gltf .fbx .obj ...)"] --> Imp["AssetImporter\n(Assimp + Copy Companions\n+ Extract Textures)"]
    Imp --> Man["YAML Manifests\n.model.yaml\n.material.yaml / .instance.yaml"]
    Man --> S1["AssetLoader Stage 1 (Worker)\nParse YAML & Assimp Graph\nDeduplicate Meshes & Textures"]
    S1 --> S2["AssetLoader Stage 2 (Parallel)\nmeshoptimizer Meshlets\n+ stb_image Decode"]
    S2 --> S3["AssetLoader Stage 3 (Main Thread)\nGPU Texture Upload, MeshManager,\nMaterialManager & Model Tree"]
    S3 --> Pool["AssetPool&lt;T&gt;\n(Weak Cache)"]
```

## Manifest Formats & Asset Kinds

Every managed asset uses a versioned YAML manifest (`kAssetManifestVersion = 1`) written atomically via `FileUtils::WriteTextFileAtomic`. Paths stored inside manifests are relative to the manifest's own directory, making projects portable across machines.

| Suffix / Type | `AssetKind` | Purpose |
| :--- | :--- | :--- |
| `*.model.yaml` | `ModelManifest` | References the copied source mesh, FNV-1a `source_hash`, `ModelImportSettings` (`Triangulate`, `FlipUVs`, `SmoothNormals`, `Tangents`), and per-`(node, mesh)` material bindings. |
| `*.material.yaml` | `MaterialManifest` | Base PBR parameters (`Color`, `MetallicFactor`, `RoughnessFactor`, `EmissiveColor`, `EmissiveFactor`) and 5 texture bindings (`uAlbedoMap`, `uNormalMap`, `uMetallicRoughnessMap`, `uAmbientOcclusionMap`, `uEmissionMap`). |
| `*.instance.yaml` | `MaterialInstance` | Sparse overrides (`MaterialSettingsOverride` + texture overrides) layered over a `base` `.material.yaml` (or chained `.instance.yaml`, with cycle detection). |
| `.png .jpg .jpeg .tga .bmp .hdr .ktx .dds` | `Texture` | Image sources decoded via `stb_image`. |
| `.glb .gltf .fbx .obj .dae .ply .stl .3ds` | `SourceModel` | Raw 3D formats ingested by `AssetImporter`. |

## Offline Import (`AssetImporter`)

`AssetImporter::ImportModel(sourcePath, projectRoot, options)` converts raw 3D models into project-managed manifests:

1. Copies the source model into `Assets/Models/<Name>/Source/` along with referenced companion files (`.gltf` URI buffers/images, `.obj` `.mtl` and texture maps, `.dae` `<init_from>` references) and computes an FNV-1a `source_hash`.
2. Extracts embedded textures (`*N` decoded via `stb_image` and saved as `.png`) or copies external textures into `Assets/Models/<Name>/Textures/`.
3. Generates base `Assets/Materials/<Model>_<Mat>.material.yaml` files from Assimp PBR properties.
4. Writes `Assets/Models/<Name>/<Name>.model.yaml` mapping every `(node, mesh)` slot to its material manifest.

`AssetImporter::ReimportModel(manifestPath)` re-parses the source mesh while preserving existing material bindings and material instance assignments. `AssetImporter::CreateMaterialInstance(...)` writes sparse per-slot overrides to `Assets/Materials/Instances/<Name>.instance.yaml`.

## Meshlet Optimization (`Mesh::BuildPreparedData`)

Geometry optimization runs completely off the main thread on `JobSystem` workers via **meshoptimizer**:

1. **Index & Vertex Optimization**: `meshopt_optimizeVertexCache` → `meshopt_optimizeOverdraw` (threshold `1.05`) → `meshopt_optimizeVertexFetch`.
2. **Meshlet Partitioning**: `meshopt_buildMeshlets` targeting **`MAX_VERTICES = 64`**, **`MAX_TRIANGLES = 124`**, **`CONE_WEIGHT = 0.25`**.
3. **Bounds & Cone Culling Data**: `meshopt_optimizeMeshlet` and `meshopt_computeMeshletBounds` generate 48-byte `MeshletBound` structs (bounding sphere + normal cone apex/axis/cutoff) for GPU frustum and backface cone culling, plus an enclosing object-space bounding sphere `Bounds`.

## 3-Stage Parallel Loading (`AssetLoader`)

`AssetLoader` separates CPU parsing/decoding from Vulkan resource creation so heavy scenes load without blocking the render thread:

1. **Stage 1 — CPU Graph & Manifest Preparation (Worker)**: Parses `.model.yaml` and Assimp scene nodes, resolves material overrides, and builds deduplicated lists of meshes and textures not already cached in `AssetPool`.
2. **Stage 2 — Parallel Geometry & Texture Decode (Workers)**: Fans out `Mesh::BuildPreparedData` and `stbi_load` (RGBA8 + mip count; sRGB applied only to `uAlbedoMap` and `uEmissionMap`) across `JobSystem::ParallelFor`, then releases `Assimp::Importer` immediately on the worker thread.
3. **Stage 3 — Main-Thread GPU Commit**: Uploads textures (falling back to 1×1 magenta on decode failure or 32×32 solid PBR defaults per slot), registers meshes in `MeshManager`, binds materials to the default mesh-shader PBR pipeline (`meshletCuller.task` + `default.mesh` + `gBuffers.frag`), and constructs the `Model` node tree.

### Batch, Async, Hot-Reload & Shell Cloning

- **`PreloadModels` / `PreloadMaterials`**: Deduplicates meshes and textures across an entire project load before spawning entities.
- **`LoadModelAsync` / `LoadTextureAsync`**: Executes Stages 1–2 on `JobSystem` and drains Stage 3 incrementally via `ProcessCompletedAsyncLoads(8)` in `Application::Step` (`PreUpdate`).
- **`ReloadModel`**: Rebuilds into a temporary pool and swaps meshes, materials, and children in-place on the existing `Asset<Model>` for live reimporting.
- **`CloneModelShell`**: Creates a lightweight shallow clone (`mIsShell = true`) sharing mesh/material assets while owning an independent `mMaterials` slot array for per-entity material overrides.

## Non-Owning Weak Caching (`AssetPool<T>`)

`Asset<T>` wraps a hashed key ID (`u64`) and a strong `std::shared_ptr<T>`. `AssetPool<T>` maps canonical string keys to **`std::weak_ptr<T>`** under a mutex:

- **Ownership Invariant**: Pools never keep unused GPU resources alive. Strong ownership belongs strictly to `Scene` (`ModelComponent`), `Model` nodes, `Material` texture bindings, or preload scopes. When the last `Asset<T>` drops, the resource destructs (enqueueing deferred GPU cleanup) and expired pool entries prune lazily.
- **Cache Invalidation by Key**: Mesh keys embed the manifest's `source_hash` (`<manifest>#mesh:<sourceHash>:<nodePath>|<slot>`), ensuring reimported geometry automatically invalidates stale cached meshes.
