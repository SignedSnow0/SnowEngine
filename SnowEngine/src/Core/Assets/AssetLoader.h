#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/JobSystem.h"
#include "Core/Types.h"

struct aiNode;
struct aiScene;
struct aiMesh;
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

    /**
     * @brief Loads a model from the specified path.
     *
     * @param path The path to the model file.
     * @return Asset<Model> The loaded model.
     */
    static Asset<Model> LoadModel(const std::string &path);
    /**
     * @brief Reloads a model from the specified manifest path.
     *
     * This is useful for hot-reloading models during development.
     *
     * @param manifestPath The path to the model manifest file.
     * @return Asset<Model> The reloaded model.
     */
    static Asset<Model> ReloadModel(const std::string &manifestPath);

    /**
     * @brief Preloads a list of models from the specified paths.
     *
     * This method loads multiple models in parallel using the JobSystem,
     * allowing for efficient loading of assets. It commits all GPU resources on
     * the main thread and returns strong references to keep the weak AssetPool
     * entries alive until they are bound.
     *
     * @param paths A span of strings representing the paths to the model files.
     */
    static std::vector<Asset<Model>>
    PreloadModels(std::span<const std::string> paths);

    /**
     * @brief Batch-loads material manifests/instances.
     *
     *  This method loads multiple material manifests/instances in parallel
     * across the JobSystem (parallel YAML parse + deduplicated parallel texture
     * decode), then commits them on the main thread. Returns strong references
     * keeping the weak AssetPool entries alive until the caller binds them.
     *
     * @param manifestPaths A span of strings representing the paths to the
     * material manifest files.
     */
    static std::vector<Asset<Material>>
    PreloadMaterials(std::span<const std::string> manifestPaths);

    /**
     * @brief Loads a model asynchronously.
     *
     * Kicks off non-blocking background CPU preparation (Assimp + meshopt +
     * stb_image) on the JobSystem.
     *
     * @param path The path to the model file.
     * @param onComplete An optional callback function that will be called when
     * the model has finished loading. The callback receives the loaded model as
     * an Asset<Model>.
     * @return JobHandle A handle to the asynchronous job.
     */
    static JobHandle
    LoadModelAsync(const std::string &path,
                   std::function<void(Asset<Model>)> onComplete = nullptr);

    /**
     * @brief Loads a texture asynchronously.
     *
     * Kicks off non-blocking background texture decoding (stb_image) on the
     * JobSystem.
     *
     * @param path The path to the texture file.
     * @param srgb A boolean indicating whether the texture should be loaded in
     * sRGB color space.
     * @param onComplete An optional callback function that will be called when
     * the texture has finished loading. The callback receives the loaded
     * texture as an Asset<Texture>.
     * @return JobHandle A handle to the asynchronous job.
     */
    static JobHandle
    LoadTextureAsync(const std::string &path, b8 srgb = false,
                     std::function<void(Asset<Texture>)> onComplete = nullptr);

    /**
     * @brief Processes completed asynchronous loads and commits their GPU
     * resources on the main thread.
     *
     * This method should be called once per frame to ensure that completed
     * asynchronous loads are processed and their GPU resources are committed.
     * It can optionally limit the number of uploads per frame to avoid stalling
     * the main thread.
     *
     * @param maxUploadsPerFrame The maximum number of uploads to process per
     * frame. If set to 0, all completed uploads will be processed.
     * @return u32 The number of uploads processed in this call.
     */
    static u32 ProcessCompletedAsyncLoads(u32 maxUploadsPerFrame = 0);

    /**
     * @brief Waits for all asynchronous loads to complete and flushes their GPU
     * resources on the main thread.
     *
     * This method blocks the main thread until all asynchronous loads have
     * completed and their GPU resources have been committed. It is useful for
     * ensuring that all assets are fully loaded before proceeding, such as
     * during application shutdown or when transitioning to a new scene.
     */
    static void WaitAndFlushAsyncLoads();

    /**
     * @brief Loads a material from the specified manifest path.
     *
     * A material manifest is a YAML file that describes the material properties
     * and references to textures. This method loads the material manifest,
     * creates the corresponding Material asset, and commits its GPU resources
     * on the main thread.
     *
     * @param manifestPath The path to the material manifest file.
     * @return Asset<Material> The loaded material.
     */
    static Asset<Material> LoadMaterial(const std::string &manifestPath);
    /**
     * @brief Loads a texture from the specified path.
     *
     * This method loads the texture from the specified file path, creates the
     * corresponding Texture asset, and commits its GPU resources on the main
     * thread.
     *
     * @param path The path to the texture file.
     * @param srgb Whether the texture is in sRGB space.
     * @return Asset<Texture> The loaded texture.
     */
    static Asset<Texture> LoadTexture(const std::string &path, b8 srgb = false);
    /**
     * @brief Checks if a texture binding is a color texture binding.
     *
     * This method checks if the specified texture binding corresponds to a
     * color texture binding, which is typically used for albedo or diffuse
     * textures in materials.
     *
     * @param binding The name of the texture binding to check.
     * @return b8 True if the binding is a color texture binding, false
     * otherwise.
     */
    static b8 IsColorTextureBinding(const std::string &binding);
    /**
     * @brief Returns the default texture for a given binding.
     *
     * This method returns the default texture asset for the specified texture
     * binding. Default textures are used when a material does not have a
     * specific texture assigned to a binding, ensuring that the material can
     * still be rendered correctly.
     *
     * @param binding The name of the texture binding for which to retrieve the
     * default texture.
     * @return Asset<Texture> The default texture for the specified binding.
     */
    static Asset<Texture> GetDefaultTexture(const std::string &binding);

    /**
     * @brief Loads a shader from the specified path and stage.
     *
     * This method loads the shader from the specified file path and shader
     * stage, creates the corresponding Shader asset, and commits its GPU
     * resources on the main thread. It supports various shader stages, such as
     * vertex, fragment, compute, etc.
     *
     * @param path The path to the shader file.
     * @param stage The shader stage (e.g., vertex, fragment, compute).
     * @return Asset<Shader> The loaded shader.
     */
    static Asset<Shader> LoadShader(const std::string &path, ShaderStage stage);
    /**
     * @brief Loads a graphics pipeline from the specified path.
     *
     * This method loads the graphics pipeline from the specified file path and
     * creates the corresponding Pipeline asset.
     *
     * @param path The path to the pipeline file.
     * @param pipeline The existing pipeline to use as a base, if any.
     * @return Asset<Pipeline> The loaded pipeline.
     */
    static Asset<Pipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<Pipeline> &pipeline = nullptr);
    /**
     * @brief Loads a compute pipeline from the specified path.
     *
     * @param path The path to the compute pipeline file.
     * @param pipeline An existing compute pipeline to use as a base, if any.
     * @return Asset<ComputePipeline> The loaded compute pipeline.
     */
    static Asset<ComputePipeline>
    LoadPipeline(const std::string &path,
                 const std::shared_ptr<ComputePipeline> &pipeline = nullptr);
    /**
     * @brief Gets the default PBR graphics pipeline, creating it on first use.
     *
     * @return Asset<Pipeline> The default PBR pipeline.
     */
    static Asset<Pipeline> GetOrCreateDefaultPbrPipeline();

    /**
     * @brief Duplicates a material asset, creating an independent copy with its
     * own GPU slot.
     *
     * This method creates a new material asset that is a duplicate of the
     * specified source material. The duplicated material has its own GPU slot,
     * allowing for independent editing without affecting other meshes that use
     * the original material.
     *
     * @param source The source material asset to duplicate.
     * @return Asset<Material> The duplicated material asset. Returns an invalid
     * asset if the source is invalid.
     */
    static Asset<Material> DuplicateMaterial(const Asset<Material> &source);

    /**
     * @brief Creates a recursive shallow copy of a model: meshes/materials are
     * shared with the source, but the materials vectors are independent, so
     * per-entity material overrides can be applied without affecting other
     * entities loading the same model file.
     *
     * @param source The source model asset to clone.
     * @return Asset<Model> The cloned model asset.
     */
    static Asset<Model> CloneModelShell(const Asset<Model> &source);

    /**
     * @brief Clears all asset pools.
     */
    static void ClearPools();

private:
    static Asset<Model> LoadManifestModel(const std::string &manifestPath);
    static Asset<Model> LoadLegacyModel(const std::string &path);

    static Asset<Material> CreatePbrMaterial(const std::string &assetKey,
                                             const std::string &name);
    static void SetDefaultTextures(Asset<Material> &materialAsset);
    static void LoadPbrMaterialSettings(Asset<Material> &materialAsset,
                                        const aiMaterial *material);

    static Asset<Material>
    LoadMaterialManifestInternal(const std::filesystem::path &manifestPath);
    static Asset<Material>
    LoadMaterialInstanceInternal(const std::filesystem::path &manifestPath);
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
