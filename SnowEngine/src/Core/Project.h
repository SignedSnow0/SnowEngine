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

struct EditorCameraState {
    vec3 Target{0.0f, 0.0f, 0.0f};
    f32 Distance{8.0f};
    f32 Yaw{45.0f};
    f32 Pitch{25.0f};
    f32 Fov{45.0f};
    f32 Width{1280.0f};
    f32 Height{720.0f};
};

struct SceneRenderConfig {
    SkySettings Sky;
    BloomSettings Bloom;
    CompositeSettings Composite;
    f32 ShadowSplitLambda{0.95f};
    b8 GpuCullingEnabled{true};
    b8 OcclusionCullingEnabled{true};
};

struct ProjectSceneEntry {
    std::string Name{"Main Scene"};
    std::shared_ptr<Scene> ScenePtr;
    SceneRenderConfig RenderConfig;
    EditorCameraState Camera;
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
    static std::unique_ptr<Project> Create(const std::filesystem::path &path,
                                           const std::string &name,
                                           std::string &outError);

    static std::unique_ptr<Project> Load(const std::filesystem::path &path,
                                         std::string &outError);

    b8 Save(const Graphics *graphics, const EditorCameraState &camera,
            std::string &outError);

    const std::string &Name() const { return mName; }
    const std::filesystem::path &RootPath() const { return mRootPath; }
    std::filesystem::path AssetsPath() const { return mRootPath / "Assets"; }
    std::filesystem::path ProjectFilePath() const {
        return mRootPath / ".snow" / "project.yaml";
    }

    u32 SceneCount() const { return static_cast<u32>(mScenes.size()); }
    u32 ActiveSceneIndex() const { return mActiveSceneIndex; }
    const ProjectSceneEntry &SceneAt(u32 index) const { return mScenes[index]; }
    ProjectSceneEntry &SceneAt(u32 index) { return mScenes[index]; }

    std::shared_ptr<Scene> ActiveScene() const {
        if (mScenes.empty() || mActiveSceneIndex >= mScenes.size()) {
            return nullptr;
        }
        return mScenes[mActiveSceneIndex].ScenePtr;
    }

    u32 AddScene(const std::string &name);
    b8 RenameScene(u32 index, const std::string &name);
    b8 DeleteScene(u32 index, Graphics *graphics, EditorCameraState &camera);

    /** Captures live graphics/camera state into the current active scene entry. */
    void CaptureActiveSceneState(const Graphics *graphics,
                                 const EditorCameraState &camera);

    /** Applies the active scene entry's graphics/camera state to the engine. */
    void ApplyActiveSceneState(Graphics *graphics,
                               EditorCameraState &camera) const;

    /** Switches active scene, preserving previous scene settings/camera. */
    b8 SetActiveScene(u32 index, Graphics *graphics, EditorCameraState &camera);

    /** Applies a model's stored per-entity material overrides onto a cloned shell. */
    static void ApplyEntityMaterialOverrides(
        const std::filesystem::path &projectRoot,
        struct ModelComponent &modelComponent);

private:
    Project() = default;

    std::string mName;
    std::filesystem::path mRootPath;
    std::vector<ProjectSceneEntry> mScenes;
    u32 mActiveSceneIndex{0};
};
} // namespace SnowEngine
