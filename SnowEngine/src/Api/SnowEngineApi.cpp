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
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/ICamera.h"
#include "Core/Scene.h"
#include "Graphics/Graphics.h"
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
} // namespace

/**
 * @brief Minimal static camera used by the headless editor runtime.
 *
 * The C# host does not yet drive camera input, so a fixed look-at camera gives
 * the renderer a valid projection/view pair while the viewport is empty.
 */
class SnowEngineEditorCamera : public SnowEngine::ICamera {
public:
    void SetExtent(uvec2 extent) { mExtent = extent; }

    mat4 GetViewMatrix() const override {
        return glm::lookAt(mPosition, mTarget, vec3(0.0f, 1.0f, 0.0f));
    }

    mat4 GetProjectionMatrix() const override {
        const f32 aspect = GetAspectRatio();
        return glm::perspective(glm::radians(60.0f), aspect, mNear, mFar);
    }

    f32 GetNearPlane() const override { return mNear; }
    f32 GetFarPlane() const override { return mFar; }
    f32 GetFov() const override { return glm::radians(60.0f); }

    f32 GetAspectRatio() const override {
        return mExtent.y > 0
                   ? static_cast<f32>(mExtent.x) / static_cast<f32>(mExtent.y)
                   : 1.0f;
    }

    vec3 GetPosition() const override { return mPosition; }
    vec3 GetDirection() const override {
        return glm::normalize(mTarget - mPosition);
    }

private:
    uvec2 mExtent{1280, 720};
    vec3 mPosition{0.0f, 1.0f, 3.0f};
    vec3 mTarget{0.0f, 0.0f, 0.0f};
    f32 mNear{0.1f};
    f32 mFar{1000.0f};
};

/**
 * @brief Concrete headless application that exposes the protected layer
 * registration to the C ABI shim.
 */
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
    std::shared_ptr<SnowEngine::Scene> scene;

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
};

namespace {
// Publishes a completed RGBA8 frame into the mailbox. The caller supplies
// tightly packed pixels; a free slot is preferred, otherwise an older completed
// frame is overwritten (leased frames are never touched).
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
            // The consumer holds every buffer; drop this frame.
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
} // namespace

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

    // The engine resolves its shader/asset paths relative to the repository
    // root (e.g. "SnowEngine/assets/shaders/..."). Derive it from the assets
    // root supplied by the host and restore the previous working directory on
    // shutdown.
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

        engine->scene = std::make_shared<SnowEngine::Scene>();
        engine->app->SetActiveScene(engine->scene);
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

    if (engine->app) {
        engine->app->Shutdown();
        engine->app.reset();
    }
    engine->graphics = nullptr;
    engine->camera.reset();
    engine->scene.reset();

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

    // Triggers Graphics::OnResize -> render graph rebuild on the owner thread.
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
