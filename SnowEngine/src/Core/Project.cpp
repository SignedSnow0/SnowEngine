#include "Core/Project.h"

#include <algorithm>
#include <cmath>
#include <system_error>

#include <yaml-cpp/yaml.h>

#include "Assets/AssetManifest.h"
#include "Core/Application.h"
#include "Core/Assets/AssetLoader.h"
#include "Core/Components.h"
#include "Core/EnginePaths.h"
#include "Core/FileUtils.h"
#include "Core/Logger.h"
#include "Core/Scene.h"
#include "Core/TransformPropagationSystem.h"
#include "Graphics/Material.h"
#include "Graphics/Model.h"

namespace SnowEngine {
namespace {
void EmitVec3(YAML::Emitter &out, const vec3 &v) {
    out << YAML::Flow << YAML::BeginSeq << v.x << v.y << v.z << YAML::EndSeq;
}

void EmitIVec3(YAML::Emitter &out, const ivec3 &v) {
    out << YAML::Flow << YAML::BeginSeq << v.x << v.y << v.z << YAML::EndSeq;
}

b8 ReadVec3(const YAML::Node &node, vec3 &outValue) {
    if (!node || !node.IsSequence() || node.size() != 3) {
        return false;
    }
    outValue.x = node[0].as<f32>();
    outValue.y = node[1].as<f32>();
    outValue.z = node[2].as<f32>();
    return true;
}

b8 ReadIVec3(const YAML::Node &node, ivec3 &outValue) {
    if (!node || !node.IsSequence() || node.size() != 3) {
        return false;
    }
    outValue.x = node[0].as<i32>();
    outValue.y = node[1].as<i32>();
    outValue.z = node[2].as<i32>();
    return true;
}

std::string ToProjectRelativePosix(const std::filesystem::path &projectRoot,
                                   const std::filesystem::path &targetPath) {
    if (targetPath.empty()) {
        return {};
    }
    const std::filesystem::path resolvedTarget =
        targetPath.is_absolute()
            ? targetPath.lexically_normal()
            : (projectRoot / targetPath).lexically_normal();
    std::error_code ec;
    std::filesystem::path rel =
        std::filesystem::relative(resolvedTarget, projectRoot, ec);
    if (ec || rel.empty()) {
        return targetPath.generic_string();
    }
    return rel.generic_string();
}

std::filesystem::path
ResolveProjectPath(const std::filesystem::path &projectRoot,
                   const std::string &storedPath) {
    std::filesystem::path p(storedPath);
    if (p.is_absolute()) {
        return p.lexically_normal();
    }
    return (projectRoot / p).lexically_normal();
}

void ReadRenderConfig(const YAML::Node &settingsNode,
                      SceneRenderConfig &config) {
    if (!settingsNode || !settingsNode.IsMap()) {
        return;
    }

    if (const YAML::Node sky = settingsNode["sky"]; sky && sky.IsMap()) {
        ReadVec3(sky["sunPosition"], config.Sky.SunPosition);
        if (sky["sunIntensity"]) {
            config.Sky.SunIntensity = sky["sunIntensity"].as<f32>();
        }
        if (sky["time"]) {
            config.Sky.Time = sky["time"].as<f32>();
        }
    }

    if (const YAML::Node comp = settingsNode["composite"];
        comp && comp.IsMap()) {
        if (comp["exposure"]) {
            config.Composite.Exposure = comp["exposure"].as<f32>();
        }
        if (comp["bloomIntensity"]) {
            config.Composite.BloomIntensity = comp["bloomIntensity"].as<f32>();
        }
        if (comp["debugView"]) {
            config.Composite.DebugView = comp["debugView"].as<i32>();
        }
        if (comp["motionScale"]) {
            config.Composite.MotionScale = comp["motionScale"].as<f32>();
        }
        if (comp["showAoMetalnessRoughness"]) {
            ReadIVec3(comp["showAoMetalnessRoughness"],
                      config.Composite.ShowAOMetalnessRoughness);
        }
        if (comp["autoExposure"]) {
            config.AutoExposure.Enabled = comp["autoExposure"].as<b8>();
            config.Composite.AutoExposureEnabled =
                config.AutoExposure.Enabled ? 1u : 0u;
        }
        if (comp["exposureCompensationEV"]) {
            config.AutoExposure.ExposureCompensationEV =
                comp["exposureCompensationEV"].as<f32>();
        }
        if (comp["autoExposureSpeedUp"]) {
            config.AutoExposure.SpeedUp = comp["autoExposureSpeedUp"].as<f32>();
        }
        if (comp["autoExposureSpeedDown"]) {
            config.AutoExposure.SpeedDown =
                comp["autoExposureSpeedDown"].as<f32>();
        }
    }

    if (const YAML::Node bloom = settingsNode["bloom"];
        bloom && bloom.IsMap()) {
        if (bloom["radius"]) {
            config.Bloom.Radius = bloom["radius"].as<f32>();
        }
        if (bloom["threshold"]) {
            config.Bloom.Threshold = bloom["threshold"].as<f32>();
        }
    }

    if (const YAML::Node shadows = settingsNode["shadows"];
        shadows && shadows.IsMap()) {
        if (shadows["splitLambda"]) {
            config.ShadowSplitLambda = shadows["splitLambda"].as<f32>();
        }
    }

    if (const YAML::Node rendering = settingsNode["rendering"];
        rendering && rendering.IsMap()) {
        if (rendering["gpuCulling"]) {
            config.GpuCullingEnabled = rendering["gpuCulling"].as<b8>();
        }
        if (rendering["occlusionCulling"]) {
            config.OcclusionCullingEnabled =
                rendering["occlusionCulling"].as<b8>();
        }
    }
}

void EmitRenderConfig(YAML::Emitter &out, const SceneRenderConfig &config) {
    out << YAML::Key << "settings" << YAML::Value << YAML::BeginMap;

    out << YAML::Key << "sky" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "sunPosition" << YAML::Value;
    EmitVec3(out, config.Sky.SunPosition);
    out << YAML::Key << "sunIntensity" << YAML::Value
        << config.Sky.SunIntensity;
    out << YAML::Key << "time" << YAML::Value << config.Sky.Time;
    out << YAML::EndMap;

    out << YAML::Key << "composite" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "exposure" << YAML::Value << config.Composite.Exposure;
    out << YAML::Key << "bloomIntensity" << YAML::Value
        << config.Composite.BloomIntensity;
    out << YAML::Key << "debugView" << YAML::Value
        << config.Composite.DebugView;
    out << YAML::Key << "motionScale" << YAML::Value
        << config.Composite.MotionScale;
    out << YAML::Key << "showAoMetalnessRoughness" << YAML::Value;
    EmitIVec3(out, config.Composite.ShowAOMetalnessRoughness);
    out << YAML::Key << "autoExposure" << YAML::Value
        << config.AutoExposure.Enabled;
    out << YAML::Key << "exposureCompensationEV" << YAML::Value
        << config.AutoExposure.ExposureCompensationEV;
    out << YAML::Key << "autoExposureSpeedUp" << YAML::Value
        << config.AutoExposure.SpeedUp;
    out << YAML::Key << "autoExposureSpeedDown" << YAML::Value
        << config.AutoExposure.SpeedDown;
    out << YAML::EndMap;

    out << YAML::Key << "bloom" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "radius" << YAML::Value << config.Bloom.Radius;
    out << YAML::Key << "threshold" << YAML::Value << config.Bloom.Threshold;
    out << YAML::EndMap;

    out << YAML::Key << "shadows" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "splitLambda" << YAML::Value
        << config.ShadowSplitLambda;
    out << YAML::EndMap;

    out << YAML::Key << "rendering" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "gpuCulling" << YAML::Value << config.GpuCullingEnabled;
    out << YAML::Key << "occlusionCulling" << YAML::Value
        << config.OcclusionCullingEnabled;
    out << YAML::EndMap;

    out << YAML::EndMap;
}

void ReadEditorCamera(const YAML::Node &camNode, EditorCameraState &camera) {
    if (!camNode || !camNode.IsMap()) {
        return;
    }

    ReadVec3(camNode["target"], camera.Target);
    if (camNode["distance"]) {
        camera.Distance = std::max(0.1f, camNode["distance"].as<f32>());
    }
    if (camNode["yaw"]) {
        camera.Yaw = camNode["yaw"].as<f32>();
    }
    if (camNode["pitch"]) {
        camera.Pitch = std::clamp(camNode["pitch"].as<f32>(), -89.0f, 89.0f);
    }
    if (camNode["fov"]) {
        camera.Fov = std::clamp(camNode["fov"].as<f32>(), 10.0f, 120.0f);
    }
    if (camNode["width"]) {
        camera.Width = std::max(1.0f, camNode["width"].as<f32>());
    }
    if (camNode["height"]) {
        camera.Height = std::max(1.0f, camNode["height"].as<f32>());
    }
}

void EmitEditorCamera(YAML::Emitter &out, const EditorCameraState &camera) {
    out << YAML::Key << "editorCamera" << YAML::Value << YAML::BeginMap;
    out << YAML::Key << "target" << YAML::Value;
    EmitVec3(out, camera.Target);
    out << YAML::Key << "distance" << YAML::Value << camera.Distance;
    out << YAML::Key << "yaw" << YAML::Value << camera.Yaw;
    out << YAML::Key << "pitch" << YAML::Value << camera.Pitch;
    out << YAML::Key << "fov" << YAML::Value << camera.Fov;
    out << YAML::Key << "width" << YAML::Value << camera.Width;
    out << YAML::Key << "height" << YAML::Value << camera.Height;
    out << YAML::EndMap;
}
} // namespace

void Project::ApplyEntityMaterialOverrides(
    const std::filesystem::path &projectRoot, ModelComponent &modelComponent) {
    if (!modelComponent.Model.IsValid() ||
        modelComponent.MaterialOverrides.empty()) {
        return;
    }

    if (!modelComponent.Model->IsShell()) {
        Asset<Model> shell = AssetLoader::CloneModelShell(modelComponent.Model);
        if (!shell.IsValid()) {
            return;
        }
        modelComponent.Model = shell;
    }

    for (const ModelMaterialOverride &ov : modelComponent.MaterialOverrides) {
        Asset<Model> node =
            ModelVisitor::FindNode(modelComponent.Model, ov.Node);
        if (!node.IsValid()) {
            LOG_WARNING("Material override node '{}' not found in model '{}'",
                        ov.Node, modelComponent.Path);
            continue;
        }
        if (ov.Slot >= node->Materials().size()) {
            LOG_WARNING("Material override slot {} out of range on node '{}'",
                        ov.Slot, ov.Node);
            continue;
        }

        const std::filesystem::path matPath =
            ResolveProjectPath(projectRoot, ov.Material);
        Asset<Material> material = AssetLoader::LoadMaterial(matPath.string());
        if (!material.IsValid()) {
            LOG_WARNING("Could not load material override '{}'",
                        matPath.string());
            continue;
        }

        node->Materials()[ov.Slot] = material;
    }
}

std::unique_ptr<Project> Project::Create(const std::filesystem::path &path,
                                         const std::string &name,
                                         std::string &outError) {
    outError.clear();
    if (path.empty()) {
        outError = "Project path cannot be empty.";
        return nullptr;
    }

    std::error_code ec;
    const std::filesystem::path root = std::filesystem::absolute(path, ec);
    if (ec) {
        outError = "Invalid project path: " + ec.message();
        return nullptr;
    }

    std::filesystem::create_directories(root / ".snow", ec);
    if (ec) {
        outError = "Failed to create .snow directory: " + ec.message();
        return nullptr;
    }
    std::filesystem::create_directories(root / "Assets" / "Models", ec);
    std::filesystem::create_directories(root / "Assets" / "Materials", ec);

    std::unique_ptr<Project> project(new Project());
    project->mRootPath = root;
    project->mName = name.empty() ? root.filename().string() : name;
    if (project->mName.empty()) {
        project->mName = "SnowProject";
    }

    ProjectSceneEntry initialScene;
    initialScene.Name = "Main Scene";
    initialScene.ScenePtr = std::make_shared<Scene>();
    project->mScenes.push_back(std::move(initialScene));
    project->mActiveSceneIndex = 0;

    if (!project->Save(nullptr, project->mScenes[0].Camera, outError)) {
        return nullptr;
    }

    EnginePaths::SetProjectRoot(project->mRootPath);
    LOG_INFO("Created SnowEngine project '{}' at {}", project->mName,
             project->mRootPath.string());
    return project;
}

std::unique_ptr<Project> Project::Load(const std::filesystem::path &path,
                                       std::string &outError) {
    outError.clear();
    if (path.empty()) {
        outError = "Project path cannot be empty.";
        return nullptr;
    }

    std::error_code ec;
    std::filesystem::path root = std::filesystem::absolute(path, ec);
    if (ec) {
        outError = "Invalid project path: " + ec.message();
        return nullptr;
    }

    // Allow passing either the project directory or the .snow/project.yaml
    // file.
    if (std::filesystem::is_regular_file(root, ec) &&
        root.filename() == "project.yaml" &&
        root.parent_path().filename() == ".snow") {
        root = root.parent_path().parent_path();
    }

    const std::filesystem::path projectFile = root / ".snow" / "project.yaml";
    if (!std::filesystem::exists(projectFile, ec)) {
        outError = "Project file not found: " + projectFile.string();
        return nullptr;
    }

    YAML::Node config;
    try {
        config = YAML::LoadFile(projectFile.string());
    } catch (const std::exception &ex) {
        outError = std::string("Failed to parse project.yaml: ") + ex.what();
        return nullptr;
    }

    std::unique_ptr<Project> project(new Project());
    project->mRootPath = root;
    project->mName = config["name"].as<std::string>(root.filename().string());

    const YAML::Node scenesNode = config["scenes"];
    if (scenesNode && scenesNode.IsSequence() && scenesNode.size() > 0) {
        // Pre-scan all scenes to collect every model manifest and material
        // override path so Assimp parsing, meshoptimizer meshlet clustering,
        // and stb_image decoding fan out in parallel across the JobSystem.
        std::vector<std::string> modelPathsToPreload;
        std::vector<std::string> overrideMaterialsToPreload;
        for (const auto &sceneNode : scenesNode) {
            const YAML::Node entitiesNode = sceneNode["entities"];
            if (!entitiesNode || !entitiesNode.IsSequence()) {
                continue;
            }
            for (const auto &entityNode : entitiesNode) {
                if (!entityNode.IsMap()) {
                    continue;
                }
                const YAML::Node modelNode = entityNode["model"];
                if (!modelNode || !modelNode.IsMap() ||
                    !modelNode["manifest"]) {
                    continue;
                }
                const std::string manifestRel =
                    modelNode["manifest"].as<std::string>("");
                if (!manifestRel.empty()) {
                    modelPathsToPreload.push_back(
                        ResolveProjectPath(root, manifestRel).string());
                }
                const YAML::Node overrides = modelNode["overrides"];
                if (overrides && overrides.IsSequence()) {
                    for (const auto &ovNode : overrides) {
                        if (!ovNode.IsMap()) {
                            continue;
                        }
                        const std::string matRel =
                            ovNode["material"].as<std::string>("");
                        if (!matRel.empty()) {
                            overrideMaterialsToPreload.push_back(
                                ResolveProjectPath(root, matRel).string());
                        }
                    }
                }
            }
        }
        const std::vector<Asset<Model>> preloadedModels =
            AssetLoader::PreloadModels(modelPathsToPreload);
        const std::vector<Asset<Material>> preloadedMaterials =
            AssetLoader::PreloadMaterials(overrideMaterialsToPreload);
        (void)preloadedModels;
        (void)preloadedMaterials;

        u32 sceneIdx = 0;
        b8 foundActive = false;

        for (const auto &sceneNode : scenesNode) {
            ProjectSceneEntry entry;
            entry.Name = sceneNode["name"].as<std::string>(
                sceneIdx == 0 ? "Main Scene"
                              : ("Scene " + std::to_string(sceneIdx + 1)));
            entry.ScenePtr = std::make_shared<Scene>();

            ReadRenderConfig(sceneNode["settings"], entry.RenderConfig);
            ReadEditorCamera(sceneNode["editorCamera"], entry.Camera);

            if (const YAML::Node entitiesNode = sceneNode["entities"];
                entitiesNode && entitiesNode.IsSequence()) {
                std::vector<std::pair<Entity, u64>> pendingParents;
                for (const auto &entityNode : entitiesNode) {
                    if (!entityNode.IsMap()) {
                        continue;
                    }

                    const u64 uuid = entityNode["uuid"].as<u64>(0);
                    Entity entity = entry.ScenePtr->CreateEntityWithUUID(uuid);
                    if (const u64 parentUuid = entityNode["parent"].as<u64>(0);
                        parentUuid != 0) {
                        pendingParents.emplace_back(entity, parentUuid);
                    }

                    TagComponent &tag = entity.AddComponent<TagComponent>();
                    tag.Tag = entityNode["tag"].as<std::string>("Entity");
                    tag.Visible = entityNode["visible"].as<b8>(true);

                    if (const YAML::Node tf = entityNode["transform"];
                        tf && tf.IsMap()) {
                        auto &transform =
                            entity.AddComponent<TransformComponent>();
                        ReadVec3(tf["position"], transform.Position);
                        vec3 eulerDeg(0.0f);
                        if (ReadVec3(tf["rotation"], eulerDeg)) {
                            transform.SetEulerDegrees(eulerDeg);
                        }
                        if (const YAML::Node rq = tf["rotationQuat"];
                            rq && rq.IsSequence() && rq.size() >= 4) {
                            quat q(rq[0].as<f32>(1.0f), rq[1].as<f32>(0.0f),
                                   rq[2].as<f32>(0.0f), rq[3].as<f32>(0.0f));
                            if (glm::length(q) > 1e-6f) {
                                transform.Rotation = glm::normalize(q);
                            }
                        }
                        ReadVec3(tf["scale"], transform.Scale);
                    }

                    if (const YAML::Node modelNode = entityNode["model"];
                        modelNode && modelNode.IsMap()) {
                        if (modelNode["manifest"]) {
                            const std::string manifestRel =
                                modelNode["manifest"].as<std::string>("");
                            const std::filesystem::path absManifest =
                                ResolveProjectPath(root, manifestRel);
                            Asset<Model> model =
                                AssetLoader::LoadModel(absManifest.string());
                            auto &comp = entity.AddComponent<ModelComponent>(
                                model, absManifest.string());

                            if (const YAML::Node overrides =
                                    modelNode["overrides"];
                                overrides && overrides.IsSequence()) {
                                for (const auto &ovNode : overrides) {
                                    if (!ovNode.IsMap()) {
                                        continue;
                                    }
                                    ModelMaterialOverride ov;
                                    ov.Node =
                                        ovNode["node"].as<std::string>("");
                                    ov.Slot = ovNode["slot"].as<u32>(0);
                                    ov.Material =
                                        ovNode["material"].as<std::string>("");
                                    if (!ov.Node.empty() &&
                                        !ov.Material.empty()) {
                                        comp.MaterialOverrides.push_back(
                                            std::move(ov));
                                    }
                                }
                                ApplyEntityMaterialOverrides(root, comp);
                            }
                        } else {
                            LOG_WARNING(
                                "Skipping legacy non-manifest model on entity "
                                "'{}' (only manifest-based models are "
                                "supported).",
                                tag.Tag);
                        }
                    }

                    if (const YAML::Node dl = entityNode["directionalLight"];
                        dl && dl.IsMap()) {
                        auto &comp =
                            entity.AddComponent<DirectionalLightComponent>();
                        ReadVec3(dl["direction"], comp.Light.Direction);
                        ReadVec3(dl["color"], comp.Light.Color);
                        if (dl["intensity"]) {
                            comp.Light.Intensity = dl["intensity"].as<f32>();
                        }
                    }

                    if (const YAML::Node pl = entityNode["pointLight"];
                        pl && pl.IsMap()) {
                        auto &comp = entity.AddComponent<PointLightComponent>();
                        ReadVec3(pl["position"], comp.Light.Position);
                        ReadVec3(pl["color"], comp.Light.Color);
                        if (pl["radius"]) {
                            comp.Light.Radius = pl["radius"].as<f32>();
                        }
                        if (pl["intensity"]) {
                            comp.Light.Intensity = pl["intensity"].as<f32>();
                        }
                        if (pl["falloff"]) {
                            comp.Light.Falloff = pl["falloff"].as<f32>();
                        }
                    }

                    if (const YAML::Node sl = entityNode["spotLight"];
                        sl && sl.IsMap()) {
                        auto &comp = entity.AddComponent<SpotLightComponent>();
                        ReadVec3(sl["position"], comp.Light.Position);
                        ReadVec3(sl["direction"], comp.Light.Direction);
                        ReadVec3(sl["color"], comp.Light.Color);
                        if (sl["innerCutoff"]) {
                            comp.Light.InnerCutoff =
                                sl["innerCutoff"].as<f32>();
                        }
                        if (sl["outerCutoff"]) {
                            comp.Light.OuterCutoff =
                                sl["outerCutoff"].as<f32>();
                        }
                        if (sl["intensity"]) {
                            comp.Light.Intensity = sl["intensity"].as<f32>();
                        }
                        if (sl["radius"]) {
                            comp.Light.Radius = sl["radius"].as<f32>();
                        }
                        if (sl["falloff"]) {
                            comp.Light.Falloff = sl["falloff"].as<f32>();
                        }
                    }
                }

                for (const auto &[childEntity, parentUuid] : pendingParents) {
                    const Entity parentEntity =
                        entry.ScenePtr->FindEntityByUUID(parentUuid);
                    if (parentEntity.IsValid()) {
                        entry.ScenePtr->SetParent(childEntity, parentEntity);
                    }
                }
                TransformPropagationSystem::Propagate(*entry.ScenePtr);
            }

            if (sceneNode["active"] && sceneNode["active"].as<b8>(false) &&
                !foundActive) {
                project->mActiveSceneIndex = sceneIdx;
                foundActive = true;
            }

            project->mScenes.push_back(std::move(entry));
            ++sceneIdx;
        }
    }

    if (project->mScenes.empty()) {
        ProjectSceneEntry fallback;
        fallback.Name = "Main Scene";
        fallback.ScenePtr = std::make_shared<Scene>();
        project->mScenes.push_back(std::move(fallback));
        project->mActiveSceneIndex = 0;
    }

    EnginePaths::SetProjectRoot(project->mRootPath);
    LOG_INFO("Loaded SnowEngine project '{}' ({} scene(s)) from {}",
             project->mName, project->mScenes.size(),
             project->mRootPath.string());
    return project;
}

void Project::CaptureActiveSceneState(const Graphics *graphics,
                                      const EditorCameraState &camera) {
    if (mScenes.empty() || mActiveSceneIndex >= mScenes.size()) {
        return;
    }

    ProjectSceneEntry &active = mScenes[mActiveSceneIndex];
    active.Camera = camera;

    if (graphics) {
        active.RenderConfig.Sky = graphics->GetSkySettings();
        active.RenderConfig.Bloom = graphics->GetBloomSettings();
        active.RenderConfig.Composite = graphics->GetCompositeSettings();
        active.RenderConfig.AutoExposure = graphics->GetAutoExposureSettings();
        active.RenderConfig.GpuCullingEnabled = graphics->IsGpuCullingEnabled();
        active.RenderConfig.OcclusionCullingEnabled =
            graphics->IsOcclusionCullingEnabled();
        if (auto *nonConstGraphics = const_cast<Graphics *>(graphics);
            nonConstGraphics && nonConstGraphics->GetShadowMapping()) {
            active.RenderConfig.ShadowSplitLambda =
                nonConstGraphics->GetShadowMapping()->GetSplitLambda();
        }
    }
}

void Project::ApplyActiveSceneState(Graphics *graphics,
                                    EditorCameraState &camera) const {
    if (mScenes.empty() || mActiveSceneIndex >= mScenes.size()) {
        return;
    }

    const ProjectSceneEntry &active = mScenes[mActiveSceneIndex];
    camera = active.Camera;

    if (graphics) {
        graphics->SetSkySettings(active.RenderConfig.Sky);
        graphics->SetBloomSettings(active.RenderConfig.Bloom);
        graphics->SetCompositeSettings(active.RenderConfig.Composite);
        graphics->SetAutoExposureSettings(active.RenderConfig.AutoExposure);
        graphics->SetGpuCullingEnabled(active.RenderConfig.GpuCullingEnabled);
        graphics->SetOcclusionCullingEnabled(
            active.RenderConfig.OcclusionCullingEnabled);
        if (graphics->GetShadowMapping()) {
            graphics->GetShadowMapping()->SetSplitLambda(
                active.RenderConfig.ShadowSplitLambda);
        }
    }
}

b8 Project::Save(const Graphics *graphics, const EditorCameraState &camera,
                 std::string &outError) {
    outError.clear();
    CaptureActiveSceneState(graphics, camera);

    std::error_code ec;
    std::filesystem::create_directories(mRootPath / ".snow", ec);

    YAML::Emitter out;
    out << YAML::BeginMap;
    out << YAML::Key << "name" << YAML::Value << mName;
    out << YAML::Key << "scenes" << YAML::Value << YAML::BeginSeq;

    for (u32 idx = 0; idx < mScenes.size(); ++idx) {
        const ProjectSceneEntry &entry = mScenes[idx];
        out << YAML::BeginMap;
        out << YAML::Key << "name" << YAML::Value << entry.Name;
        out << YAML::Key << "active" << YAML::Value
            << (idx == mActiveSceneIndex);

        EmitRenderConfig(out, entry.RenderConfig);
        EmitEditorCamera(out, entry.Camera);

        out << YAML::Key << "entities" << YAML::Value << YAML::BeginSeq;
        if (entry.ScenePtr) {
            entry.ScenePtr->ForEach<TagComponent>([&](Entity entity,
                                                      TagComponent &tag) {
                out << YAML::BeginMap;
                if (entity.HasComponent<UUIDComponent>()) {
                    out << YAML::Key << "uuid" << YAML::Value
                        << entity.GetComponent<UUIDComponent>().Id;
                }
                if (entity.HasComponent<RelationshipComponent>()) {
                    const auto &parent =
                        entity.GetComponent<RelationshipComponent>().Parent;
                    if (parent && parent->IsValid() &&
                        parent->HasComponent<UUIDComponent>()) {
                        out << YAML::Key << "parent" << YAML::Value
                            << parent->GetComponent<UUIDComponent>().Id;
                    }
                }
                out << YAML::Key << "tag" << YAML::Value << tag.Tag;
                if (!tag.Visible) {
                    out << YAML::Key << "visible" << YAML::Value << false;
                }

                if (entity.HasComponent<TransformComponent>()) {
                    const auto &tf = entity.GetComponent<TransformComponent>();
                    out << YAML::Key << "transform" << YAML::Value
                        << YAML::BeginMap;
                    out << YAML::Key << "position" << YAML::Value;
                    EmitVec3(out, tf.Position);
                    out << YAML::Key << "rotation" << YAML::Value;
                    EmitVec3(out, tf.GetEulerDegrees());
                    out << YAML::Key << "scale" << YAML::Value;
                    EmitVec3(out, tf.Scale);
                    out << YAML::EndMap;
                }

                if (entity.HasComponent<ModelComponent>()) {
                    const auto &mc = entity.GetComponent<ModelComponent>();
                    if (!mc.Path.empty()) {
                        out << YAML::Key << "model" << YAML::Value
                            << YAML::BeginMap;
                        out << YAML::Key << "manifest" << YAML::Value
                            << ToProjectRelativePosix(mRootPath, mc.Path);

                        if (!mc.MaterialOverrides.empty()) {
                            out << YAML::Key << "overrides" << YAML::Value
                                << YAML::BeginSeq;
                            for (const auto &ov : mc.MaterialOverrides) {
                                out << YAML::BeginMap;
                                out << YAML::Key << "node" << YAML::Value
                                    << ov.Node;
                                out << YAML::Key << "slot" << YAML::Value
                                    << ov.Slot;
                                out << YAML::Key << "material" << YAML::Value
                                    << ToProjectRelativePosix(mRootPath,
                                                              ov.Material);
                                out << YAML::EndMap;
                            }
                            out << YAML::EndSeq;
                        }
                        out << YAML::EndMap;
                    }
                }

                if (entity.HasComponent<DirectionalLightComponent>()) {
                    const auto &dl =
                        entity.GetComponent<DirectionalLightComponent>();
                    out << YAML::Key << "directionalLight" << YAML::Value
                        << YAML::BeginMap;
                    out << YAML::Key << "direction" << YAML::Value;
                    EmitVec3(out, dl.Light.Direction);
                    out << YAML::Key << "color" << YAML::Value;
                    EmitVec3(out, dl.Light.Color);
                    out << YAML::Key << "intensity" << YAML::Value
                        << dl.Light.Intensity;
                    out << YAML::EndMap;
                }

                if (entity.HasComponent<PointLightComponent>()) {
                    const auto &pl = entity.GetComponent<PointLightComponent>();
                    out << YAML::Key << "pointLight" << YAML::Value
                        << YAML::BeginMap;
                    out << YAML::Key << "position" << YAML::Value;
                    EmitVec3(out, pl.Light.Position);
                    out << YAML::Key << "color" << YAML::Value;
                    EmitVec3(out, pl.Light.Color);
                    out << YAML::Key << "radius" << YAML::Value
                        << pl.Light.Radius;
                    out << YAML::Key << "intensity" << YAML::Value
                        << pl.Light.Intensity;
                    out << YAML::Key << "falloff" << YAML::Value
                        << pl.Light.Falloff;
                    out << YAML::EndMap;
                }

                if (entity.HasComponent<SpotLightComponent>()) {
                    const auto &sl = entity.GetComponent<SpotLightComponent>();
                    out << YAML::Key << "spotLight" << YAML::Value
                        << YAML::BeginMap;
                    out << YAML::Key << "position" << YAML::Value;
                    EmitVec3(out, sl.Light.Position);
                    out << YAML::Key << "direction" << YAML::Value;
                    EmitVec3(out, sl.Light.Direction);
                    out << YAML::Key << "color" << YAML::Value;
                    EmitVec3(out, sl.Light.Color);
                    out << YAML::Key << "innerCutoff" << YAML::Value
                        << sl.Light.InnerCutoff;
                    out << YAML::Key << "outerCutoff" << YAML::Value
                        << sl.Light.OuterCutoff;
                    out << YAML::Key << "intensity" << YAML::Value
                        << sl.Light.Intensity;
                    out << YAML::Key << "radius" << YAML::Value
                        << sl.Light.Radius;
                    out << YAML::Key << "falloff" << YAML::Value
                        << sl.Light.Falloff;
                    out << YAML::EndMap;
                }

                out << YAML::EndMap;
            });
        }
        out << YAML::EndSeq;
        out << YAML::EndMap;
    }

    out << YAML::EndSeq;
    out << YAML::EndMap;

    if (!out.good()) {
        outError = "Failed to serialize project YAML.";
        return false;
    }

    if (!WriteTextFileAtomic(ProjectFilePath(), out.c_str())) {
        outError =
            "Failed to write project file: " + ProjectFilePath().string();
        return false;
    }

    LOG_INFO("Saved project '{}' to {}", mName, ProjectFilePath().string());
    return true;
}

u32 Project::AddScene(const std::string &name) {
    ProjectSceneEntry entry;
    entry.Name =
        name.empty() ? ("Scene " + std::to_string(mScenes.size() + 1)) : name;
    entry.ScenePtr = std::make_shared<Scene>();
    mScenes.push_back(std::move(entry));
    return static_cast<u32>(mScenes.size() - 1);
}

b8 Project::RenameScene(u32 index, const std::string &name) {
    if (index >= mScenes.size() || name.empty()) {
        return false;
    }
    mScenes[index].Name = name;
    return true;
}

b8 Project::SetActiveScene(u32 index, Graphics *graphics,
                           EditorCameraState &camera) {
    if (index >= mScenes.size()) {
        return false;
    }
    if (index == mActiveSceneIndex && Application::Get() &&
        Application::Get()->GetActiveScene() == mScenes[index].ScenePtr) {
        return true;
    }

    CaptureActiveSceneState(graphics, camera);
    mActiveSceneIndex = index;

    if (Application::Get()) {
        Application::Get()->WaitGpuIdle();
        Application::Get()->SetActiveScene(mScenes[mActiveSceneIndex].ScenePtr);
    }

    ApplyActiveSceneState(graphics, camera);
    return true;
}

b8 Project::DeleteScene(u32 index, Graphics *graphics,
                        EditorCameraState &camera) {
    if (mScenes.size() <= 1 || index >= mScenes.size()) {
        return false;
    }

    const b8 deletingActive = (index == mActiveSceneIndex);
    if (!deletingActive) {
        CaptureActiveSceneState(graphics, camera);
    } else if (Application::Get()) {
        // Wait for in-flight GPU work before destroying the active scene's
        // meshes, materials, and textures.
        Application::Get()->WaitGpuIdle();
    }

    mScenes.erase(mScenes.begin() + static_cast<std::ptrdiff_t>(index));

    if (deletingActive) {
        mActiveSceneIndex =
            std::min(index, static_cast<u32>(mScenes.size() - 1));
        if (Application::Get()) {
            Application::Get()->SetActiveScene(
                mScenes[mActiveSceneIndex].ScenePtr);
        }
        ApplyActiveSceneState(graphics, camera);
    } else if (index < mActiveSceneIndex) {
        mActiveSceneIndex--;
    }

    return true;
}
} // namespace SnowEngine
