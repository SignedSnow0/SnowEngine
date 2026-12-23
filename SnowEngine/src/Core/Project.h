#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Graphics.h"
#include "Graphics/Postprocessing.h"

namespace SnowEngine {
class Scene;

/**
 * @brief Serializable state of the editor camera (orbit target, distance,
 * rotation, field of view, and viewport size).
 */
struct EditorCameraState {
    vec3 Target{0.0f, 0.0f, 0.0f}; ///< Point the camera orbits around.
    f32 Distance{8.0f};            ///< Distance from the target.
    f32 Yaw{45.0f};                ///< Horizontal rotation in degrees.
    f32 Pitch{25.0f};              ///< Vertical rotation in degrees.
    f32 Fov{45.0f};                ///< Vertical field of view in degrees.
    f32 Width{1280.0f};            ///< Viewport width in pixels.
    f32 Height{720.0f};            ///< Viewport height in pixels.
};

/**
 * @brief Per-scene rendering configuration (sky, bloom, composite, shadows,
 * and culling settings).
 */
struct SceneRenderConfig {
    SkySettings Sky;                  ///< Sky rendering settings.
    BloomSettings Bloom;              ///< Bloom post-processing settings.
    CompositeSettings Composite;      ///< Final composite settings.
    AutoExposureSettings AutoExposure; ///< Auto-exposure settings.
    f32 ShadowSplitLambda{0.95f};     ///< CSM split distribution lambda.
    b8 GpuCullingEnabled{true};       ///< Enables GPU frustum culling.
    b8 OcclusionCullingEnabled{true}; ///< Enables occlusion culling.
};

/**
 * @brief A scene entry stored in a project, bundling the scene with its
 * render configuration and editor camera state.
 */
struct ProjectSceneEntry {
    std::string Name{"Main Scene"};  ///< Display name of the scene.
    std::shared_ptr<Scene> ScenePtr; ///< The scene instance.
    SceneRenderConfig RenderConfig;  ///< Render settings for the scene.
    EditorCameraState Camera;        ///< Saved editor camera state.
};

/**
 * @brief Manifest-based SnowEngine project container and YAML serializer.
 *
 * Manages a project directory (<root>/.snow/project.yaml + <root>/Assets/),
 * one or more scenes, per-scene render settings, editor camera state, and
 * entity/component serialization using the manifest asset pipeline.
 */
class Project {
public:
    /**
     * @brief Creates a new project on disk at the given path.
     *
     * @param path The root directory of the project.
     * @param name The display name of the project.
     * @param outError Populated with an error description on failure.
     * @return std::unique_ptr<Project> The created project, or nullptr on
     * failure.
     */
    static std::unique_ptr<Project> Create(const std::filesystem::path &path,
                                           const std::string &name,
                                           std::string &outError);

    /**
     * @brief Loads an existing project from disk.
     *
     * @param path The root directory of the project.
     * @param outError Populated with an error description on failure.
     * @return std::unique_ptr<Project> The loaded project, or nullptr on
     * failure.
     */
    static std::unique_ptr<Project> Load(const std::filesystem::path &path,
                                         std::string &outError);

    /**
     * @brief Saves the project, its scenes, and current settings to disk.
     *
     * @param graphics The graphics subsystem used to gather render state.
     * @param camera The current editor camera state to persist.
     * @param outError Populated with an error description on failure.
     * @return b8 True if the project was saved successfully.
     */
    b8 Save(const Graphics *graphics, const EditorCameraState &camera,
            std::string &outError);

    /**
     * @brief Gets the project display name.
     *
     * @return const std::string& The project name.
     */
    const std::string &Name() const { return mName; }
    /**
     * @brief Gets the project root directory.
     *
     * @return const std::filesystem::path& The project root path.
     */
    const std::filesystem::path &RootPath() const { return mRootPath; }
    /**
     * @brief Gets the path to the project's Assets directory.
     *
     * @return std::filesystem::path The assets directory path.
     */
    std::filesystem::path AssetsPath() const { return mRootPath / "Assets"; }
    /**
     * @brief Gets the path to the project manifest file.
     *
     * @return std::filesystem::path The project.yaml file path.
     */
    std::filesystem::path ProjectFilePath() const {
        return mRootPath / ".snow" / "project.yaml";
    }

    /**
     * @brief Gets the number of scenes in the project.
     *
     * @return u32 The scene count.
     */
    u32 SceneCount() const { return static_cast<u32>(mScenes.size()); }
    /**
     * @brief Gets the index of the currently active scene.
     *
     * @return u32 The active scene index.
     */
    u32 ActiveSceneIndex() const { return mActiveSceneIndex; }
    /**
     * @brief Gets a scene entry by index (const).
     *
     * @param index The scene index.
     * @return const ProjectSceneEntry& The scene entry.
     */
    const ProjectSceneEntry &SceneAt(u32 index) const { return mScenes[index]; }
    /**
     * @brief Gets a scene entry by index (mutable).
     *
     * @param index The scene index.
     * @return ProjectSceneEntry& The scene entry.
     */
    ProjectSceneEntry &SceneAt(u32 index) { return mScenes[index]; }

    /**
     * @brief Gets the scene instance of the currently active scene.
     *
     * @return std::shared_ptr<Scene> The active scene, or nullptr if none
     * exists.
     */
    std::shared_ptr<Scene> ActiveScene() const {
        if (mScenes.empty() || mActiveSceneIndex >= mScenes.size()) {
            return nullptr;
        }
        return mScenes[mActiveSceneIndex].ScenePtr;
    }

    /**
     * @brief Adds a new empty scene to the project.
     *
     * @param name The display name of the new scene.
     * @return u32 The index of the newly added scene.
     */
    u32 AddScene(const std::string &name);
    /**
     * @brief Renames a scene in the project.
     *
     * @param index The index of the scene to rename.
     * @param name The new display name.
     * @return b8 True if the scene was renamed successfully.
     */
    b8 RenameScene(u32 index, const std::string &name);
    /**
     * @brief Deletes a scene from the project.
     *
     * @param index The index of the scene to delete.
     * @param graphics The graphics subsystem used to release scene resources.
     * @param camera The editor camera state, updated if the active scene
     * changes.
     * @return b8 True if the scene was deleted successfully.
     */
    b8 DeleteScene(u32 index, Graphics *graphics, EditorCameraState &camera);

    /**
     * Captures live graphics/camera state into the current active scene entry.
     */
    void CaptureActiveSceneState(const Graphics *graphics,
                                 const EditorCameraState &camera);

    /** Applies the active scene entry's graphics/camera state to the engine. */
    void ApplyActiveSceneState(Graphics *graphics,
                               EditorCameraState &camera) const;

    /** Switches active scene, preserving previous scene settings/camera. */
    b8 SetActiveScene(u32 index, Graphics *graphics, EditorCameraState &camera);

    /** Applies a model's stored per-entity material overrides onto a cloned
     * shell. */
    static void
    ApplyEntityMaterialOverrides(const std::filesystem::path &projectRoot,
                                 struct ModelComponent &modelComponent);

private:
    Project() = default;

    std::string mName;
    std::filesystem::path mRootPath;
    std::vector<ProjectSceneEntry> mScenes;
    u32 mActiveSceneIndex{0};
};
} // namespace SnowEngine
