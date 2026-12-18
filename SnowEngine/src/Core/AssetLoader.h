#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <assimp/material.h>

#include "Assets/ModelManifest.h"
#include "Core/AssetPool.hpp"
#include "Core/JobSystem.h"
#include "Core/Types.h"

class aiNode;
struct aiScene;
class aiMesh;
struct aiMaterial;

namespace SnowEngine {
class Mesh;
class Material;
class Model;
class Shader;
class Texture;
class Pipeline;
class ComputePipeline;
enum class ShaderStage;

/**
 *@brief The AssetLoader is a collection of static methods used to import assets
 * that are expensive.
 *
 * Models are loaded through model manifests that point at the actual source
 * mesh. Materials are independent manifests (or instance manifests) resolved
 * from the model manifest. Raw model paths are still accepted for legacy
 * projects.
 *
 * CPU-heavy work (Assimp scene import, YAML manifest parsing, meshoptimizer
 * meshlet clustering, and stb_image texture decoding) is parallelized across
 * Application's JobSystem, while GPU resource creation and AssetPool commits
 * execute safely on the main thread.
 */
class AssetLoader {
public:
    AssetLoader() = delete;

    static Asset<Model> LoadModel(const std::string &path);
    /** Rebuilds an already-loaded manifest model in place so entity references
     *  stay valid. Returns the existing asset, or loads it when not cached. */
    static Asset<Model> ReloadModel(const std::string &manifestPath);

    /** Batch-loads a set of model manifests/paths in parallel across the
     *  JobSystem (parallel Assimp import, deduplicated parallel texture
     *  decoding, and parallel meshlet optimization), then commits all GPU
     *  resources on the main thread. Returns strong references keeping the
     *  weak AssetPool entries alive until the caller binds them. */
    static std::vector<Asset<Model>>
    PreloadModels(std::span<const std::string> paths);

    /** Batch-loads material manifests/instances in parallel across the
     *  JobSystem (parallel YAML parse + deduplicated parallel texture decode),
     *  then commits them on the main thread. Returns strong references keeping
     *  the weak AssetPool entries alive until the caller binds them. */
    static std::vector<Asset<Material>>
    PreloadMaterials(std::span<const std::string> manifestPaths);

    /** Kicks off non-blocking background CPU preparation (Assimp + meshopt +
     *  stb_image) on the JobSystem. GPU upload and @p onComplete execute on
     *  the main thread during ProcessCompletedAsyncLoads(). */
    static JobHandle LoadModelAsync(
        const std::string &path,
        std::function<void(Asset<Model>)> onComplete = nullptr);

    /** Kicks off non-blocking background texture decoding (stb_image) on the
     *  JobSystem. GPU upload and @p onComplete execute on the main thread
     *  during ProcessCompletedAsyncLoads(). */
    static JobHandle LoadTextureAsync(
        const std::string &path, b8 srgb = false,
        std::function<void(Asset<Texture>)> onComplete = nullptr);

    /** Commits completed background async loads to the GPU on the main thread
     *  and invokes their completion callbacks. Pass 0 to drain all ready
     *  items, or a positive budget to limit GPU uploads per frame. */
    static u32 ProcessCompletedAsyncLoads(u32 maxUploadsPerFrame = 0);

    /** Blocks (with work-helping) until every queued async CPU job completes
     *  and commits all resulting GPU resources on the main thread. */
    static void WaitAndFlushAsyncLoads();

    /** Loads a material manifest (.material.yaml) or material instance
     *  (.instance.yaml). */
    static Asset<Material> LoadMaterial(const std::string &manifestPath);
    static Asset<Texture> LoadTexture(const std::string &path,
                                      b8 srgb = false);
    /** Returns true when @p binding represents an sRGB color texture (albedo /
     *  emissive) rather than linear data (normal / roughness / metallic / AO). */
    static b8 IsColorTextureBinding(const std::string &binding);
    /** Shared 32x32 fallback texture for a PBR binding. */
    static Asset<Texture> GetDefaultTexture(const std::string &binding);

    static Asset<Shader> LoadShader(const std::string &path, ShaderStage stage);
    static Asset<Pipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<Pipeline> &pipeline = nullptr);
    static Asset<ComputePipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<ComputePipeline> &pipeline = nullptr);
    static Asset<Pipeline> GetOrCreateDefaultPbrPipeline();

    // Creates an independent copy of a material with its own GPU slot, so
    // editing it does not affect other meshes using the source material.
    // Returns an invalid asset if the source is invalid.
    static Asset<Material> DuplicateMaterial(const Asset<Material> &source);

    // Creates a recursive shallow copy of a model: meshes/materials are
    // shared with the source, but the materials vectors are independent, so
    // per-entity material overrides can be applied without affecting other
    // entities loading the same model file.
    static Asset<Model> CloneModelShell(const Asset<Model> &source);

    /** Releases all weak-reference entries from the static asset pools. */
    static void ClearPools();

private:
    static Asset<Model> LoadManifestModel(const std::string &manifestPath);
    static Asset<Model> LoadLegacyModel(const std::string &path);

    static Asset<Material> CreatePbrMaterial(const std::string &assetKey,
                                             const std::string &name);
    static void SetDefaultTextures(Asset<Material> &materialAsset);
    static void LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                        const aiMaterial *material);

    static Asset<Material> LoadMaterialManifestInternal(
        const std::filesystem::path &manifestPath);
    static Asset<Material> LoadMaterialInstanceInternal(
        const std::filesystem::path &manifestPath);
    static Asset<Texture> LoadTextureInternal(const std::filesystem::path &path,
                                              b8 srgb = false);
    static std::string CanonicalKey(const std::filesystem::path &path);
    static std::string CanonicalKey(const std::string &path);

    static AssetPool<Texture> sTexturePool;
    static AssetPool<Material> sMaterialPool;
    static AssetPool<Mesh> sMeshPool;
    static AssetPool<Shader> sShaderPool;
    static AssetPool<Model> sModelPool;
    static AssetPool<Pipeline> sGraphicsPipelinePool;
    static AssetPool<ComputePipeline> sComputePipelinePool;
};
} // namespace SnowEngine
