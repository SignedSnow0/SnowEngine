#include "SnowEngine/SnowEngine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Assets/AssetImporter.h"
#include "Assets/AssetManifest.h"
#include "Assets/MaterialManifest.h"
#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Logger.h"
#include "Core/Profiler.h"
#include "Core/Project.h"
#include "Core/Scene.h"
#include "Graphics/Graphics.h"
#include "Graphics/Material.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/Texture.h"

namespace {
constexpr uint32_t kMaxViewportDimension = 16384u;
constexpr uint32_t kDefaultFramesInFlight = 2u;
constexpr uint32_t kMailboxSlots = 3u;

constexpr uint32_t kMinFramesInFlight = 2u;
constexpr uint32_t kMaxFramesInFlight = 4u;

constexpr uint32_t kEngineFlagValidation = 1u << 0;

struct FrameSlot {
    enum class State { Free, Writing, Ready, Leased };

    State state{State::Free};
    std::vector<uint8_t> pixels;
    uint32_t width{0};
    uint32_t height{0};
    uint32_t stride{0};
    uint64_t frame_id{0};
};

std::mutex g_instanceMutex;
std::atomic<bool> g_instanceExists{false};

bool IsValidViewport(uint32_t width, uint32_t height) {
    return width > 0 && height > 0 && width <= kMaxViewportDimension &&
           height <= kMaxViewportDimension;
}

void CopyStringToFixed(char *dst, size_t dstSize, const std::string &src) {
    if (!dst || dstSize == 0) {
        return;
    }
    const size_t copyLen = std::min(src.size(), dstSize - 1);
    if (copyLen > 0) {
        std::memcpy(dst, src.data(), copyLen);
    }
    dst[copyLen] = '\0';
}

SnowEngine_Vec3 ToC(const vec3 &v) { return SnowEngine_Vec3{v.x, v.y, v.z}; }
vec3 FromC(const SnowEngine_Vec3 &v) { return vec3{v.X, v.Y, v.Z}; }

SnowEngine_MaterialSettings ToC(const SnowEngine::MaterialSettings &s) {
    return SnowEngine_MaterialSettings{
        .Color = ToC(s.Color),
        .MetallicFactor = s.MetallicFactor,
        .EmissiveColor = ToC(s.EmissiveColor),
        .RoughnessFactor = s.RoughnessFactor,
        .EmissiveFactor = s.EmissiveFactor,
    };
}

SnowEngine::MaterialSettings FromC(const SnowEngine_MaterialSettings &s) {
    SnowEngine::MaterialSettings out;
    out.Color = FromC(s.Color);
    out.MetallicFactor = s.MetallicFactor;
    out.EmissiveColor = FromC(s.EmissiveColor);
    out.RoughnessFactor = s.RoughnessFactor;
    out.EmissiveFactor = s.EmissiveFactor;
    return out;
}

SnowEngine_PassStats ToC(const SnowEngine::RenderStats::PassStats &p) {
    return SnowEngine_PassStats{
        .TotalVertices = p.TotalVertices,
        .DrawnVertices = p.DrawnVertices,
        .TotalInstances = p.TotalInstances,
        .DrawnInstances = p.DrawnInstances,
        .TotalMeshlets = p.TotalMeshlets,
        .DrawnMeshlets = p.DrawnMeshlets,
        .DrawCalls = p.DrawCalls,
        .Valid = p.Valid ? 1u : 0u,
    };
}

uint32_t BuildComponentMask(const SnowEngine::Entity &entity) {
    uint32_t mask = SE_COMP_NONE;
    if (entity.HasComponent<SnowEngine::TagComponent>()) {
        mask |= SE_COMP_TAG;
    }
    if (entity.HasComponent<SnowEngine::TransformComponent>()) {
        mask |= SE_COMP_TRANSFORM;
    }
    if (entity.HasComponent<SnowEngine::ModelComponent>()) {
        mask |= SE_COMP_MODEL;
    }
    if (entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
        mask |= SE_COMP_DIRECTIONAL_LIGHT;
    }
    if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
        mask |= SE_COMP_POINT_LIGHT;
    }
    if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
        mask |= SE_COMP_SPOT_LIGHT;
    }
    return mask;
}

void PopulateTexturePathsFromManifest(const std::filesystem::path &manifestPath,
                                      SnowEngine_MaterialSlotInfo &outInfo) {
    if (manifestPath.empty()) {
        return;
    }

    std::unordered_map<std::string, std::string> resolved;
    const auto kind = SnowEngine::ClassifyAsset(manifestPath);

    if (kind == SnowEngine::AssetKind::MaterialInstance) {
        auto inst = SnowEngine::LoadMaterialInstanceManifest(manifestPath);
        if (!inst) {
            return;
        }
        const std::filesystem::path basePath = inst->BasePath();
        CopyStringToFixed(outInfo.BaseManifestPath,
                          sizeof(outInfo.BaseManifestPath),
                          basePath.generic_string());
        if (auto base = SnowEngine::LoadMaterialManifest(basePath)) {
            for (const auto &tb : base->Textures) {
                resolved[tb.Binding] =
                    SnowEngine::ResolveAssetPath(base->ManifestPath, tb.Path)
                        .generic_string();
            }
        }
        for (const auto &tb : inst->Textures) {
            resolved[tb.Binding] =
                SnowEngine::ResolveAssetPath(inst->ManifestPath, tb.Path)
                    .generic_string();
        }
    } else if (kind == SnowEngine::AssetKind::MaterialManifest) {
        auto mat = SnowEngine::LoadMaterialManifest(manifestPath);
        if (!mat) {
            return;
        }
        for (const auto &tb : mat->Textures) {
            resolved[tb.Binding] =
                SnowEngine::ResolveAssetPath(mat->ManifestPath, tb.Path)
                    .generic_string();
        }
    }

    auto assign = [&](const char *binding, char *dst, size_t dstSize) {
        auto it = resolved.find(binding);
        if (it != resolved.end()) {
            CopyStringToFixed(dst, dstSize, it->second);
        }
    };

    assign("uAlbedoMap", outInfo.AlbedoTexture, sizeof(outInfo.AlbedoTexture));
    assign("uNormalMap", outInfo.NormalTexture, sizeof(outInfo.NormalTexture));
    assign("uMetallicRoughnessMap", outInfo.MetallicRoughnessTexture,
           sizeof(outInfo.MetallicRoughnessTexture));
    assign("uAmbientOcclusionMap", outInfo.AmbientOcclusionTexture,
           sizeof(outInfo.AmbientOcclusionTexture));
    assign("uEmissionMap", outInfo.EmissionTexture,
           sizeof(outInfo.EmissionTexture));
}

bool SaveMaterialManifestSettingsToDisk(
    const std::filesystem::path &manifestPath,
    const SnowEngine::MaterialSettings &settings) {
    if (manifestPath.empty()) {
        return false;
    }

    const auto kind = SnowEngine::ClassifyAsset(manifestPath);
    if (kind == SnowEngine::AssetKind::MaterialManifest) {
        auto mat = SnowEngine::LoadMaterialManifest(manifestPath);
        if (!mat) {
            return false;
        }
        mat->Settings = settings;
        return SnowEngine::SaveMaterialManifest(*mat, manifestPath);
    }
    if (kind == SnowEngine::AssetKind::MaterialInstance) {
        auto inst = SnowEngine::LoadMaterialInstanceManifest(manifestPath);
        if (!inst) {
            return false;
        }
        SnowEngine::MaterialSettings baseSettings{};
        if (auto base = SnowEngine::LoadMaterialManifest(inst->BasePath())) {
            baseSettings = base->Settings;
        }
        inst->Settings =
            SnowEngine::MakeMaterialSettingsOverride(baseSettings, settings);
        return SnowEngine::SaveMaterialInstanceManifest(*inst, manifestPath);
    }
    return false;
}

bool SaveMaterialManifestTextureToDisk(
    const std::filesystem::path &manifestPath, const std::string &bindingName,
    const std::string &texturePath) {
    if (manifestPath.empty() || bindingName.empty()) {
        return false;
    }

    auto upsert = [&](std::vector<SnowEngine::MaterialTextureBinding> &list) {
        auto it = std::find_if(
            list.begin(), list.end(),
            [&](const SnowEngine::MaterialTextureBinding &b) {
                return b.Binding == bindingName;
            });
        if (texturePath.empty()) {
            if (it != list.end()) {
                list.erase(it);
            }
            return;
        }
        const std::string rel = SnowEngine::RelativeAssetPath(
            manifestPath, std::filesystem::path(texturePath));
        if (it != list.end()) {
            it->Path = rel;
        } else {
            list.push_back({bindingName, rel});
        }
    };

    const auto kind = SnowEngine::ClassifyAsset(manifestPath);
    if (kind == SnowEngine::AssetKind::MaterialManifest) {
        auto mat = SnowEngine::LoadMaterialManifest(manifestPath);
        if (!mat) {
            return false;
        }
        upsert(mat->Textures);
        return SnowEngine::SaveMaterialManifest(*mat, manifestPath);
    }
    if (kind == SnowEngine::AssetKind::MaterialInstance) {
        auto inst = SnowEngine::LoadMaterialInstanceManifest(manifestPath);
        if (!inst) {
            return false;
        }
        upsert(inst->Textures);
        return SnowEngine::SaveMaterialInstanceManifest(*inst, manifestPath);
    }
    return false;
}
} // namespace

/**
 * @brief Interactive spherical-orbit editor camera driven by the C ABI.
 */
class SnowEngineEditorCamera : public SnowEngine::ICamera {
public:
    void SetExtent(uvec2 extent) {
        mExtent = extent;
        mState.Width = static_cast<f32>(std::max(1u, extent.x));
        mState.Height = static_cast<f32>(std::max(1u, extent.y));
    }

    const SnowEngine::EditorCameraState &GetState() const { return mState; }
    SnowEngine::EditorCameraState &GetState() { return mState; }

    void SetState(const SnowEngine::EditorCameraState &state) {
        mState.Target = state.Target;
        mState.Distance = std::clamp(state.Distance, 0.1f, 5000.0f);
        mState.Yaw = state.Yaw;
        mState.Pitch = std::clamp(state.Pitch, -89.0f, 89.0f);
        mState.Fov = std::clamp(state.Fov, 10.0f, 120.0f);
    }

    void Orbit(f32 deltaX, f32 deltaY) {
        constexpr f32 kOrbitSensitivity = 0.3f;
        mState.Yaw += deltaX * kOrbitSensitivity;
        mState.Pitch = std::clamp(mState.Pitch + deltaY * kOrbitSensitivity,
                                  -89.0f, 89.0f);
    }

    void Pan(f32 deltaX, f32 deltaY) {
        constexpr f32 kPanSensitivity = 0.002f;
        const vec3 forward = GetDirection();
        const vec3 right =
            glm::normalize(glm::cross(forward, vec3(0.0f, 1.0f, 0.0f)));
        const vec3 up = glm::normalize(glm::cross(right, forward));

        const f32 scale = kPanSensitivity * mState.Distance;
        mState.Target -= right * (deltaX * scale);
        mState.Target += up * (deltaY * scale);
    }

    void Zoom(f32 delta) {
        const f32 factor = std::pow(0.88f, delta);
        mState.Distance = std::clamp(mState.Distance * factor, 0.1f, 5000.0f);
    }

    void Focus(const vec3 &target, f32 distance) {
        mState.Target = target;
        if (distance > 0.05f) {
            mState.Distance = std::clamp(distance, 0.1f, 5000.0f);
        }
    }

    mat4 GetViewMatrix() const override {
        return glm::lookAt(GetPosition(), mState.Target,
                           vec3(0.0f, 1.0f, 0.0f));
    }

    mat4 GetProjectionMatrix() const override {
        return glm::perspective(glm::radians(mState.Fov), GetAspectRatio(),
                                mNear, mFar);
    }

    f32 GetNearPlane() const override { return mNear; }
    f32 GetFarPlane() const override { return mFar; }
    f32 GetFov() const override { return mState.Fov; }

    f32 GetAspectRatio() const override {
        return mExtent.y > 0
                   ? static_cast<f32>(mExtent.x) / static_cast<f32>(mExtent.y)
                   : 1.0f;
    }

    vec3 GetPosition() const override {
        const f32 radYaw = glm::radians(mState.Yaw);
        const f32 radPitch = glm::radians(mState.Pitch);
        return vec3{
            mState.Target.x +
                mState.Distance * std::cos(radPitch) * std::cos(radYaw),
            mState.Target.y + mState.Distance * std::sin(radPitch),
            mState.Target.z +
                mState.Distance * std::cos(radPitch) * std::sin(radYaw),
        };
    }

    vec3 GetDirection() const override {
        const vec3 diff = mState.Target - GetPosition();
        const f32 len = glm::length(diff);
        return len > 1e-5f ? (diff / len) : vec3(0.0f, 0.0f, -1.0f);
    }

private:
    uvec2 mExtent{1280, 720};
    SnowEngine::EditorCameraState mState;
    f32 mNear{0.1f};
    f32 mFar{1000.0f};
};

class SnowEngineEditorApplication : public SnowEngine::Application {
public:
    void AttachGraphicsLayer(SnowEngine::Graphics *graphics) {
        AddGraphicsLayer(graphics);
    }
};

struct SnowEngine_Engine {
    std::unique_ptr<SnowEngineEditorApplication> app;
    SnowEngine::SceneResizedEvent resizedEvent;
    SnowEngine::Graphics *graphics{nullptr};
    std::shared_ptr<SnowEngineEditorCamera> camera;
    std::shared_ptr<SnowEngine::Scene> defaultScene;
    std::unique_ptr<SnowEngine::Project> project;

    uint32_t framesInFlight{kDefaultFramesInFlight};
    uint32_t viewportWidth{0};
    uint32_t viewportHeight{0};
    uint32_t currentFrameIndex{0};
    uint64_t nextFrameId{0};
    double elapsedSeconds{0.0};

    std::filesystem::path previousWorkingDirectory;
    bool changedWorkingDirectory{false};

    std::vector<uint8_t> readbackScratch;

    mutable std::mutex frameMutex;
    std::array<FrameSlot, kMailboxSlots> slots{};

    std::shared_ptr<SnowEngine::Scene> GetActiveScene() const {
        if (project && project->ActiveScene()) {
            return project->ActiveScene();
        }
        return defaultScene;
    }

    std::filesystem::path GetProjectRoot() const {
        return project ? project->RootPath() : std::filesystem::path{};
    }
};

namespace {
void PublishFrame(SnowEngine_Engine *engine, const std::vector<uint8_t> &pixels,
                  uint32_t width, uint32_t height, uint64_t frameId) {
    size_t slotIndex = kMailboxSlots;

    {
        std::lock_guard<std::mutex> lock(engine->frameMutex);

        for (size_t i = 0; i < engine->slots.size(); ++i) {
            if (engine->slots[i].state == FrameSlot::State::Free) {
                slotIndex = i;
                break;
            }
        }
        if (slotIndex == kMailboxSlots) {
            uint64_t oldestFrameId = std::numeric_limits<uint64_t>::max();
            for (size_t i = 0; i < engine->slots.size(); ++i) {
                if (engine->slots[i].state == FrameSlot::State::Ready &&
                    engine->slots[i].frame_id < oldestFrameId) {
                    oldestFrameId = engine->slots[i].frame_id;
                    slotIndex = i;
                }
            }
        }
        if (slotIndex == kMailboxSlots) {
            return;
        }

        engine->slots[slotIndex].state = FrameSlot::State::Writing;
    }

    FrameSlot &slot = engine->slots[slotIndex];
    slot.pixels = pixels;
    slot.width = width;
    slot.height = height;
    slot.stride = width * 4u;
    slot.frame_id = frameId;

    {
        std::lock_guard<std::mutex> lock(engine->frameMutex);
        slot.state = FrameSlot::State::Ready;
    }
}

SnowEngine_Result ResolveEntity(SnowEngine_Engine *engine, uint32_t entityId,
                                SnowEngine::Scene *&outScene,
                                entt::entity &outHandle) {
    if (!engine || !engine->app) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    auto scene = engine->GetActiveScene();
    if (!scene) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    const auto handle = static_cast<entt::entity>(entityId);
    if (!scene->IsValid(handle)) {
        return SE_ERROR_NOT_FOUND;
    }
    outScene = scene.get();
    outHandle = handle;
    return SE_OK;
}

void UpsertMaterialOverride(SnowEngine::ModelComponent &modelComp,
                            const std::filesystem::path &projectRoot,
                            const std::string &nodePath, uint32_t slotIndex,
                            const std::filesystem::path &materialPath) {
    std::string stored = materialPath.generic_string();
    if (!projectRoot.empty()) {
        std::error_code ec;
        auto rel = std::filesystem::relative(materialPath, projectRoot, ec);
        if (!ec && !rel.empty()) {
            stored = rel.generic_string();
        }
    }

    for (auto &ov : modelComp.MaterialOverrides) {
        if (ov.Node == nodePath && ov.Slot == slotIndex) {
            ov.Material = stored;
            return;
        }
    }
    modelComp.MaterialOverrides.push_back(
        SnowEngine::ModelMaterialOverride{nodePath, slotIndex, stored});
}

void CollectMaterialSlots(const SnowEngine::Asset<SnowEngine::Model> &model,
                          std::vector<SnowEngine_MaterialSlotInfo> &outSlots) {
    if (!model.IsValid()) {
        return;
    }

    const auto &materials = model->Materials();
    for (uint32_t i = 0; i < static_cast<uint32_t>(materials.size()); ++i) {
        const auto &mat = materials[i];
        if (!mat.IsValid()) {
            continue;
        }

        SnowEngine_MaterialSlotInfo info{};
        info.SlotIndex = i;
        info.GpuMaterialIndex = mat->GetMaterialIndex();
        info.IsInstance = mat->IsInstance() ? 1u : 0u;
        info.IsUnique = mat->IsUnique() ? 1u : 0u;
        info.Settings = ToC(mat->GetMaterialSettings());
        CopyStringToFixed(info.NodePath, sizeof(info.NodePath),
                          model->NodePath());
        CopyStringToFixed(info.Name, sizeof(info.Name), mat->Name());
        CopyStringToFixed(info.ManifestPath, sizeof(info.ManifestPath),
                          mat->ManifestPath());
        if (!mat->ManifestPath().empty()) {
            PopulateTexturePathsFromManifest(
                std::filesystem::path(mat->ManifestPath()), info);
        }
        outSlots.push_back(info);
    }

    for (const auto &child : model->Children()) {
        CollectMaterialSlots(child, outSlots);
    }
}
} // namespace

/* ── Lifecycle & Frame Readback ─────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_EngineCreate(
    const SnowEngine_EngineConfig *config, SnowEngine_Engine **out_engine) {
    if (!config || !out_engine) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    *out_engine = nullptr;

    if (config->StructSize != 0 &&
        config->StructSize < sizeof(SnowEngine_EngineConfig)) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    if (config->ApiVersion != SNOWENGINE_API_VERSION) {
        return SE_ERROR_UNSUPPORTED;
    }
    if (config->Backend != SE_BACKEND_AUTO &&
        config->Backend != SE_BACKEND_VULKAN) {
        return SE_ERROR_UNSUPPORTED;
    }
    if (!IsValidViewport(config->InitialWidth, config->InitialHeight)) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    uint32_t framesInFlight = config->FramesInFlight;
    if (framesInFlight == 0) {
        framesInFlight = kDefaultFramesInFlight;
    } else if (framesInFlight < kMinFramesInFlight ||
               framesInFlight > kMaxFramesInFlight) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(g_instanceMutex);
    if (g_instanceExists.load()) {
        return SE_ERROR_ALREADY_EXISTS;
    }

    auto engine = std::make_unique<SnowEngine_Engine>();
    engine->framesInFlight = framesInFlight;
    engine->viewportWidth = config->InitialWidth;
    engine->viewportHeight = config->InitialHeight;

    if (config->EngineAssetsRoot && *config->EngineAssetsRoot) {
        std::error_code ec;
        const std::filesystem::path assetsRoot(config->EngineAssetsRoot);
        const std::filesystem::path repoRoot =
            assetsRoot.parent_path().parent_path();
        if (!repoRoot.empty() && std::filesystem::exists(repoRoot, ec)) {
            const std::filesystem::path previous =
                std::filesystem::current_path(ec);
            if (!ec) {
                std::filesystem::current_path(repoRoot, ec);
                if (!ec) {
                    engine->previousWorkingDirectory = previous;
                    engine->changedWorkingDirectory = true;
                }
            }
        }
    }

    const bool enableValidation = (config->Flags & kEngineFlagValidation) != 0;

    try {
        engine->app = std::make_unique<SnowEngineEditorApplication>();
        if (!engine->app->InitHeadless(config->InitialWidth,
                                       config->InitialHeight, framesInFlight,
                                       enableValidation)) {
            engine->app->Shutdown();
            engine->app.reset();
            if (engine->changedWorkingDirectory) {
                std::error_code ec;
                std::filesystem::current_path(engine->previousWorkingDirectory,
                                              ec);
            }
            return SE_ERROR_DEVICE;
        }

        engine->camera = std::make_shared<SnowEngineEditorCamera>();
        engine->camera->SetExtent(
            uvec2{config->InitialWidth, config->InitialHeight});

        engine->graphics = new SnowEngine::Graphics(&engine->resizedEvent);
        engine->graphics->SetCamera(engine->camera);
        engine->app->AttachGraphicsLayer(engine->graphics);

        engine->defaultScene = std::make_shared<SnowEngine::Scene>();
        engine->app->SetActiveScene(engine->defaultScene);
    } catch (const std::exception &) {
        if (engine->app) {
            engine->app->Shutdown();
            engine->app.reset();
        }
        if (engine->changedWorkingDirectory) {
            std::error_code ec;
            std::filesystem::current_path(engine->previousWorkingDirectory, ec);
        }
        return SE_ERROR_INTERNAL;
    }

    g_instanceExists.store(true);
    *out_engine = engine.release();
    return SE_OK;
}

SNOWENGINE_API void SnowEngine_EngineDestroy(SnowEngine_Engine *engine) {
    if (!engine) {
        return;
    }

    std::lock_guard<std::mutex> lock(g_instanceMutex);
    SnowEngine::Logger::SetCallback(nullptr);

    engine->project.reset();
    engine->defaultScene.reset();

    if (engine->app) {
        engine->app->Shutdown();
        engine->app.reset();
    }
    engine->graphics = nullptr;
    engine->camera.reset();

    if (engine->changedWorkingDirectory &&
        !engine->previousWorkingDirectory.empty()) {
        std::error_code ec;
        std::filesystem::current_path(engine->previousWorkingDirectory, ec);
    }

    delete engine;
    g_instanceExists.store(false);
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SetViewport(
    SnowEngine_Engine *engine, uint32_t width, uint32_t height) {
    if (!engine || !engine->app) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!IsValidViewport(width, height)) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    engine->viewportWidth = width;
    engine->viewportHeight = height;

    engine->app->SetViewportExtent(uvec2{width, height});
    if (engine->camera) {
        engine->camera->SetExtent(uvec2{width, height});
    }

    engine->resizedEvent.Invoke(uvec2{width, height});
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_Step(SnowEngine_Engine *engine,
                                                 float dt_seconds) {
    if (!engine || !engine->app || !engine->graphics) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!std::isfinite(dt_seconds) || dt_seconds < 0.0f) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    const float dt = std::min(dt_seconds, 0.1f);
    const uint32_t frameIndex =
        engine->currentFrameIndex % std::max(1u, engine->framesInFlight);

    engine->app->Step(frameIndex, dt);

    std::shared_ptr<SnowEngine::Image> composite =
        engine->graphics->GetFinalCompositeImage(frameIndex);
    if (!composite) {
        return SE_ERROR_INTERNAL;
    }

    if (!composite->Readback(engine->readbackScratch)) {
        return SE_ERROR_INTERNAL;
    }

    const uvec2 extent = composite->GetExtent();
    if (!IsValidViewport(extent.x, extent.y)) {
        return SE_ERROR_INTERNAL;
    }

    engine->elapsedSeconds += static_cast<double>(dt);
    const uint64_t frameId = ++engine->nextFrameId;

    PublishFrame(engine, engine->readbackScratch, extent.x, extent.y, frameId);

    engine->currentFrameIndex =
        (frameIndex + 1u) % std::max(1u, engine->framesInFlight);

    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_TryAcquireFrame(
    SnowEngine_Engine *engine, SnowEngine_FrameView *out_frame) {
    if (!engine || !out_frame) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(out_frame, 0, sizeof(*out_frame));

    std::lock_guard<std::mutex> lock(engine->frameMutex);

    size_t bestIndex = engine->slots.size();
    uint64_t bestFrameId = 0;
    for (size_t i = 0; i < engine->slots.size(); ++i) {
        const FrameSlot &slot = engine->slots[i];
        if (slot.state == FrameSlot::State::Ready &&
            (bestIndex == engine->slots.size() ||
             slot.frame_id > bestFrameId)) {
            bestIndex = i;
            bestFrameId = slot.frame_id;
        }
    }
    if (bestIndex == engine->slots.size()) {
        return SE_NO_FRAME;
    }

    FrameSlot &slot = engine->slots[bestIndex];
    slot.state = FrameSlot::State::Leased;

    out_frame->Width = slot.width;
    out_frame->Height = slot.height;
    out_frame->Stride = slot.stride;
    out_frame->Format = SE_PIXEL_FORMAT_RGBA8_UNORM;
    out_frame->FrameId = slot.frame_id;
    out_frame->LeaseId = slot.frame_id;
    out_frame->Data = slot.pixels.data();
    out_frame->DataSize = slot.pixels.size();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ReleaseFrame(
    SnowEngine_Engine *engine, const SnowEngine_FrameView *frame) {
    if (!engine || !frame || frame->LeaseId == 0) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(engine->frameMutex);
    for (FrameSlot &slot : engine->slots) {
        if (slot.state == FrameSlot::State::Leased &&
            slot.frame_id == frame->LeaseId) {
            slot.state = FrameSlot::State::Free;
            return SE_OK;
        }
    }
    return SE_ERROR_INVALID_ARGUMENT;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SetLogCallback(
    SnowEngine_Engine *engine, SnowEngine_LogCallback callback,
    void *userData) {
    if (!engine) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!callback) {
        SnowEngine::Logger::SetCallback(nullptr);
        return SE_OK;
    }
    SnowEngine::Logger::SetCallback(
        [callback, userData](SnowEngine::LogLevel level,
                             const std::string &message) {
            uint32_t cLevel = SE_LOG_INFO;
            switch (level) {
            case SnowEngine::LogLevel::Trace:
                cLevel = SE_LOG_TRACE;
                break;
            case SnowEngine::LogLevel::Info:
                cLevel = SE_LOG_INFO;
                break;
            case SnowEngine::LogLevel::Warning:
                cLevel = SE_LOG_WARNING;
                break;
            case SnowEngine::LogLevel::Error:
                cLevel = SE_LOG_ERROR;
                break;
            }
            callback(cLevel, message.c_str(), userData);
        });
    return SE_OK;
}

/* ── Project & Multi-Scene Management ───────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectCreate(
    SnowEngine_Engine *engine, const char *directoryPath, const char *name) {
    if (!engine || !engine->app || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!directoryPath || !*directoryPath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::string error;
    auto project = SnowEngine::Project::Create(
        std::filesystem::path(directoryPath), name ? std::string(name) : "",
        error);
    if (!project) {
        LOG_ERROR("ProjectCreate failed: {}", error);
        return SE_ERROR_IO;
    }

    engine->app->WaitGpuIdle();
    engine->project = std::move(project);
    engine->app->SetActiveScene(engine->project->ActiveScene());
    engine->project->ApplyActiveSceneState(engine->graphics,
                                           engine->camera->GetState());
    engine->camera->SetExtent(uvec2{engine->viewportWidth, engine->viewportHeight});
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectLoad(
    SnowEngine_Engine *engine, const char *directoryPath) {
    if (!engine || !engine->app || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!directoryPath || !*directoryPath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    engine->app->WaitGpuIdle();

    std::string error;
    auto project =
        SnowEngine::Project::Load(std::filesystem::path(directoryPath), error);
    if (!project) {
        LOG_ERROR("ProjectLoad failed: {}", error);
        return SE_ERROR_IO;
    }

    engine->project = std::move(project);
    engine->app->SetActiveScene(engine->project->ActiveScene());
    engine->project->ApplyActiveSceneState(engine->graphics,
                                           engine->camera->GetState());
    engine->camera->SetExtent(uvec2{engine->viewportWidth, engine->viewportHeight});
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectSave(
    SnowEngine_Engine *engine) {
    if (!engine || !engine->app || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!engine->project) {
        return SE_ERROR_NOT_FOUND;
    }

    std::string error;
    if (!engine->project->Save(engine->graphics, engine->camera->GetState(),
                               error)) {
        LOG_ERROR("ProjectSave failed: {}", error);
        return SE_ERROR_IO;
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectClose(
    SnowEngine_Engine *engine) {
    if (!engine || !engine->app) {
        return SE_ERROR_NOT_INITIALIZED;
    }

    engine->app->WaitGpuIdle();
    engine->project.reset();
    engine->defaultScene = std::make_shared<SnowEngine::Scene>();
    engine->app->SetActiveScene(engine->defaultScene);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectGetInfo(
    SnowEngine_Engine *engine, SnowEngine_ProjectInfo *outInfo) {
    if (!engine || !outInfo) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outInfo, 0, sizeof(*outInfo));

    if (!engine->project) {
        outInfo->HasProject = 0;
        outInfo->SceneCount = 1;
        outInfo->ActiveSceneIndex = 0;
        CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name), "Untitled");
        return SE_OK;
    }

    outInfo->HasProject = 1;
    outInfo->SceneCount = engine->project->SceneCount();
    outInfo->ActiveSceneIndex = engine->project->ActiveSceneIndex();
    CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name),
                      engine->project->Name());
    CopyStringToFixed(outInfo->RootPath, sizeof(outInfo->RootPath),
                      engine->project->RootPath().generic_string());
    CopyStringToFixed(outInfo->AssetsPath, sizeof(outInfo->AssetsPath),
                      engine->project->AssetsPath().generic_string());
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetCount(
    SnowEngine_Engine *engine, uint32_t *outCount) {
    if (!engine || !outCount) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    *outCount = engine->project ? engine->project->SceneCount() : 1u;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetInfo(
    SnowEngine_Engine *engine, uint32_t index, SnowEngine_SceneInfo *outInfo) {
    if (!engine || !outInfo) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outInfo, 0, sizeof(*outInfo));

    auto countEntities = [](const std::shared_ptr<SnowEngine::Scene> &scene) {
        uint32_t count = 0;
        if (scene) {
            scene->ForEach<SnowEngine::TagComponent>(
                [&](SnowEngine::Entity, SnowEngine::TagComponent &) {
                    ++count;
                });
        }
        return count;
    };

    if (!engine->project) {
        if (index != 0) {
            return SE_ERROR_NOT_FOUND;
        }
        outInfo->Index = 0;
        outInfo->IsActive = 1;
        outInfo->EntityCount = countEntities(engine->defaultScene);
        CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name), "Default Scene");
        return SE_OK;
    }

    if (index >= engine->project->SceneCount()) {
        return SE_ERROR_NOT_FOUND;
    }

    const auto &entry = engine->project->SceneAt(index);
    outInfo->Index = index;
    outInfo->IsActive =
        (index == engine->project->ActiveSceneIndex()) ? 1u : 0u;
    outInfo->EntityCount = countEntities(entry.ScenePtr);
    CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name), entry.Name);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneCreate(
    SnowEngine_Engine *engine, const char *name, uint32_t activate,
    uint32_t *outIndex) {
    if (!engine || !engine->app || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!engine->project) {
        return SE_ERROR_NOT_FOUND;
    }

    const uint32_t newIdx =
        engine->project->AddScene(name ? std::string(name) : "");
    if (activate) {
        engine->project->SetActiveScene(newIdx, engine->graphics,
                                        engine->camera->GetState());
        engine->camera->SetExtent(
            uvec2{engine->viewportWidth, engine->viewportHeight});
    }
    if (outIndex) {
        *outIndex = newIdx;
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneSetActive(
    SnowEngine_Engine *engine, uint32_t index) {
    if (!engine || !engine->app || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!engine->project) {
        return index == 0 ? SE_OK : SE_ERROR_NOT_FOUND;
    }
    if (!engine->project->SetActiveScene(index, engine->graphics,
                                         engine->camera->GetState())) {
        return SE_ERROR_NOT_FOUND;
    }
    engine->camera->SetExtent(
        uvec2{engine->viewportWidth, engine->viewportHeight});
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneRename(
    SnowEngine_Engine *engine, uint32_t index, const char *name) {
    if (!engine || !name || !*name) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    if (!engine->project) {
        return SE_ERROR_NOT_FOUND;
    }
    return engine->project->RenameScene(index, name) ? SE_OK
                                                     : SE_ERROR_NOT_FOUND;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneDelete(
    SnowEngine_Engine *engine, uint32_t index) {
    if (!engine || !engine->graphics || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!engine->project) {
        return SE_ERROR_NOT_FOUND;
    }
    if (!engine->project->DeleteScene(index, engine->graphics,
                                      engine->camera->GetState())) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    engine->camera->SetExtent(
        uvec2{engine->viewportWidth, engine->viewportHeight});
    return SE_OK;
}

/* ── Editor Camera ──────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetState(
    SnowEngine_Engine *engine, SnowEngine_CameraState *outState) {
    if (!engine || !engine->camera || !outState) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    const auto &s = engine->camera->GetState();
    outState->Target = ToC(s.Target);
    outState->Distance = s.Distance;
    outState->Yaw = s.Yaw;
    outState->Pitch = s.Pitch;
    outState->Fov = s.Fov;
    outState->NearPlane = engine->camera->GetNearPlane();
    outState->FarPlane = engine->camera->GetFarPlane();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraSetState(
    SnowEngine_Engine *engine, const SnowEngine_CameraState *state) {
    if (!engine || !engine->camera || !state) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::EditorCameraState next = engine->camera->GetState();
    next.Target = FromC(state->Target);
    next.Distance = state->Distance;
    next.Yaw = state->Yaw;
    next.Pitch = state->Pitch;
    next.Fov = state->Fov;
    engine->camera->SetState(next);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraOrbit(
    SnowEngine_Engine *engine, float deltaX, float deltaY) {
    if (!engine || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    engine->camera->Orbit(deltaX, deltaY);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraPan(
    SnowEngine_Engine *engine, float deltaX, float deltaY) {
    if (!engine || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    engine->camera->Pan(deltaX, deltaY);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraZoom(
    SnowEngine_Engine *engine, float delta) {
    if (!engine || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    engine->camera->Zoom(delta);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraFocus(
    SnowEngine_Engine *engine, SnowEngine_Vec3 target, float distance) {
    if (!engine || !engine->camera) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    engine->camera->Focus(FromC(target), distance);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetMatrices(
    SnowEngine_Engine *engine, SnowEngine_CameraMatrices *outMatrices) {
    if (!engine || !engine->camera || !outMatrices) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    const mat4 view = engine->camera->GetViewMatrix();
    const mat4 proj = engine->camera->GetProjectionMatrix();
    std::memcpy(outMatrices->View, glm::value_ptr(view), sizeof(float) * 16);
    std::memcpy(outMatrices->Projection, glm::value_ptr(proj),
                sizeof(float) * 16);
    outMatrices->Position = ToC(engine->camera->GetPosition());
    outMatrices->Padding = 0.0f;
    return SE_OK;
}

/* ── Scene Entities & Components ────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetEntities(
    SnowEngine_Engine *engine, SnowEngine_EntityInfo *outEntities,
    uint32_t *inOutCount) {
    if (!engine || !inOutCount) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    auto scene = engine->GetActiveScene();
    if (!scene) {
        *inOutCount = 0;
        return SE_OK;
    }

    std::vector<SnowEngine_EntityInfo> items;
    scene->ForEach<SnowEngine::TagComponent>(
        [&](SnowEngine::Entity entity, SnowEngine::TagComponent &tag) {
            SnowEngine_EntityInfo info{};
            info.Id = static_cast<uint32_t>(entity.GetHandle());
            info.ComponentMask = BuildComponentMask(entity);
            info.Visible = tag.Visible ? 1u : 0u;
            CopyStringToFixed(info.Tag, sizeof(info.Tag), tag.Tag);
            items.push_back(info);
        });

    // Keep deterministic ordering by EnTT entity id (ascending creation order).
    std::sort(items.begin(), items.end(),
              [](const SnowEngine_EntityInfo &a,
                 const SnowEngine_EntityInfo &b) { return a.Id < b.Id; });

    if (!outEntities) {
        *inOutCount = static_cast<uint32_t>(items.size());
        return SE_OK;
    }

    const uint32_t capacity = *inOutCount;
    const uint32_t toCopy =
        std::min(capacity, static_cast<uint32_t>(items.size()));
    if (toCopy > 0) {
        std::memcpy(outEntities, items.data(),
                    toCopy * sizeof(SnowEngine_EntityInfo));
    }
    *inOutCount = toCopy;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreate(
    SnowEngine_Engine *engine, const char *tag, uint32_t *outEntityId) {
    if (!engine || !engine->app) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    auto scene = engine->GetActiveScene();
    if (!scene) {
        return SE_ERROR_NOT_INITIALIZED;
    }

    SnowEngine::Entity entity = scene->CreateEntity();
    entity.AddComponent<SnowEngine::TagComponent>(
        tag && *tag ? std::string(tag) : std::string("New Entity"), true);
    entity.AddComponent<SnowEngine::TransformComponent>();

    if (outEntityId) {
        *outEntityId = static_cast<uint32_t>(entity.GetHandle());
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityDestroy(
    SnowEngine_Engine *engine, uint32_t entityId) {
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    engine->app->WaitGpuIdle();
    scene->RemoveEntity(scene->GetEntity(handle));
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityDuplicate(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t *outNewEntityId) {
    SnowEngine::Scene *scene = nullptr;
    entt::entity srcHandle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, srcHandle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity src = scene->GetEntity(srcHandle);
    SnowEngine::Entity dst = scene->CreateEntity();

    if (src.HasComponent<SnowEngine::TagComponent>()) {
        const auto &srcTag = src.GetComponent<SnowEngine::TagComponent>();
        dst.AddComponent<SnowEngine::TagComponent>(srcTag.Tag + " Copy",
                                                   srcTag.Visible);
    } else {
        dst.AddComponent<SnowEngine::TagComponent>("Entity Copy", true);
    }

    if (src.HasComponent<SnowEngine::TransformComponent>()) {
        dst.AddComponent<SnowEngine::TransformComponent>(
            src.GetComponent<SnowEngine::TransformComponent>());
    }

    if (src.HasComponent<SnowEngine::ModelComponent>()) {
        const auto &srcModel = src.GetComponent<SnowEngine::ModelComponent>();
        SnowEngine::Asset<SnowEngine::Model> model = srcModel.Model;
        if (!srcModel.MaterialOverrides.empty() && model.IsValid()) {
            model = SnowEngine::AssetLoader::CloneModelShell(model);
        }
        auto &dstModel =
            dst.AddComponent<SnowEngine::ModelComponent>(model, srcModel.Path);
        dstModel.MaterialOverrides = srcModel.MaterialOverrides;
        if (!dstModel.MaterialOverrides.empty()) {
            SnowEngine::Project::ApplyEntityMaterialOverrides(
                engine->GetProjectRoot(), dstModel);
        }
    }

    if (engine->graphics) {
        auto &lm = engine->graphics->GetLightManager();
        if (src.HasComponent<SnowEngine::DirectionalLightComponent>()) {
            const auto &srcLight =
                src.GetComponent<SnowEngine::DirectionalLightComponent>();
            dst.AddComponent<SnowEngine::DirectionalLightComponent>(
                lm.AddDirectionalLight(srcLight.Light));
        }
        if (src.HasComponent<SnowEngine::PointLightComponent>()) {
            const auto &srcLight =
                src.GetComponent<SnowEngine::PointLightComponent>();
            dst.AddComponent<SnowEngine::PointLightComponent>(
                lm.AddPointLight(srcLight.Light));
        }
        if (src.HasComponent<SnowEngine::SpotLightComponent>()) {
            const auto &srcLight =
                src.GetComponent<SnowEngine::SpotLightComponent>();
            dst.AddComponent<SnowEngine::SpotLightComponent>(
                lm.AddSpotLight(srcLight.Light));
        }
    }

    if (outNewEntityId) {
        *outNewEntityId = static_cast<uint32_t>(dst.GetHandle());
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetTag(
    SnowEngine_Engine *engine, uint32_t entityId, const char *tag) {
    if (!tag) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::TagComponent>()) {
        entity.AddComponent<SnowEngine::TagComponent>(tag, true);
    } else {
        entity.GetComponent<SnowEngine::TagComponent>().Tag = tag;
        entity.NotifyComponentModified<SnowEngine::TagComponent>();
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetVisible(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t visible) {
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::TagComponent>()) {
        entity.AddComponent<SnowEngine::TagComponent>("Entity", visible != 0);
    } else {
        entity.GetComponent<SnowEngine::TagComponent>().Visible =
            (visible != 0);
        entity.NotifyComponentModified<SnowEngine::TagComponent>();
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAddComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType) {
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    switch (static_cast<SnowEngine_ComponentType>(componentType)) {
    case SE_COMPONENT_TRANSFORM:
        if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
            entity.AddComponent<SnowEngine::TransformComponent>();
        }
        return SE_OK;
    case SE_COMPONENT_MODEL:
        if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
            entity.AddComponent<SnowEngine::ModelComponent>(
                SnowEngine::Asset<SnowEngine::Model>(), std::string{});
        }
        return SE_OK;
    case SE_COMPONENT_DIRECTIONAL_LIGHT:
        if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>() &&
            engine->graphics) {
            SnowEngine::DirectionalLight data{};
            if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                data.Direction =
                    entity.GetComponent<SnowEngine::TransformComponent>()
                        .Direction();
            }
            auto comp =
                engine->graphics->GetLightManager().AddDirectionalLight(data);
            entity.AddComponent<SnowEngine::DirectionalLightComponent>(comp);
        }
        return SE_OK;
    case SE_COMPONENT_POINT_LIGHT:
        if (!entity.HasComponent<SnowEngine::PointLightComponent>() &&
            engine->graphics) {
            SnowEngine::PointLight data{};
            if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                data.Position =
                    entity.GetComponent<SnowEngine::TransformComponent>()
                        .Position;
            }
            auto comp = engine->graphics->GetLightManager().AddPointLight(data);
            entity.AddComponent<SnowEngine::PointLightComponent>(comp);
        }
        return SE_OK;
    case SE_COMPONENT_SPOT_LIGHT:
        if (!entity.HasComponent<SnowEngine::SpotLightComponent>() &&
            engine->graphics) {
            SnowEngine::SpotLight data{};
            if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                const auto &tf =
                    entity.GetComponent<SnowEngine::TransformComponent>();
                data.Position = tf.Position;
                data.Direction = tf.Direction();
            }
            auto comp = engine->graphics->GetLightManager().AddSpotLight(data);
            entity.AddComponent<SnowEngine::SpotLightComponent>(comp);
        }
        return SE_OK;
    default:
        return SE_ERROR_INVALID_ARGUMENT;
    }
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityRemoveComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType) {
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    switch (static_cast<SnowEngine_ComponentType>(componentType)) {
    case SE_COMPONENT_TRANSFORM:
        if (entity.HasComponent<SnowEngine::TransformComponent>()) {
            entity.RemoveComponent<SnowEngine::TransformComponent>();
        }
        return SE_OK;
    case SE_COMPONENT_MODEL:
        if (entity.HasComponent<SnowEngine::ModelComponent>()) {
            engine->app->WaitGpuIdle();
            entity.RemoveComponent<SnowEngine::ModelComponent>();
        }
        return SE_OK;
    case SE_COMPONENT_DIRECTIONAL_LIGHT:
        if (entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
            entity.RemoveComponent<SnowEngine::DirectionalLightComponent>();
        }
        return SE_OK;
    case SE_COMPONENT_POINT_LIGHT:
        if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
            entity.RemoveComponent<SnowEngine::PointLightComponent>();
        }
        return SE_OK;
    case SE_COMPONENT_SPOT_LIGHT:
        if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
            entity.RemoveComponent<SnowEngine::SpotLightComponent>();
        }
        return SE_OK;
    default:
        return SE_ERROR_INVALID_ARGUMENT;
    }
}

/* ── Transform ──────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetTransform(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_Transform *outTransform) {
    if (!outTransform) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    const auto &tf = entity.GetComponent<SnowEngine::TransformComponent>();
    outTransform->Position = ToC(tf.Position);
    outTransform->Rotation = ToC(tf.Rotation);
    outTransform->Scale = ToC(tf.Scale);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetTransform(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_Transform *transform) {
    if (!transform) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &tf = entity.GetComponent<SnowEngine::TransformComponent>();
    tf.Position = FromC(transform->Position);
    tf.Rotation = FromC(transform->Rotation);
    tf.Scale = FromC(transform->Scale);
    entity.NotifyComponentModified<SnowEngine::TransformComponent>();
    return SE_OK;
}

/* ── Model & Materials ──────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetModelPath(
    SnowEngine_Engine *engine, uint32_t entityId, char *outBuffer,
    uint32_t bufferSize) {
    if (!outBuffer || bufferSize == 0) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    const auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    CopyStringToFixed(outBuffer, bufferSize, mc.Path);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetModel(
    SnowEngine_Engine *engine, uint32_t entityId, const char *manifestPath) {
    if (!manifestPath || !*manifestPath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    std::filesystem::path resolved(manifestPath);
    if (!resolved.is_absolute() && engine->project) {
        resolved = (engine->project->RootPath() / resolved).lexically_normal();
    }

    if (SnowEngine::ClassifyAsset(resolved) !=
        SnowEngine::AssetKind::ModelManifest) {
        LOG_ERROR("EntitySetModel requires a .model.yaml manifest: {}",
                  resolved.string());
        return SE_ERROR_UNSUPPORTED;
    }

    SnowEngine::Asset<SnowEngine::Model> model =
        SnowEngine::AssetLoader::LoadModel(resolved.string());
    if (!model.IsValid()) {
        return SE_ERROR_IO;
    }

    engine->app->WaitGpuIdle();
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (entity.HasComponent<SnowEngine::ModelComponent>()) {
        auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
        mc.Model = model;
        mc.Path = resolved.generic_string();
        mc.MaterialOverrides.clear();
        entity.NotifyComponentModified<SnowEngine::ModelComponent>();
    } else {
        entity.AddComponent<SnowEngine::ModelComponent>(
            model, resolved.generic_string());
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetMaterialSlots(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_MaterialSlotInfo *outSlots, uint32_t *inOutCount) {
    if (!inOutCount) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        *inOutCount = 0;
        return SE_ERROR_NOT_FOUND;
    }

    const auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    std::vector<SnowEngine_MaterialSlotInfo> slots;
    CollectMaterialSlots(mc.Model, slots);

    if (!outSlots) {
        *inOutCount = static_cast<uint32_t>(slots.size());
        return SE_OK;
    }

    const uint32_t toCopy =
        std::min(*inOutCount, static_cast<uint32_t>(slots.size()));
    if (toCopy > 0) {
        std::memcpy(outSlots, slots.data(),
                    toCopy * sizeof(SnowEngine_MaterialSlotInfo));
    }
    *inOutCount = toCopy;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialSettings(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const SnowEngine_MaterialSettings *settings,
    uint32_t saveToDisk) {
    if (!nodePath || !settings) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    SnowEngine::Asset<SnowEngine::Model> node =
        SnowEngine::ModelVisitor::FindNode(mc.Model, nodePath);
    if (!node.IsValid() || slotIndex >= node->Materials().size()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &material = node->Materials()[slotIndex];
    if (!material.IsValid()) {
        return SE_ERROR_NOT_FOUND;
    }

    const SnowEngine::MaterialSettings matSettings = FromC(*settings);
    material->SetMaterialSettings(matSettings);

    if (saveToDisk && !material->ManifestPath().empty()) {
        SaveMaterialManifestSettingsToDisk(
            std::filesystem::path(material->ManifestPath()), matSettings);
    }

    entity.NotifyComponentModified<SnowEngine::ModelComponent>();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialTexture(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, const char *texturePath,
    uint32_t saveToDisk) {
    if (!nodePath || !bindingName || !*bindingName) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    SnowEngine::Asset<SnowEngine::Model> node =
        SnowEngine::ModelVisitor::FindNode(mc.Model, nodePath);
    if (!node.IsValid() || slotIndex >= node->Materials().size()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &material = node->Materials()[slotIndex];
    if (!material.IsValid()) {
        return SE_ERROR_NOT_FOUND;
    }

    const std::string texPathStr = texturePath ? std::string(texturePath) : "";
    SnowEngine::Asset<SnowEngine::Texture> tex =
        texPathStr.empty()
            ? SnowEngine::AssetLoader::GetDefaultTexture(bindingName)
            : SnowEngine::AssetLoader::LoadTexture(texPathStr);
    if (!tex.IsValid()) {
        return SE_ERROR_IO;
    }

    material->SetTexture(bindingName, tex);
    if (saveToDisk && !material->ManifestPath().empty()) {
        SaveMaterialManifestTextureToDisk(
            std::filesystem::path(material->ManifestPath()), bindingName,
            texPathStr);
    }

    entity.NotifyComponentModified<SnowEngine::ModelComponent>();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreateMaterialInstance(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *suggestedName, char *outManifestPath,
    uint32_t outManifestPathSize) {
    if (!nodePath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    if (!mc.Model.IsValid()) {
        return SE_ERROR_NOT_FOUND;
    }

    if (!mc.Model->IsShell()) {
        auto shell = SnowEngine::AssetLoader::CloneModelShell(mc.Model);
        if (!shell.IsValid()) {
            return SE_ERROR_INTERNAL;
        }
        mc.Model = shell;
    }

    SnowEngine::Asset<SnowEngine::Model> node =
        SnowEngine::ModelVisitor::FindNode(mc.Model, nodePath);
    if (!node.IsValid() || slotIndex >= node->Materials().size()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &currentMat = node->Materials()[slotIndex];
    if (!currentMat.IsValid() || currentMat->ManifestPath().empty()) {
        return SE_ERROR_UNSUPPORTED;
    }

    std::filesystem::path basePath(currentMat->ManifestPath());
    if (SnowEngine::ClassifyAsset(basePath) ==
        SnowEngine::AssetKind::MaterialInstance) {
        if (auto existingInst =
                SnowEngine::LoadMaterialInstanceManifest(basePath)) {
            basePath = existingInst->BasePath();
        }
    }

    SnowEngine::MaterialSettings baseSettings{};
    if (auto baseManifest = SnowEngine::LoadMaterialManifest(basePath)) {
        baseSettings = baseManifest->Settings;
    }

    const SnowEngine::MaterialSettingsOverride diff =
        SnowEngine::MakeMaterialSettingsOverride(
            baseSettings, currentMat->GetMaterialSettings());

    const std::string name =
        (suggestedName && *suggestedName)
            ? std::string(suggestedName)
            : (currentMat->Name().empty() ? "Material_Instance"
                                          : currentMat->Name() + "_Instance");

    const std::filesystem::path instancePath =
        SnowEngine::AssetImporter::CreateMaterialInstance(basePath, name, diff,
                                                          {});
    if (instancePath.empty()) {
        return SE_ERROR_IO;
    }

    SnowEngine::Asset<SnowEngine::Material> instMat =
        SnowEngine::AssetLoader::LoadMaterial(instancePath.string());
    if (!instMat.IsValid()) {
        return SE_ERROR_IO;
    }

    node->Materials()[slotIndex] = instMat;
    UpsertMaterialOverride(mc, engine->GetProjectRoot(), nodePath, slotIndex,
                           instancePath);
    entity.NotifyComponentModified<SnowEngine::ModelComponent>();

    if (outManifestPath && outManifestPathSize > 0) {
        CopyStringToFixed(outManifestPath, outManifestPathSize,
                          instancePath.generic_string());
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAssignMaterial(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *materialManifestPath) {
    if (!nodePath || !materialManifestPath || !*materialManifestPath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }

    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }

    auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
    if (!mc.Model.IsValid()) {
        return SE_ERROR_NOT_FOUND;
    }

    std::filesystem::path resolved(materialManifestPath);
    if (!resolved.is_absolute() && engine->project) {
        resolved = (engine->project->RootPath() / resolved).lexically_normal();
    }

    SnowEngine::Asset<SnowEngine::Material> mat =
        SnowEngine::AssetLoader::LoadMaterial(resolved.string());
    if (!mat.IsValid()) {
        return SE_ERROR_IO;
    }

    if (!mc.Model->IsShell()) {
        auto shell = SnowEngine::AssetLoader::CloneModelShell(mc.Model);
        if (!shell.IsValid()) {
            return SE_ERROR_INTERNAL;
        }
        mc.Model = shell;
    }

    SnowEngine::Asset<SnowEngine::Model> node =
        SnowEngine::ModelVisitor::FindNode(mc.Model, nodePath);
    if (!node.IsValid() || slotIndex >= node->Materials().size()) {
        return SE_ERROR_NOT_FOUND;
    }

    node->Materials()[slotIndex] = mat;
    UpsertMaterialOverride(mc, engine->GetProjectRoot(), nodePath, slotIndex,
                           resolved);
    entity.NotifyComponentModified<SnowEngine::ModelComponent>();
    return SE_OK;
}

/* ── Standalone Material Manifest Editing ───────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialGetManifestInfo(
    SnowEngine_Engine *engine, const char *manifestPath,
    SnowEngine_MaterialSlotInfo *outInfo) {
    if (!engine || !manifestPath || !*manifestPath || !outInfo) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outInfo, 0, sizeof(*outInfo));

    std::filesystem::path path(manifestPath);
    if (!path.is_absolute() && engine->project) {
        path = (engine->project->RootPath() / path).lexically_normal();
    }

    SnowEngine::Asset<SnowEngine::Material> mat =
        SnowEngine::AssetLoader::LoadMaterial(path.string());
    if (!mat.IsValid()) {
        return SE_ERROR_IO;
    }

    outInfo->SlotIndex = 0;
    outInfo->GpuMaterialIndex = mat->GetMaterialIndex();
    outInfo->IsInstance = mat->IsInstance() ? 1u : 0u;
    outInfo->IsUnique = mat->IsUnique() ? 1u : 0u;
    outInfo->Settings = ToC(mat->GetMaterialSettings());
    CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name), mat->Name());
    CopyStringToFixed(outInfo->ManifestPath, sizeof(outInfo->ManifestPath),
                      path.generic_string());
    PopulateTexturePathsFromManifest(path, *outInfo);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestSettings(
    SnowEngine_Engine *engine, const char *manifestPath,
    const SnowEngine_MaterialSettings *settings, uint32_t saveToDisk) {
    if (!engine || !manifestPath || !*manifestPath || !settings) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::filesystem::path path(manifestPath);
    if (!path.is_absolute() && engine->project) {
        path = (engine->project->RootPath() / path).lexically_normal();
    }

    SnowEngine::Asset<SnowEngine::Material> mat =
        SnowEngine::AssetLoader::LoadMaterial(path.string());
    if (!mat.IsValid()) {
        return SE_ERROR_IO;
    }

    const SnowEngine::MaterialSettings matSettings = FromC(*settings);
    mat->SetMaterialSettings(matSettings);

    if (saveToDisk) {
        if (!SaveMaterialManifestSettingsToDisk(path, matSettings)) {
            return SE_ERROR_IO;
        }
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestTexture(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, const char *texturePath, uint32_t saveToDisk) {
    if (!engine || !manifestPath || !*manifestPath || !bindingName ||
        !*bindingName) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::filesystem::path path(manifestPath);
    if (!path.is_absolute() && engine->project) {
        path = (engine->project->RootPath() / path).lexically_normal();
    }

    SnowEngine::Asset<SnowEngine::Material> mat =
        SnowEngine::AssetLoader::LoadMaterial(path.string());
    if (!mat.IsValid()) {
        return SE_ERROR_IO;
    }

    const std::string texPathStr = texturePath ? std::string(texturePath) : "";
    SnowEngine::Asset<SnowEngine::Texture> tex =
        texPathStr.empty()
            ? SnowEngine::AssetLoader::GetDefaultTexture(bindingName)
            : SnowEngine::AssetLoader::LoadTexture(texPathStr);
    if (!tex.IsValid()) {
        return SE_ERROR_IO;
    }

    mat->SetTexture(bindingName, tex);
    if (saveToDisk) {
        if (!SaveMaterialManifestTextureToDisk(path, bindingName, texPathStr)) {
            return SE_ERROR_IO;
        }
    }
    return SE_OK;
}

/* ── Lights ─────────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetDirectionalLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_DirectionalLightData *outData) {
    if (!outData) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    const auto &l =
        entity.GetComponent<SnowEngine::DirectionalLightComponent>().Light;
    outData->Direction = ToC(l.Direction);
    outData->Color = ToC(l.Color);
    outData->Intensity = l.Intensity;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetDirectionalLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_DirectionalLightData *data) {
    if (!data) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    auto &l =
        entity.GetComponent<SnowEngine::DirectionalLightComponent>().Light;
    const vec3 dir = FromC(data->Direction);
    const f32 len = glm::length(dir);
    if (len > 1e-5f) {
        l.Direction = dir / len;
    }
    l.Color = FromC(data->Color);
    l.Intensity = std::max(0.0f, data->Intensity);
    entity.NotifyComponentModified<SnowEngine::DirectionalLightComponent>();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetPointLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_PointLightData *outData) {
    if (!outData) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::PointLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    const auto &l =
        entity.GetComponent<SnowEngine::PointLightComponent>().Light;
    outData->Position = ToC(l.Position);
    outData->Color = ToC(l.Color);
    outData->Radius = l.Radius;
    outData->Intensity = l.Intensity;
    outData->Falloff = l.Falloff;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetPointLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_PointLightData *data) {
    if (!data) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::PointLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    auto &l = entity.GetComponent<SnowEngine::PointLightComponent>().Light;
    l.Position = FromC(data->Position);
    l.Color = FromC(data->Color);
    l.Radius = std::max(0.01f, data->Radius);
    l.Intensity = std::max(0.0f, data->Intensity);
    l.Falloff = std::max(0.01f, data->Falloff);
    entity.NotifyComponentModified<SnowEngine::PointLightComponent>();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetSpotLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_SpotLightData *outData) {
    if (!outData) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::SpotLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    const auto &l = entity.GetComponent<SnowEngine::SpotLightComponent>().Light;
    outData->Position = ToC(l.Position);
    outData->Direction = ToC(l.Direction);
    outData->Color = ToC(l.Color);
    outData->InnerCutoffDegrees =
        glm::degrees(std::acos(std::clamp(l.InnerCutoff, -1.0f, 1.0f)));
    outData->OuterCutoffDegrees =
        glm::degrees(std::acos(std::clamp(l.OuterCutoff, -1.0f, 1.0f)));
    outData->Intensity = l.Intensity;
    outData->Radius = l.Radius;
    outData->Falloff = l.Falloff;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetSpotLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_SpotLightData *data) {
    if (!data) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    SnowEngine::Scene *scene = nullptr;
    entt::entity handle = entt::null;
    const auto res = ResolveEntity(engine, entityId, scene, handle);
    if (res != SE_OK) {
        return res;
    }
    SnowEngine::Entity entity = scene->GetEntity(handle);
    if (!entity.HasComponent<SnowEngine::SpotLightComponent>()) {
        return SE_ERROR_NOT_FOUND;
    }
    auto &l = entity.GetComponent<SnowEngine::SpotLightComponent>().Light;
    l.Position = FromC(data->Position);
    const vec3 dir = FromC(data->Direction);
    const f32 len = glm::length(dir);
    if (len > 1e-5f) {
        l.Direction = dir / len;
    }
    l.Color = FromC(data->Color);
    const f32 innerDeg = std::clamp(data->InnerCutoffDegrees, 0.0f, 89.0f);
    const f32 outerDeg = std::clamp(data->OuterCutoffDegrees, innerDeg, 89.5f);
    l.InnerCutoff = glm::cos(glm::radians(innerDeg));
    l.OuterCutoff = glm::cos(glm::radians(outerDeg));
    l.Intensity = std::max(0.0f, data->Intensity);
    l.Radius = std::max(0.01f, data->Radius);
    l.Falloff = std::max(0.01f, data->Falloff);
    entity.NotifyComponentModified<SnowEngine::SpotLightComponent>();
    return SE_OK;
}

/* ── Assets ─────────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetImportModel(
    SnowEngine_Engine *engine, const char *sourcePath,
    const char *optionalName, char *outManifestPath,
    uint32_t outManifestPathSize) {
    if (!engine || !engine->project) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!sourcePath || !*sourcePath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    SnowEngine::ModelImportOptions options;
    if (optionalName && *optionalName) {
        options.Name = optionalName;
    }

    const SnowEngine::ModelImportResult result =
        SnowEngine::AssetImporter::ImportModel(
            std::filesystem::path(sourcePath), engine->project->RootPath(),
            options);
    if (!result.Success) {
        LOG_ERROR("AssetImportModel failed: {}", result.Error);
        return SE_ERROR_IO;
    }

    if (outManifestPath && outManifestPathSize > 0) {
        CopyStringToFixed(outManifestPath, outManifestPathSize,
                          result.ManifestPath.generic_string());
    }
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetReimportModel(
    SnowEngine_Engine *engine, const char *manifestPath) {
    if (!engine || !engine->app) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    if (!manifestPath || !*manifestPath) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::filesystem::path resolved(manifestPath);
    if (!resolved.is_absolute() && engine->project) {
        resolved = (engine->project->RootPath() / resolved).lexically_normal();
    }

    engine->app->WaitGpuIdle();
    const SnowEngine::ModelImportResult result =
        SnowEngine::AssetImporter::ReimportModel(resolved);
    if (!result.Success) {
        LOG_ERROR("AssetReimportModel failed: {}", result.Error);
        return SE_ERROR_IO;
    }

    SnowEngine::AssetLoader::ReloadModel(resolved.string());
    return SE_OK;
}

/* ── Graphics Settings & Telemetry ──────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetSettings(
    SnowEngine_Engine *engine, SnowEngine_RenderSettings *outSettings) {
    if (!engine || !engine->graphics || !outSettings) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outSettings, 0, sizeof(*outSettings));

    const auto &sky = engine->graphics->GetSkySettings();
    const auto bloom = engine->graphics->GetBloomSettings();
    const auto comp = engine->graphics->GetCompositeSettings();

    outSettings->SunPosition = ToC(sky.SunPosition);
    outSettings->SunIntensity = sky.SunIntensity;
    outSettings->SkyTime = sky.Time;
    outSettings->BloomThreshold = bloom.Threshold;
    outSettings->BloomRadius = bloom.Radius;
    outSettings->BloomIntensity = comp.BloomIntensity;
    outSettings->Exposure = comp.Exposure;
    outSettings->DebugView = comp.DebugView;
    outSettings->MotionScale = comp.MotionScale;
    outSettings->ShowAO = comp.ShowAOMetalnessRoughness.x;
    outSettings->ShowMetalness = comp.ShowAOMetalnessRoughness.y;
    outSettings->ShowRoughness = comp.ShowAOMetalnessRoughness.z;
    outSettings->ShadowSplitLambda =
        engine->graphics->GetShadowMapping()
            ? engine->graphics->GetShadowMapping()->GetSplitLambda()
            : 0.95f;
    outSettings->GpuCullingEnabled =
        engine->graphics->IsGpuCullingEnabled() ? 1u : 0u;
    outSettings->OcclusionCullingEnabled =
        engine->graphics->IsOcclusionCullingEnabled() ? 1u : 0u;
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsSetSettings(
    SnowEngine_Engine *engine, const SnowEngine_RenderSettings *settings) {
    if (!engine || !engine->graphics || !settings) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    SnowEngine::SkySettings sky = engine->graphics->GetSkySettings();
    const vec3 sunPos = FromC(settings->SunPosition);
    const f32 sunLen = glm::length(sunPos);
    sky.SunPosition =
        sunLen > 1e-5f ? (sunPos / sunLen) : vec3(0.0f, 1.0f, 0.0f);
    sky.SunIntensity = std::max(0.0f, settings->SunIntensity);
    sky.Time = std::max(0.0f, settings->SkyTime);
    engine->graphics->SetSkySettings(sky);

    SnowEngine::BloomSettings bloom;
    bloom.Threshold = std::max(0.0f, settings->BloomThreshold);
    bloom.Radius = std::max(0.0f, settings->BloomRadius);
    engine->graphics->SetBloomSettings(bloom);

    SnowEngine::CompositeSettings comp =
        engine->graphics->GetCompositeSettings();
    comp.BloomIntensity = std::max(0.0f, settings->BloomIntensity);
    comp.Exposure = std::max(0.0f, settings->Exposure);
    comp.DebugView = std::clamp(
        settings->DebugView, 0,
        static_cast<int32_t>(SnowEngine::CompositeDebugView::Indirect));
    comp.MotionScale = std::max(0.0f, settings->MotionScale);
    comp.ShowAOMetalnessRoughness =
        ivec3{settings->ShowAO ? 1 : 0, settings->ShowMetalness ? 1 : 0,
              settings->ShowRoughness ? 1 : 0};
    engine->graphics->SetCompositeSettings(comp);

    if (engine->graphics->GetShadowMapping()) {
        engine->graphics->GetShadowMapping()->SetSplitLambda(
            std::clamp(settings->ShadowSplitLambda, 0.0f, 1.0f));
    }

    engine->graphics->SetGpuCullingEnabled(settings->GpuCullingEnabled != 0);
    engine->graphics->SetOcclusionCullingEnabled(
        settings->OcclusionCullingEnabled != 0);
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetPerformanceStats(
    SnowEngine_Engine *engine, SnowEngine_PerformanceStats *outStats) {
    if (!engine || !engine->graphics || !outStats) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outStats, 0, sizeof(*outStats));

    auto &profiler = SnowEngine::Profiler::Get();
    outStats->GpuWaitMs = profiler.GetElapsed("GPU wait") * 1000.0f;
    outStats->GlobalUpdateMs = profiler.GetElapsed("Global Update") * 1000.0f;
    outStats->GlobalRenderMs = profiler.GetElapsed("Global Render") * 1000.0f;
    outStats->GraphicsUpdateMs =
        profiler.GetElapsed("Graphics Update") * 1000.0f;
    outStats->GraphicsRenderMs =
        profiler.GetElapsed("Graphics Render") * 1000.0f;

    outStats->GpuCullingEnabled =
        engine->graphics->IsGpuCullingEnabled() ? 1u : 0u;
    outStats->OcclusionCullingEnabled =
        engine->graphics->IsOcclusionCullingEnabled() ? 1u : 0u;

    const auto &stats = engine->graphics->GetRenderStats();
    outStats->MainView = ToC(stats.MainView);
    outStats->Prepass = ToC(stats.Prepass);
    outStats->Shadows = ToC(stats.Shadows);
    outStats->TotalVerticesDrawn = stats.TotalVerticesDrawn;
    outStats->TotalInstancesDrawn = stats.TotalInstancesDrawn;
    outStats->TotalMeshletsDrawn = stats.TotalMeshletsDrawn;
    return SE_OK;
}
