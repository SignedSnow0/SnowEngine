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

#include "Api/EditorCamera.h"
#include "Api/FrameMailbox.h"
#include "Core/Application.h"
#include "Core/Assets/AssetImporter.h"
#include "Core/Assets/AssetLoader.h"
#include "Core/Assets/AssetManifest.h"
#include "Core/Assets/MaterialManifest.h"
#include "Core/Components.h"
#include "Core/EnginePaths.h"
#include "Core/ICamera.h"
#include "Core/Logger.h"
#include "Core/Project.h"
#include "Core/Scene.h"
#include "Core/TransformPropagationSystem.h"
#include "Graphics/Graphics.h"
#include "Graphics/Material.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Texture.h"

namespace {
constexpr uint32_t kMaxViewportDimension = 16384u;
constexpr uint32_t kDefaultFramesInFlight = 2u;

constexpr uint32_t kMinFramesInFlight = 2u;
constexpr uint32_t kMaxFramesInFlight = 4u;

std::mutex g_instanceMutex;
std::atomic<bool> g_instanceExists{false};

bool IsValidViewport(uint32_t width, uint32_t height) {
    return width > 0 && height > 0 && width <= kMaxViewportDimension &&
           height <= kMaxViewportDimension;
}

std::filesystem::path PathFromUtf8(const char *utf8) {
    if (!utf8 || !*utf8) {
        return {};
    }
    const std::u8string_view u8sv(reinterpret_cast<const char8_t *>(utf8));
    return std::filesystem::path(u8sv);
}

std::filesystem::path PathFromUtf8(const std::string &utf8) {
    if (utf8.empty()) {
        return {};
    }
    const std::u8string_view u8sv(
        reinterpret_cast<const char8_t *>(utf8.data()), utf8.size());
    return std::filesystem::path(u8sv);
}

const char *ResultToString(SnowEngine_Result result) {
    switch (result) {
    case SE_OK:
        return "ok";
    case SE_NO_FRAME:
        return "no frame available";
    case SE_ERROR_INVALID_ARGUMENT:
        return "invalid argument";
    case SE_ERROR_NOT_INITIALIZED:
        return "not initialized";
    case SE_ERROR_ALREADY_EXISTS:
        return "already exists";
    case SE_ERROR_UNSUPPORTED:
        return "unsupported";
    case SE_ERROR_OUT_OF_MEMORY:
        return "out of memory";
    case SE_ERROR_DEVICE:
        return "device error";
    case SE_ERROR_INTERNAL:
        return "internal error";
    case SE_ERROR_NOT_FOUND:
        return "not found";
    case SE_ERROR_IO:
        return "io error";
    case SE_ERROR_BUFFER_TOO_SMALL:
        return "buffer too small";
    }
    return "unknown error";
}

// Writes a UTF-8 string using the shared out-string convention:
//   - buffer == NULL queries the required size (including NUL) in *inOutSize
//   - buffer != NULL with insufficient capacity returns
//     SE_ERROR_BUFFER_TOO_SMALL and writes the required size to *inOutSize
SnowEngine_Result WriteStringOut(char *buffer, uint32_t *inOutSize,
                                 const std::string &value) {
    if (!inOutSize) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    const uint32_t required = static_cast<uint32_t>(value.size() + 1);
    if (!buffer) {
        *inOutSize = required;
        return SE_OK;
    }
    if (*inOutSize < required) {
        *inOutSize = required;
        return SE_ERROR_BUFFER_TOO_SMALL;
    }
    if (!value.empty()) {
        std::memcpy(buffer, value.data(), value.size());
    }
    buffer[value.size()] = '\0';
    *inOutSize = required;
    return SE_OK;
}

void CopyStringToFixed(char *dst, size_t dstSize, const std::string &src) {
    if (!dst || dstSize == 0) {
        return;
    }
    size_t copyLen = std::min(src.size(), dstSize - 1);
    if (copyLen < src.size()) {
        // Avoid cutting a multi-byte UTF-8 sequence mid-codepoint.
        while (copyLen > 0 &&
               (static_cast<unsigned char>(src[copyLen]) & 0xC0u) == 0x80u) {
            --copyLen;
        }
    }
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
        .AlphaMode = static_cast<uint32_t>(s.AlphaMode),
        .AlphaCutoff = s.AlphaCutoff,
        .Opacity = s.Opacity,
        .IOR = s.IOR,
        .DoubleSided = s.DoubleSided ? 1u : 0u,
    };
}

SnowEngine::MaterialSettings FromC(const SnowEngine_MaterialSettings &s) {
    SnowEngine::MaterialSettings out;
    out.Color = FromC(s.Color);
    out.MetallicFactor = s.MetallicFactor;
    out.EmissiveColor = FromC(s.EmissiveColor);
    out.RoughnessFactor = s.RoughnessFactor;
    out.EmissiveFactor = s.EmissiveFactor;
    out.AlphaMode = static_cast<SnowEngine::AlphaMode>(
        std::min<uint32_t>(s.AlphaMode, 2u));
    out.AlphaCutoff = std::clamp(s.AlphaCutoff, 0.0f, 1.0f);
    out.Opacity = std::clamp(s.Opacity, 0.0f, 1.0f);
    out.IOR = std::clamp(s.IOR > 0.0f ? s.IOR : 1.5f, 1.0f, 3.0f);
    out.DoubleSided = s.DoubleSided != 0u;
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

std::string GetTexturePathFromMaterial(const SnowEngine::Material &material,
                                       const std::string &bindingName) {
    const auto &paths = material.GetBoundTexturePaths();
    auto it = paths.find(bindingName);
    return it != paths.end() ? it->second : std::string{};
}

SnowEngine::MaterialSettings
ResolveMaterialBaseSettings(const std::filesystem::path &basePath) {
    // Walk up any chain of .instance.yaml files to compute the effective
    // inherited settings from the root .material.yaml.
    std::vector<SnowEngine::MaterialSettingsOverride> overrides;
    std::filesystem::path current = basePath;
    for (int depth = 0; depth < 16 && !current.empty(); ++depth) {
        const auto kind = SnowEngine::ClassifyAsset(current);
        if (kind == SnowEngine::AssetKind::MaterialManifest) {
            SnowEngine::MaterialSettings result{};
            if (auto base = SnowEngine::LoadMaterialManifest(current)) {
                result = base->Settings;
            }
            for (auto it = overrides.rbegin(); it != overrides.rend(); ++it) {
                result = SnowEngine::ApplyMaterialSettingsOverride(result, *it);
            }
            return result;
        }
        if (kind == SnowEngine::AssetKind::MaterialInstance) {
            auto parentInst = SnowEngine::LoadMaterialInstanceManifest(current);
            if (!parentInst) {
                break;
            }
            overrides.push_back(parentInst->Settings);
            current = parentInst->BasePath();
            continue;
        }
        break;
    }
    return SnowEngine::MaterialSettings{};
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
        const SnowEngine::MaterialSettings baseSettings =
            ResolveMaterialBaseSettings(inst->BasePath());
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
        auto it =
            std::find_if(list.begin(), list.end(),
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
            manifestPath, PathFromUtf8(texturePath));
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

struct SnowEngine_Engine {
    SnowEngine::SceneResizedEvent resizedEvent;
    SnowEngine::Graphics *graphics{nullptr};
    std::shared_ptr<SnowEngine::Api::EditorCamera> camera;
    std::shared_ptr<SnowEngine::Scene> defaultScene;
    std::unique_ptr<SnowEngine::Project> project;

    uint32_t framesInFlight{kDefaultFramesInFlight};
    uint32_t viewportWidth{0};
    uint32_t viewportHeight{0};
    uint32_t currentFrameIndex{0};
    uint64_t nextFrameId{0};
    double elapsedSeconds{0.0};

    SnowEngine::Api::FrameMailbox mailbox;

    // Materials modified in memory (e.g. via inspector sliders) that have not
    // yet been written back to their .material.yaml / .instance.yaml manifest.
    // Flushed automatically when SnowEngine_ProjectSave runs.
    std::unordered_map<std::string, SnowEngine::Asset<SnowEngine::Material>>
        dirtyMaterials;

    std::string lastError;
    std::mutex errorMutex;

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
void RecordLastError(SnowEngine_Engine *engine, const std::string &message) {
    if (!engine) {
        return;
    }
    std::lock_guard<std::mutex> lock(engine->errorMutex);
    engine->lastError = message;
}

void ClearLastError(SnowEngine_Engine *engine) {
    if (!engine) {
        return;
    }
    std::lock_guard<std::mutex> lock(engine->errorMutex);
    engine->lastError.clear();
}

template <typename Fn>
SnowEngine_Result GuardApi(const char *fnName, SnowEngine_Engine *engine,
                           Fn &&fn) noexcept {
    try {
        const SnowEngine_Result result = fn();
        if (result == SE_OK || result == SE_NO_FRAME) {
            ClearLastError(engine);
        } else {
            RecordLastError(engine, std::string(fnName) + ": " +
                                        ResultToString(result));
        }
        return result;
    } catch (const std::bad_alloc &) {
        LOG_ERROR("{}: out of memory", fnName);
        RecordLastError(engine, std::string(fnName) + ": out of memory");
        return SE_ERROR_OUT_OF_MEMORY;
    } catch (const std::exception &e) {
        LOG_ERROR("{}: unhandled exception: {}", fnName, e.what());
        RecordLastError(engine,
                        std::string(fnName) + ": " + std::string(e.what()));
        return SE_ERROR_INTERNAL;
    } catch (...) {
        LOG_ERROR("{}: unknown exception", fnName);
        RecordLastError(engine, std::string(fnName) + ": unknown exception");
        return SE_ERROR_INTERNAL;
    }
}

SnowEngine_Result ResolveEntity(SnowEngine_Engine *engine, uint32_t entityId,
                                SnowEngine::Scene *&outScene,
                                SnowEngine::Entity &outEntity) {
    if (!engine || !SnowEngine::Application::Get()) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    auto scene = engine->GetActiveScene();
    if (!scene) {
        return SE_ERROR_NOT_INITIALIZED;
    }
    SnowEngine::Entity entity = scene->GetEntity(entityId);
    if (!entity.IsValid()) {
        return SE_ERROR_NOT_FOUND;
    }
    outScene = scene.get();
    outEntity = entity;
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

uint32_t CountMaterialSlots(const SnowEngine::Asset<SnowEngine::Model> &model) {
    if (!model.IsValid()) {
        return 0;
    }

    uint32_t count = 0;
    for (const auto &mat : model->Materials()) {
        if (mat.IsValid()) {
            ++count;
        }
    }
    for (const auto &child : model->Children()) {
        count += CountMaterialSlots(child);
    }
    return count;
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
        CopyStringToFixed(info.BaseManifestPath, sizeof(info.BaseManifestPath),
                          mat->BaseManifestPath());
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
        SnowEngine::EnginePaths::SetEngineAssetsRoot(
            PathFromUtf8(config->EngineAssetsRoot));
    }

    const bool enableValidation =
        (config->Flags & SE_ENGINE_FLAG_VALIDATION) != 0;

    try {
        if (!SnowEngine::Application::Initialize(
                uvec2{config->InitialWidth, config->InitialHeight},
                framesInFlight, enableValidation)) {
            SnowEngine::Application::Shutdown();
            SnowEngine::EnginePaths::Reset();
            return SE_ERROR_DEVICE;
        }

        engine->camera = std::make_shared<SnowEngine::Api::EditorCamera>();
        engine->camera->SetExtent(
            uvec2{config->InitialWidth, config->InitialHeight});

        engine->graphics = new SnowEngine::Graphics(&engine->resizedEvent);
        engine->graphics->SetCamera(engine->camera);
        SnowEngine::Application::Get()->AddSystem(engine->graphics);

        engine->defaultScene = std::make_shared<SnowEngine::Scene>();
        SnowEngine::Application::Get()->SetActiveScene(engine->defaultScene);
    } catch (const std::exception &e) {
        LOG_ERROR("SnowEngine_EngineCreate: unhandled exception: {}", e.what());
        if (SnowEngine::Application::Get()) {
            SnowEngine::Application::Shutdown();
        }
        SnowEngine::EnginePaths::Reset();
        return SE_ERROR_INTERNAL;
    } catch (...) {
        LOG_ERROR("SnowEngine_EngineCreate: unknown exception");
        if (SnowEngine::Application::Get()) {
            SnowEngine::Application::Shutdown();
            SnowEngine::Application::Get().reset();
        }
        SnowEngine::EnginePaths::Reset();
        return SE_ERROR_INTERNAL;
    }

    g_instanceExists.store(true);
    *out_engine = engine.release();
    return SE_OK;
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_EngineDestroy(SnowEngine_Engine *engine) {
    if (!engine) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    try {
        std::lock_guard<std::mutex> lock(g_instanceMutex);
        SnowEngine::Logger::SetCallback(nullptr);

        // Drain all in-flight GPU work before releasing scenes, materials,
        // meshes, and readback images, while the render device is still alive.
        if (SnowEngine::Application::Get()) {
            SnowEngine::Application::Get()->WaitGpuIdle();
        }

        engine->dirtyMaterials.clear();
        engine->mailbox.ClearPending();
        engine->project.reset();
        engine->defaultScene.reset();

        if (SnowEngine::Application::Get()) {
            SnowEngine::Application::Get()->Shutdown();
            SnowEngine::Application::Get().reset();
        }
        engine->graphics = nullptr;
        engine->camera.reset();
        SnowEngine::EnginePaths::Reset();

        delete engine;
        g_instanceExists.store(false);
        return SE_OK;
    } catch (const std::exception &e) {
        LOG_ERROR("SnowEngine_EngineDestroy: unhandled exception: {}",
                  e.what());
        g_instanceExists.store(false);
        return SE_ERROR_INTERNAL;
    } catch (...) {
        LOG_ERROR("SnowEngine_EngineDestroy: unknown exception");
        g_instanceExists.store(false);
        return SE_ERROR_INTERNAL;
    }
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SetViewport(
    SnowEngine_Engine *engine, uint32_t width, uint32_t height) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get()) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!IsValidViewport(width, height)) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        engine->mailbox.Invalidate();

        engine->viewportWidth = width;
        engine->viewportHeight = height;

        SnowEngine::Application::Get()->SetViewportExtent(uvec2{width, height});
        if (engine->camera) {
            engine->camera->SetExtent(uvec2{width, height});
        }

        engine->resizedEvent.Invoke(uvec2{width, height});
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_Step(SnowEngine_Engine *engine,
                                                 float dt_seconds) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!std::isfinite(dt_seconds) || dt_seconds < 0.0f) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        const float dt = std::min(dt_seconds, 0.1f);
        const uint32_t frameCount = std::max(1u, engine->framesInFlight);
        const uint32_t frameIndex = engine->currentFrameIndex % frameCount;

        // Wait for this slot's previous submission to complete on the GPU, then
        // harvest its completed pipelined readback into the mailbox.
        SnowEngine::Application::Get()->WaitForFrame(frameIndex);
        engine->mailbox.HarvestCompleted(frameIndex);

        // Record the new frame plus its composite readback copy into the same
        // command buffer and submit asynchronously with frameIndex's fence.
        std::shared_ptr<SnowEngine::Image> composite;
        b8 readbackRecorded = false;
        SnowEngine::Application::Get()->Step(
            frameIndex, dt,
            [&](const std::shared_ptr<SnowEngine::CommandBuffer> &cmd) {
                composite =
                    engine->graphics->GetFinalCompositeImage(frameIndex);
                if (composite) {
                    readbackRecorded = composite->RecordReadback(cmd);
                }
            },
            false);

        engine->elapsedSeconds += static_cast<double>(dt);
        const uint64_t frameId = ++engine->nextFrameId;

        if (readbackRecorded && composite) {
            const uvec2 extent = composite->GetExtent();
            if (IsValidViewport(extent.x, extent.y)) {
                engine->mailbox.TrackPending(frameIndex, frameCount,
                                             std::move(composite), extent.x,
                                             extent.y, frameId);
            }
        }

        // Non-blocking harvest of any other in-flight slot whose GPU fence has
        // already signaled so completed frames are published with minimal
        // display latency (kept on the render thread for Vulkan fence safety).
        if (auto cmd = SnowEngine::Application::Get()->GetCommandBuffer()) {
            engine->mailbox.HarvestAnyReady(frameIndex, [&](uint32_t fi) {
                return cmd->IsFrameComplete(fi);
            });
        }

        engine->currentFrameIndex = (frameIndex + 1u) % frameCount;

        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_TryAcquireFrame(
    SnowEngine_Engine *engine, SnowEngine_FrameView *out_frame) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !out_frame) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        return engine->mailbox.TryAcquire(out_frame);
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_ReleaseFrame(SnowEngine_Engine *engine, uint64_t leaseId) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        return engine->mailbox.Release(leaseId);
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_SetLogCallback(SnowEngine_Engine *engine,
                          SnowEngine_LogCallback callback, void *userData) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_GetLastError(
    SnowEngine_Engine *engine, char *buffer, uint32_t *inOutSize) {
    if (!engine || !inOutSize) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    try {
        std::string message;
        {
            std::lock_guard<std::mutex> lock(engine->errorMutex);
            message = engine->lastError;
        }
        // Intentionally not routed through GuardApi: querying the last error
        // (including buffer-too-small retries) must not overwrite it.
        return WriteStringOut(buffer, inOutSize, message);
    } catch (const std::bad_alloc &) {
        return SE_ERROR_OUT_OF_MEMORY;
    } catch (...) {
        return SE_ERROR_INTERNAL;
    }
}

/* ── Project & Multi-Scene Management ───────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectCreate(
    SnowEngine_Engine *engine, const char *directoryPath, const char *name) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics ||
            !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!directoryPath || !*directoryPath) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        std::string error;
        auto project = SnowEngine::Project::Create(
            PathFromUtf8(directoryPath), name ? std::string(name) : "", error);
        if (!project) {
            LOG_ERROR("ProjectCreate failed: {}", error);
            return SE_ERROR_IO;
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        engine->dirtyMaterials.clear();
        engine->project = std::move(project);
        SnowEngine::Application::Get()->SetActiveScene(
            engine->project->ActiveScene());
        engine->project->ApplyActiveSceneState(engine->graphics,
                                               engine->camera->GetState());
        engine->camera->SetExtent(
            uvec2{engine->viewportWidth, engine->viewportHeight});
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_ProjectLoad(SnowEngine_Engine *engine, const char *directoryPath) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics ||
            !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!directoryPath || !*directoryPath) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        engine->dirtyMaterials.clear();

        std::string error;
        auto project =
            SnowEngine::Project::Load(PathFromUtf8(directoryPath), error);
        if (!project) {
            LOG_ERROR("ProjectLoad failed: {}", error);
            return SE_ERROR_IO;
        }

        engine->project = std::move(project);
        SnowEngine::Application::Get()->SetActiveScene(
            engine->project->ActiveScene());
        engine->project->ApplyActiveSceneState(engine->graphics,
                                               engine->camera->GetState());
        engine->camera->SetExtent(
            uvec2{engine->viewportWidth, engine->viewportHeight});
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_ProjectSave(SnowEngine_Engine *engine) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics ||
            !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!engine->project) {
            return SE_ERROR_NOT_FOUND;
        }

        // Flush all modified material manifests / instances before saving the
        // project file so Ctrl+S persists every inspector material edit.
        for (auto it = engine->dirtyMaterials.begin();
             it != engine->dirtyMaterials.end();) {
            const auto &mat = it->second;
            if (!mat.IsValid() || mat->ManifestPath().empty()) {
                it = engine->dirtyMaterials.erase(it);
                continue;
            }
            if (!SaveMaterialManifestSettingsToDisk(
                    PathFromUtf8(mat->ManifestPath()),
                    mat->GetMaterialSettings())) {
                LOG_ERROR("ProjectSave failed to save material manifest: {}",
                          mat->ManifestPath());
                return SE_ERROR_IO;
            }
            it = engine->dirtyMaterials.erase(it);
        }

        std::string error;
        if (!engine->project->Save(engine->graphics, engine->camera->GetState(),
                                   error)) {
            LOG_ERROR("ProjectSave failed: {}", error);
            return SE_ERROR_IO;
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_ProjectClose(SnowEngine_Engine *engine) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get()) {
            return SE_ERROR_NOT_INITIALIZED;
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        engine->dirtyMaterials.clear();
        engine->project.reset();
        engine->defaultScene = std::make_shared<SnowEngine::Scene>();
        SnowEngine::Application::Get()->SetActiveScene(engine->defaultScene);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectGetInfo(
    SnowEngine_Engine *engine, SnowEngine_ProjectInfo *outInfo) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetInfo(
    SnowEngine_Engine *engine, uint32_t index, SnowEngine_SceneInfo *outInfo) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !outInfo) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        std::memset(outInfo, 0, sizeof(*outInfo));

        auto countEntities =
            [](const std::shared_ptr<SnowEngine::Scene> &scene) {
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
            CopyStringToFixed(outInfo->Name, sizeof(outInfo->Name),
                              "Default Scene");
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
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_SceneCreate(SnowEngine_Engine *engine, const char *name,
                       uint32_t flags, uint32_t *outIndex) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics ||
            !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!engine->project) {
            return SE_ERROR_NOT_FOUND;
        }

        const uint32_t newIdx =
            engine->project->AddScene(name ? std::string(name) : "");
        if ((flags & SE_SCENE_ACTIVATE) != 0) {
            engine->project->SetActiveScene(newIdx, engine->graphics,
                                            engine->camera->GetState());
            engine->camera->SetExtent(
                uvec2{engine->viewportWidth, engine->viewportHeight});
        }
        if (outIndex) {
            *outIndex = newIdx;
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_SceneSetActive(SnowEngine_Engine *engine, uint32_t index) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get() || !engine->graphics ||
            !engine->camera) {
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneRename(
    SnowEngine_Engine *engine, uint32_t index, const char *name) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !name || !*name) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        if (!engine->project) {
            return SE_ERROR_NOT_FOUND;
        }
        return engine->project->RenameScene(index, name) ? SE_OK
                                                         : SE_ERROR_NOT_FOUND;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_SceneDelete(SnowEngine_Engine *engine, uint32_t index) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
    });
}

/* ── Editor Camera ──────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetState(
    SnowEngine_Engine *engine, SnowEngine_CameraState *outState) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraSetState(
    SnowEngine_Engine *engine, const SnowEngine_CameraState *state) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
        engine->camera->SetClipPlanes(state->NearPlane, state->FarPlane);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_CameraOrbit(SnowEngine_Engine *engine, float deltaX, float deltaY) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        engine->camera->Orbit(deltaX, deltaY);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraPan(SnowEngine_Engine *engine,
                                                      float deltaX,
                                                      float deltaY) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        engine->camera->Pan(deltaX, deltaY);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_CameraZoom(SnowEngine_Engine *engine, float delta) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        engine->camera->Zoom(delta);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraFocus(
    SnowEngine_Engine *engine, SnowEngine_Vec3 target, float distance) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->camera) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        engine->camera->Focus(FromC(target), distance);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetMatrices(
    SnowEngine_Engine *engine, SnowEngine_CameraMatrices *outMatrices) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->camera || !outMatrices) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        const mat4 view = engine->camera->GetViewMatrix();
        const mat4 proj = engine->camera->GetProjectionMatrix();
        std::memcpy(outMatrices->View, glm::value_ptr(view),
                    sizeof(float) * 16);
        std::memcpy(outMatrices->Projection, glm::value_ptr(proj),
                    sizeof(float) * 16);
        outMatrices->Position = ToC(engine->camera->GetPosition());
        outMatrices->Padding = 0.0f;
        return SE_OK;
    });
}

/* ── Scene Entities & Components ────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetEntities(
    SnowEngine_Engine *engine, SnowEngine_EntityInfo *outEntities,
    uint32_t *inOutCount) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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
                info.Id = entity.GetId();
                info.ComponentMask = BuildComponentMask(entity);
                info.Visible = tag.Visible ? 1u : 0u;
                info.ParentId = SNOWENGINE_INVALID_ENTITY_ID;
                if (entity.HasComponent<SnowEngine::RelationshipComponent>()) {
                    const auto &parent =
                        entity.GetComponent<SnowEngine::RelationshipComponent>()
                            .Parent;
                    if (parent && parent->IsValid()) {
                        info.ParentId = parent->GetId();
                    }
                }
                CopyStringToFixed(info.Tag, sizeof(info.Tag), tag.Tag);
                items.push_back(info);
            });

        // Keep deterministic ordering by EnTT entity id (ascending creation
        // order).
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreate(
    SnowEngine_Engine *engine, const char *tag, uint32_t *outEntityId) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get()) {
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
            *outEntityId = entity.GetId();
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntityDestroy(SnowEngine_Engine *engine, uint32_t entityId) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        scene->RemoveEntity(entity);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityDuplicate(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t *outNewEntityId) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity src;
        const auto res = ResolveEntity(engine, entityId, scene, src);
        if (res != SE_OK) {
            return res;
        }

        auto duplicateSubtree =
            [&](auto &self, SnowEngine::Entity source,
                SnowEngine::Entity targetParent, bool isRoot) -> SnowEngine::Entity {
            SnowEngine::Entity dst = scene->CreateEntity();

            if (source.HasComponent<SnowEngine::TagComponent>()) {
                const auto &srcTag =
                    source.GetComponent<SnowEngine::TagComponent>();
                dst.AddComponent<SnowEngine::TagComponent>(
                    isRoot ? (srcTag.Tag + " Copy") : srcTag.Tag,
                    srcTag.Visible);
            } else {
                dst.AddComponent<SnowEngine::TagComponent>(
                    isRoot ? "Entity Copy" : "Entity", true);
            }

            if (source.HasComponent<SnowEngine::TransformComponent>()) {
                dst.AddComponent<SnowEngine::TransformComponent>(
                    source.GetComponent<SnowEngine::TransformComponent>());
            }

            if (source.HasComponent<SnowEngine::ModelComponent>()) {
                const auto &srcModel =
                    source.GetComponent<SnowEngine::ModelComponent>();
                SnowEngine::Asset<SnowEngine::Model> model = srcModel.Model;
                if (!srcModel.MaterialOverrides.empty() && model.IsValid()) {
                    model = SnowEngine::AssetLoader::CloneModelShell(model);
                }
                auto &dstModel = dst.AddComponent<SnowEngine::ModelComponent>(
                    model, srcModel.Path);
                dstModel.MaterialOverrides = srcModel.MaterialOverrides;
                if (!dstModel.MaterialOverrides.empty()) {
                    SnowEngine::Project::ApplyEntityMaterialOverrides(
                        engine->GetProjectRoot(), dstModel);
                }
            }

            if (engine->graphics) {
                auto &lm = engine->graphics->GetLightManager();
                if (source.HasComponent<SnowEngine::DirectionalLightComponent>()) {
                    const auto &srcLight =
                        source.GetComponent<SnowEngine::DirectionalLightComponent>();
                    dst.AddComponent<SnowEngine::DirectionalLightComponent>(
                        lm.AddDirectionalLight(srcLight.Light));
                }
                if (source.HasComponent<SnowEngine::PointLightComponent>()) {
                    const auto &srcLight =
                        source.GetComponent<SnowEngine::PointLightComponent>();
                    dst.AddComponent<SnowEngine::PointLightComponent>(
                        lm.AddPointLight(srcLight.Light));
                }
                if (source.HasComponent<SnowEngine::SpotLightComponent>()) {
                    const auto &srcLight =
                        source.GetComponent<SnowEngine::SpotLightComponent>();
                    dst.AddComponent<SnowEngine::SpotLightComponent>(
                        lm.AddSpotLight(srcLight.Light));
                }
            }

            if (targetParent.IsValid()) {
                scene->SetParent(dst, targetParent);
            }

            if (source.HasComponent<SnowEngine::RelationshipComponent>()) {
                std::vector<SnowEngine::Entity> children;
                const auto &rel =
                    source.GetComponent<SnowEngine::RelationshipComponent>();
                if (rel.FirstChild) {
                    SnowEngine::Entity curr = *rel.FirstChild;
                    u32 guard = 0;
                    while (curr.IsValid() && guard++ < 65536) {
                        children.push_back(curr);
                        if (curr.HasComponent<SnowEngine::RelationshipComponent>()) {
                            const auto &cRel = curr.GetComponent<
                                SnowEngine::RelationshipComponent>();
                            curr = cRel.NextSibling ? *cRel.NextSibling
                                                    : SnowEngine::Entity{};
                        } else {
                            break;
                        }
                    }
                }
                for (auto it = children.rbegin(); it != children.rend(); ++it) {
                    self(self, *it, dst, false);
                }
            }

            return dst;
        };

        SnowEngine::Entity srcParent;
        if (src.HasComponent<SnowEngine::RelationshipComponent>()) {
            const auto &parent =
                src.GetComponent<SnowEngine::RelationshipComponent>().Parent;
            if (parent && parent->IsValid()) {
                srcParent = *parent;
            }
        }

        SnowEngine::Entity dst =
            duplicateSubtree(duplicateSubtree, src, srcParent, true);
        SnowEngine::TransformPropagationSystem::Propagate(*scene);

        if (outNewEntityId) {
            *outNewEntityId = dst.GetId();
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetTag(
    SnowEngine_Engine *engine, uint32_t entityId, const char *tag) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!tag) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::TagComponent>()) {
            entity.AddComponent<SnowEngine::TagComponent>(tag, true);
        } else {
            entity.GetComponent<SnowEngine::TagComponent>().Tag = tag;
            entity.NotifyComponentModified<SnowEngine::TagComponent>();
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetVisible(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t visible) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::TagComponent>()) {
            entity.AddComponent<SnowEngine::TagComponent>("Entity",
                                                          visible != 0);
        } else {
            entity.GetComponent<SnowEngine::TagComponent>().Visible =
                (visible != 0);
            entity.NotifyComponentModified<SnowEngine::TagComponent>();
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetParent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t parentId) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity child;
        const auto res = ResolveEntity(engine, entityId, scene, child);
        if (res != SE_OK) {
            return res;
        }

        if (parentId == SNOWENGINE_INVALID_ENTITY_ID) {
            scene->Unparent(child);
            SnowEngine::TransformPropagationSystem::Propagate(*scene);
            return SE_OK;
        }

        SnowEngine::Entity parent = scene->GetEntity(parentId);
        if (!parent.IsValid()) {
            return SE_ERROR_NOT_FOUND;
        }
        if (!scene->SetParent(child, parent)) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::TransformPropagationSystem::Propagate(*scene);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAddComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        switch (static_cast<SnowEngine_Component>(componentType)) {
        case SE_COMP_TRANSFORM:
            if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
                entity.AddComponent<SnowEngine::TransformComponent>();
            }
            return SE_OK;
        case SE_COMP_MODEL:
            if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
                entity.AddComponent<SnowEngine::ModelComponent>(
                    SnowEngine::Asset<SnowEngine::Model>(), std::string{});
            }
            return SE_OK;
        case SE_COMP_DIRECTIONAL_LIGHT:
            if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>() &&
                engine->graphics) {
                SnowEngine::DirectionalLight data{};
                if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                    data.Direction =
                        entity.GetComponent<SnowEngine::TransformComponent>()
                            .Direction();
                }
                auto comp =
                    engine->graphics->GetLightManager().AddDirectionalLight(
                        data);
                entity.AddComponent<SnowEngine::DirectionalLightComponent>(
                    comp);
            }
            return SE_OK;
        case SE_COMP_POINT_LIGHT:
            if (!entity.HasComponent<SnowEngine::PointLightComponent>() &&
                engine->graphics) {
                SnowEngine::PointLight data{};
                if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                    data.Position =
                        entity.GetComponent<SnowEngine::TransformComponent>()
                            .Position;
                }
                auto comp =
                    engine->graphics->GetLightManager().AddPointLight(data);
                entity.AddComponent<SnowEngine::PointLightComponent>(comp);
            }
            return SE_OK;
        case SE_COMP_SPOT_LIGHT:
            if (!entity.HasComponent<SnowEngine::SpotLightComponent>() &&
                engine->graphics) {
                SnowEngine::SpotLight data{};
                if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                    const auto &tf =
                        entity.GetComponent<SnowEngine::TransformComponent>();
                    data.Position = tf.Position;
                    data.Direction = tf.Direction();
                }
                auto comp =
                    engine->graphics->GetLightManager().AddSpotLight(data);
                entity.AddComponent<SnowEngine::SpotLightComponent>(comp);
            }
            return SE_OK;
        default:
            return SE_ERROR_INVALID_ARGUMENT;
        }
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityRemoveComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        switch (static_cast<SnowEngine_Component>(componentType)) {
        case SE_COMP_TRANSFORM:
            if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                entity.RemoveComponent<SnowEngine::TransformComponent>();
            }
            return SE_OK;
        case SE_COMP_MODEL:
            if (entity.HasComponent<SnowEngine::ModelComponent>()) {
                SnowEngine::Application::Get()->WaitGpuIdle();
                entity.RemoveComponent<SnowEngine::ModelComponent>();
            }
            return SE_OK;
        case SE_COMP_DIRECTIONAL_LIGHT:
            if (entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
                entity.RemoveComponent<SnowEngine::DirectionalLightComponent>();
            }
            return SE_OK;
        case SE_COMP_POINT_LIGHT:
            if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
                entity.RemoveComponent<SnowEngine::PointLightComponent>();
            }
            return SE_OK;
        case SE_COMP_SPOT_LIGHT:
            if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
                entity.RemoveComponent<SnowEngine::SpotLightComponent>();
            }
            return SE_OK;
        default:
            return SE_ERROR_INVALID_ARGUMENT;
        }
    });
}

/* ── Transform ──────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntityGetTransform(SnowEngine_Engine *engine, uint32_t entityId,
                              SnowEngine_Transform *outTransform) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!outTransform) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
            return SE_ERROR_NOT_FOUND;
        }

        const auto &tf = entity.GetComponent<SnowEngine::TransformComponent>();
        outTransform->Position = ToC(tf.Position);
        outTransform->Rotation = ToC(tf.GetEulerDegrees());
        outTransform->Scale = ToC(tf.Scale);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntitySetTransform(SnowEngine_Engine *engine, uint32_t entityId,
                              const SnowEngine_Transform *transform) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!transform) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::TransformComponent>()) {
            return SE_ERROR_NOT_FOUND;
        }

        auto &tf = entity.GetComponent<SnowEngine::TransformComponent>();
        tf.Position = FromC(transform->Position);
        tf.SetEulerDegrees(FromC(transform->Rotation));
        tf.Scale = FromC(transform->Scale);
        entity.NotifyComponentModified<SnowEngine::TransformComponent>();
        return SE_OK;
    });
}

/* ── Model & Materials ──────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntityGetModelPath(SnowEngine_Engine *engine, uint32_t entityId,
                              char *buffer, uint32_t *inOutSize) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!inOutSize) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
            return SE_ERROR_NOT_FOUND;
        }

        const auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
        return WriteStringOut(buffer, inOutSize, mc.Path);
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetModel(
    SnowEngine_Engine *engine, uint32_t entityId, const char *manifestPath) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!manifestPath || !*manifestPath) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }

        std::filesystem::path resolved = PathFromUtf8(manifestPath);
        if (!resolved.is_absolute() && engine->project) {
            resolved =
                (engine->project->RootPath() / resolved).lexically_normal();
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

        SnowEngine::Application::Get()->WaitGpuIdle();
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
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetMaterialSlots(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_MaterialSlotInfo *outSlots, uint32_t *inOutCount) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!inOutCount) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
            *inOutCount = 0;
            return SE_ERROR_NOT_FOUND;
        }

        const auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
        if (!outSlots) {
            *inOutCount = CountMaterialSlots(mc.Model);
            return SE_OK;
        }

        std::vector<SnowEngine_MaterialSlotInfo> slots;
        slots.reserve(*inOutCount);
        CollectMaterialSlots(mc.Model, slots);

        const uint32_t toCopy =
            std::min(*inOutCount, static_cast<uint32_t>(slots.size()));
        if (toCopy > 0) {
            std::memcpy(outSlots, slots.data(),
                        toCopy * sizeof(SnowEngine_MaterialSlotInfo));
        }
        *inOutCount = toCopy;
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetMaterialTexturePath(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, char *buffer,
    uint32_t *inOutSize) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!nodePath || !bindingName || !*bindingName || !inOutSize) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
            return SE_ERROR_NOT_FOUND;
        }

        const auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
        SnowEngine::Asset<SnowEngine::Model> node =
            SnowEngine::ModelVisitor::FindNode(mc.Model, nodePath);
        if (!node.IsValid() || slotIndex >= node->Materials().size()) {
            return SE_ERROR_NOT_FOUND;
        }

        const auto &material = node->Materials()[slotIndex];
        if (!material.IsValid()) {
            return SE_ERROR_NOT_FOUND;
        }

        return WriteStringOut(
            buffer, inOutSize,
            GetTexturePathFromMaterial(*material, bindingName));
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialSettings(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const SnowEngine_MaterialSettings *settings,
    uint32_t writeFlags) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!nodePath || !settings) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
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

        if (!material->ManifestPath().empty()) {
            if ((writeFlags & SE_WRITE_SAVE_TO_DISK) != 0) {
                if (!SaveMaterialManifestSettingsToDisk(
                        PathFromUtf8(material->ManifestPath()), matSettings)) {
                    return SE_ERROR_IO;
                }
                engine->dirtyMaterials.erase(material->ManifestPath());
            } else {
                engine->dirtyMaterials[material->ManifestPath()] = material;
            }
        }

        entity.NotifyComponentModified<SnowEngine::ModelComponent>();
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialTexture(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, const char *texturePath,
    uint32_t writeFlags) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!nodePath || !bindingName || !*bindingName) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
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

        const std::string texPathStr =
            texturePath ? std::string(texturePath) : "";
        SnowEngine::Asset<SnowEngine::Texture> tex =
            texPathStr.empty()
                ? SnowEngine::AssetLoader::GetDefaultTexture(bindingName)
                : SnowEngine::AssetLoader::LoadTexture(
                      texPathStr,
                      SnowEngine::AssetLoader::IsColorTextureBinding(
                          bindingName));
        if (!tex.IsValid()) {
            return SE_ERROR_IO;
        }

        material->SetTexture(bindingName, tex);
        material->SetTexturePath(
            bindingName, texPathStr.empty()
                             ? std::string{}
                             : PathFromUtf8(texPathStr).generic_string());
        if ((writeFlags & SE_WRITE_SAVE_TO_DISK) != 0 &&
            !material->ManifestPath().empty()) {
            if (!SaveMaterialManifestTextureToDisk(
                    PathFromUtf8(material->ManifestPath()), bindingName,
                    texPathStr)) {
                return SE_ERROR_IO;
            }
        }

        entity.NotifyComponentModified<SnowEngine::ModelComponent>();
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreateMaterialInstance(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *suggestedName, char *buffer,
    uint32_t *inOutSize) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!nodePath || !inOutSize) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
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

        const std::string name = (suggestedName && *suggestedName)
                                     ? std::string(suggestedName)
                                     : (currentMat->Name().empty()
                                            ? "Material_Instance"
                                            : currentMat->Name() + "_Instance");

        const std::filesystem::path instancePath =
            SnowEngine::AssetImporter::CreateMaterialInstance(basePath, name,
                                                              diff, {});
        if (instancePath.empty()) {
            return SE_ERROR_IO;
        }

        SnowEngine::Asset<SnowEngine::Material> instMat =
            SnowEngine::AssetLoader::LoadMaterial(instancePath.string());
        if (!instMat.IsValid()) {
            return SE_ERROR_IO;
        }

        node->Materials()[slotIndex] = instMat;
        UpsertMaterialOverride(mc, engine->GetProjectRoot(), nodePath,
                               slotIndex, instancePath);
        entity.NotifyComponentModified<SnowEngine::ModelComponent>();

        return WriteStringOut(buffer, inOutSize, instancePath.generic_string());
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAssignMaterial(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *materialManifestPath) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!nodePath || !materialManifestPath || !*materialManifestPath) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        if (!entity.HasComponent<SnowEngine::ModelComponent>()) {
            return SE_ERROR_NOT_FOUND;
        }

        auto &mc = entity.GetComponent<SnowEngine::ModelComponent>();
        if (!mc.Model.IsValid()) {
            return SE_ERROR_NOT_FOUND;
        }

        std::filesystem::path resolved = PathFromUtf8(materialManifestPath);
        if (!resolved.is_absolute() && engine->project) {
            resolved =
                (engine->project->RootPath() / resolved).lexically_normal();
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
        UpsertMaterialOverride(mc, engine->GetProjectRoot(), nodePath,
                               slotIndex, resolved);
        entity.NotifyComponentModified<SnowEngine::ModelComponent>();
        return SE_OK;
    });
}

/* ── Standalone Material Manifest Editing ───────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialGetManifestInfo(
    SnowEngine_Engine *engine, const char *manifestPath,
    SnowEngine_MaterialSlotInfo *outInfo) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !manifestPath || !*manifestPath || !outInfo) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        std::memset(outInfo, 0, sizeof(*outInfo));

        std::filesystem::path path = PathFromUtf8(manifestPath);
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
        CopyStringToFixed(outInfo->BaseManifestPath,
                          sizeof(outInfo->BaseManifestPath),
                          mat->BaseManifestPath());
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialGetManifestTexturePath(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, char *buffer, uint32_t *inOutSize) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !manifestPath || !*manifestPath || !bindingName ||
            !*bindingName || !inOutSize) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        std::filesystem::path path = PathFromUtf8(manifestPath);
        if (!path.is_absolute() && engine->project) {
            path = (engine->project->RootPath() / path).lexically_normal();
        }

        SnowEngine::Asset<SnowEngine::Material> mat =
            SnowEngine::AssetLoader::LoadMaterial(path.string());
        if (!mat.IsValid()) {
            return SE_ERROR_IO;
        }

        return WriteStringOut(buffer, inOutSize,
                              GetTexturePathFromMaterial(*mat, bindingName));
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestSettings(
    SnowEngine_Engine *engine, const char *manifestPath,
    const SnowEngine_MaterialSettings *settings, uint32_t writeFlags) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !manifestPath || !*manifestPath || !settings) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        std::filesystem::path path = PathFromUtf8(manifestPath);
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

        if (!mat->ManifestPath().empty()) {
            if ((writeFlags & SE_WRITE_SAVE_TO_DISK) != 0) {
                if (!SaveMaterialManifestSettingsToDisk(path, matSettings)) {
                    return SE_ERROR_IO;
                }
                engine->dirtyMaterials.erase(mat->ManifestPath());
            } else {
                engine->dirtyMaterials[mat->ManifestPath()] = mat;
            }
        }
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestTexture(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, const char *texturePath, uint32_t writeFlags) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !manifestPath || !*manifestPath || !bindingName ||
            !*bindingName) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        std::filesystem::path path = PathFromUtf8(manifestPath);
        if (!path.is_absolute() && engine->project) {
            path = (engine->project->RootPath() / path).lexically_normal();
        }

        SnowEngine::Asset<SnowEngine::Material> mat =
            SnowEngine::AssetLoader::LoadMaterial(path.string());
        if (!mat.IsValid()) {
            return SE_ERROR_IO;
        }

        const std::string texPathStr =
            texturePath ? std::string(texturePath) : "";
        SnowEngine::Asset<SnowEngine::Texture> tex =
            texPathStr.empty()
                ? SnowEngine::AssetLoader::GetDefaultTexture(bindingName)
                : SnowEngine::AssetLoader::LoadTexture(
                      texPathStr,
                      SnowEngine::AssetLoader::IsColorTextureBinding(
                          bindingName));
        if (!tex.IsValid()) {
            return SE_ERROR_IO;
        }

        mat->SetTexture(bindingName, tex);
        mat->SetTexturePath(bindingName,
                            texPathStr.empty()
                                ? std::string{}
                                : PathFromUtf8(texPathStr).generic_string());
        if ((writeFlags & SE_WRITE_SAVE_TO_DISK) != 0) {
            if (!SaveMaterialManifestTextureToDisk(path, bindingName,
                                                   texPathStr)) {
                return SE_ERROR_IO;
            }
        }
        return SE_OK;
    });
}

/* ── Lights ─────────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntityGetLight(SnowEngine_Engine *engine, uint32_t entityId,
                          uint32_t type, SnowEngine_LightData *outData) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!outData) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        std::memset(outData, 0, sizeof(*outData));
        outData->Type = type;

        switch (static_cast<SnowEngine_Component>(type)) {
        case SE_COMP_DIRECTIONAL_LIGHT: {
            if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
                return SE_ERROR_NOT_FOUND;
            }
            const auto &l =
                entity.GetComponent<SnowEngine::DirectionalLightComponent>()
                    .Light;
            outData->Direction = ToC(l.Direction);
            outData->Color = ToC(l.Color);
            outData->Intensity = l.Intensity;
            return SE_OK;
        }
        case SE_COMP_POINT_LIGHT: {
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
        case SE_COMP_SPOT_LIGHT: {
            if (!entity.HasComponent<SnowEngine::SpotLightComponent>()) {
                return SE_ERROR_NOT_FOUND;
            }
            const auto &l =
                entity.GetComponent<SnowEngine::SpotLightComponent>().Light;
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
        default:
            return SE_ERROR_INVALID_ARGUMENT;
        }
    });
}

SNOWENGINE_API SnowEngine_Result
SnowEngine_EntitySetLight(SnowEngine_Engine *engine, uint32_t entityId,
                          const SnowEngine_LightData *data) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!data) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        SnowEngine::Scene *scene = nullptr;
        SnowEngine::Entity entity;
        const auto res = ResolveEntity(engine, entityId, scene, entity);
        if (res != SE_OK) {
            return res;
        }
        switch (static_cast<SnowEngine_Component>(data->Type)) {
        case SE_COMP_DIRECTIONAL_LIGHT: {
            if (!entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
                return SE_ERROR_NOT_FOUND;
            }
            auto &l =
                entity.GetComponent<SnowEngine::DirectionalLightComponent>()
                    .Light;
            const vec3 dir = FromC(data->Direction);
            const f32 len = glm::length(dir);
            if (len > 1e-5f) {
                l.Direction = dir / len;
            }
            l.Color = FromC(data->Color);
            l.Intensity = std::max(0.0f, data->Intensity);
            entity.NotifyComponentModified<
                SnowEngine::DirectionalLightComponent>();
            return SE_OK;
        }
        case SE_COMP_POINT_LIGHT: {
            if (!entity.HasComponent<SnowEngine::PointLightComponent>()) {
                return SE_ERROR_NOT_FOUND;
            }
            auto &l =
                entity.GetComponent<SnowEngine::PointLightComponent>().Light;
            l.Position = FromC(data->Position);
            l.Color = FromC(data->Color);
            l.Radius = std::max(0.01f, data->Radius);
            l.Intensity = std::max(0.0f, data->Intensity);
            l.Falloff = std::max(0.01f, data->Falloff);
            entity.NotifyComponentModified<SnowEngine::PointLightComponent>();
            return SE_OK;
        }
        case SE_COMP_SPOT_LIGHT: {
            if (!entity.HasComponent<SnowEngine::SpotLightComponent>()) {
                return SE_ERROR_NOT_FOUND;
            }
            auto &l =
                entity.GetComponent<SnowEngine::SpotLightComponent>().Light;
            l.Position = FromC(data->Position);
            const vec3 dir = FromC(data->Direction);
            const f32 len = glm::length(dir);
            if (len > 1e-5f) {
                l.Direction = dir / len;
            }
            l.Color = FromC(data->Color);
            const f32 innerDeg =
                std::clamp(data->InnerCutoffDegrees, 0.0f, 89.0f);
            const f32 outerDeg =
                std::clamp(data->OuterCutoffDegrees, innerDeg, 89.5f);
            l.InnerCutoff = glm::cos(glm::radians(innerDeg));
            l.OuterCutoff = glm::cos(glm::radians(outerDeg));
            l.Intensity = std::max(0.0f, data->Intensity);
            l.Radius = std::max(0.01f, data->Radius);
            l.Falloff = std::max(0.01f, data->Falloff);
            entity.NotifyComponentModified<SnowEngine::SpotLightComponent>();
            return SE_OK;
        }
        default:
            return SE_ERROR_INVALID_ARGUMENT;
        }
    });
}

/* ── Assets ─────────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetImportModel(
    SnowEngine_Engine *engine, const char *sourcePath, const char *optionalName,
    char *buffer, uint32_t *inOutSize) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->project) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!sourcePath || !*sourcePath || !inOutSize) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        SnowEngine::ModelImportOptions options;
        if (optionalName && *optionalName) {
            options.Name = optionalName;
        }

        const SnowEngine::ModelImportResult result =
            SnowEngine::AssetImporter::ImportModel(
                PathFromUtf8(sourcePath), engine->project->RootPath(), options);
        if (!result.Success) {
            LOG_ERROR("AssetImportModel failed: {}", result.Error);
            return SE_ERROR_IO;
        }

        return WriteStringOut(buffer, inOutSize,
                              result.ManifestPath.generic_string());
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetReimportModel(
    SnowEngine_Engine *engine, const char *manifestPath) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !SnowEngine::Application::Get()) {
            return SE_ERROR_NOT_INITIALIZED;
        }
        if (!manifestPath || !*manifestPath) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        std::filesystem::path resolved = PathFromUtf8(manifestPath);
        if (!resolved.is_absolute() && engine->project) {
            resolved =
                (engine->project->RootPath() / resolved).lexically_normal();
        }

        SnowEngine::Application::Get()->WaitGpuIdle();
        const SnowEngine::ModelImportResult result =
            SnowEngine::AssetImporter::ReimportModel(resolved);
        if (!result.Success) {
            LOG_ERROR("AssetReimportModel failed: {}", result.Error);
            return SE_ERROR_IO;
        }

        SnowEngine::AssetLoader::ReloadModel(resolved.string());
        return SE_OK;
    });
}

/* ── Graphics Settings & Telemetry ──────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetSettings(
    SnowEngine_Engine *engine, SnowEngine_RenderSettings *outSettings) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->graphics || !outSettings) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        std::memset(outSettings, 0, sizeof(*outSettings));

        const auto &sky = engine->graphics->GetSkySettings();
        const auto bloom = engine->graphics->GetBloomSettings();
        const auto comp = engine->graphics->GetCompositeSettings();
        const auto &autoExp = engine->graphics->GetAutoExposureSettings();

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
        outSettings->AutoExposureEnabled = autoExp.Enabled ? 1u : 0u;
        outSettings->ExposureCompensationEV = autoExp.ExposureCompensationEV;
        outSettings->AutoExposureSpeedUp = autoExp.SpeedUp;
        outSettings->AutoExposureSpeedDown = autoExp.SpeedDown;
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsSetSettings(
    SnowEngine_Engine *engine, const SnowEngine_RenderSettings *settings) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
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

        SnowEngine::AutoExposureSettings autoExp =
            engine->graphics->GetAutoExposureSettings();
        autoExp.Enabled = settings->AutoExposureEnabled != 0u;
        autoExp.ExposureCompensationEV =
            std::clamp(settings->ExposureCompensationEV, -8.0f, 8.0f);
        autoExp.SpeedUp = std::clamp(
            settings->AutoExposureSpeedUp > 0.0f ? settings->AutoExposureSpeedUp
                                                 : 3.0f,
            0.05f, 20.0f);
        autoExp.SpeedDown = std::clamp(settings->AutoExposureSpeedDown > 0.0f
                                           ? settings->AutoExposureSpeedDown
                                           : 1.5f,
                                       0.05f, 20.0f);

        SnowEngine::CompositeSettings comp =
            engine->graphics->GetCompositeSettings();
        comp.BloomIntensity = std::max(0.0f, settings->BloomIntensity);
        comp.Exposure = std::max(0.0f, settings->Exposure);
        comp.AutoExposureEnabled = autoExp.Enabled ? 1u : 0u;
        comp.DebugView = std::clamp(
            settings->DebugView, 0,
            static_cast<int32_t>(SnowEngine::CompositeDebugView::Indirect));
        comp.MotionScale = std::max(0.0f, settings->MotionScale);
        comp.ShowAOMetalnessRoughness =
            ivec3{settings->ShowAO ? 1 : 0, settings->ShowMetalness ? 1 : 0,
                  settings->ShowRoughness ? 1 : 0};
        engine->graphics->SetCompositeSettings(comp);
        engine->graphics->SetAutoExposureSettings(autoExp);

        if (engine->graphics->GetShadowMapping()) {
            engine->graphics->GetShadowMapping()->SetSplitLambda(
                std::clamp(settings->ShadowSplitLambda, 0.0f, 1.0f));
        }

        engine->graphics->SetGpuCullingEnabled(settings->GpuCullingEnabled !=
                                               0);
        engine->graphics->SetOcclusionCullingEnabled(
            settings->OcclusionCullingEnabled != 0);
        return SE_OK;
    });
}

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetPerformanceStats(
    SnowEngine_Engine *engine, SnowEngine_PerformanceStats *outStats) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->graphics || !outStats) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        std::memset(outStats, 0, sizeof(*outStats));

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
    });
}

/* ── Viewport Picking ───────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_PickEntity(
    SnowEngine_Engine *engine, float normalizedX, float normalizedY,
    SnowEngine_PickResult *outResult) {
    return GuardApi(__func__, engine, [&]() -> SnowEngine_Result {
        if (!engine || !engine->graphics || !outResult) {
            return SE_ERROR_INVALID_ARGUMENT;
        }
        if (!std::isfinite(normalizedX) || !std::isfinite(normalizedY)) {
            return SE_ERROR_INVALID_ARGUMENT;
        }

        outResult->Hit = 0u;
        outResult->EntityId = SNOWENGINE_INVALID_ENTITY_ID;
        outResult->Distance = 0.0f;
        outResult->WorldPosition = SnowEngine_Vec3{0.0f, 0.0f, 0.0f};

        if (normalizedX < 0.0f || normalizedX > 1.0f || normalizedY < 0.0f ||
            normalizedY > 1.0f) {
            return SE_OK;
        }

        const SnowEngine::PickResult picked =
            engine->graphics->PickEntity(normalizedX, normalizedY);
        if (picked.Hit) {
            outResult->Hit = 1u;
            outResult->EntityId = picked.EntityId;
            outResult->Distance = picked.Distance;
            outResult->WorldPosition = ToC(picked.WorldPosition);
        }
        return SE_OK;
    });
}
