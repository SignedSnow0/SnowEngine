#include "Application.h"

#include <algorithm>
#include <utility>

#include "Core/Assets/AssetLoader.h"
#include "Core/JobSystem.h"
#include "Core/Logger.h"
#include "Core/Scene.h"
#include "Core/TransformPropagationSystem.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
std::unique_ptr<Application> Application::sInstance{nullptr};

Application::~Application() = default;

b8 Application::Initialize(uvec2 extent, u32 imageCount, b8 enableValidation) {
    if (sInstance) {
        LOG_ERROR("Application instance already exists!");
        return false;
    }

    sInstance = std::unique_ptr<Application>(new Application());

    Logger::Init("SnowEngine.log");

    sInstance->mExtent = glm::max(glm::uvec2(1u), extent);
    sInstance->mImageCount = std::max(1u, imageCount);

    sInstance->mRenderDevice =
        IRenderDevice::Create(GraphicsBackend::Vulkan, enableValidation);
    if (!sInstance->mRenderDevice || !sInstance->mRenderDevice->IsValid()) {
        LOG_ERROR("Failed to initialize the render device");
        sInstance->mRenderDevice.reset();
        sInstance = nullptr;
        Logger::Shutdown();
        return false;
    }
    sInstance->mRenderDevice->SetFrameCount(sInstance->mImageCount);

    sInstance->mCommandBuffer = std::shared_ptr<CommandBuffer>(
        CommandBuffer::Create(sInstance->mImageCount));

    sInstance->mJobSystem = std::make_unique<JobSystem>();

    sInstance->mTransformSystem =
        std::make_unique<TransformPropagationSystem>();
    sInstance->mTransformSystem->OnAttach();

    sInstance->mScene = std::make_shared<Scene>();

    return true;
}

void Application::Shutdown() {
    AssetLoader::WaitAndFlushAsyncLoads();
    if (!sInstance) {
        return;
    }

    if (sInstance->mJobSystem) {
        sInstance->mJobSystem->WaitAll();
    }

    if (sInstance->mRenderDevice) {
        sInstance->mRenderDevice->WaitIdle();
    }

    // Detach and destroy systems in reverse registration order before tearing
    // down singleton GPU managers (MeshManager/MaterialManager) whose pools
    // and registries those systems use.
    for (auto it = sInstance->mSystems.rbegin();
         it != sInstance->mSystems.rend(); ++it) {
        (*it)->OnDetach();
    }
    for (auto it = sInstance->mSystems.rbegin();
         it != sInstance->mSystems.rend(); ++it) {
        delete *it;
    }
    sInstance->mSystems.clear();

    if (sInstance->mTransformSystem) {
        sInstance->mTransformSystem->OnDetach();
        sInstance->mTransformSystem.reset();
    }

    sInstance->mCommandBuffer.reset();
    sInstance->mEditSceneSnapshot.reset();
    sInstance->mScene.reset();

    AssetLoader::ClearPools();

    // Drain any deferred deletions enqueued by system/scene/asset destructors
    // (e.g. Mesh/Material unregistration) while GPU managers are still alive.
    if (sInstance->mRenderDevice) {
        sInstance->mRenderDevice->FlushAllDeletions();
    }

    // Run registered subsystem teardown hooks (e.g. MaterialManager/MeshManager
    // shutdown) while IRenderDevice is still alive.
    for (auto it = sInstance->mShutdownHooks.rbegin();
         it != sInstance->mShutdownHooks.rend(); ++it) {
        if (*it) {
            (*it)();
        }
    }
    sInstance->mShutdownHooks.clear();

    sInstance->mJobSystem.reset();

    // Final GPU sync and deletion flush so no pending deletion closures keep
    // shared_ptr references to VkCore alive across mRenderDevice.reset().
    if (sInstance->mRenderDevice) {
        sInstance->mRenderDevice->WaitIdle();
    }
    sInstance->mRenderDevice.reset();

    Logger::Shutdown();

    sInstance.reset();
}

void Application::SetFixedDeltaTime(f32 fixedDt) {
    if (fixedDt > 0.0f) {
        mFixedDeltaTime = fixedDt;
    }
}

b8 Application::EnterPlayMode() {
    if (mMode != EngineMode::Edit || !mScene) {
        return false;
    }

    mEditSceneSnapshot = mScene;
    std::shared_ptr<Scene> runtimeScene = mScene->Clone();
    mFixedAccumulator = 0.0f;

    const EngineMode prevMode = mMode;
    mMode = EngineMode::Play;
    SetActiveScene(runtimeScene);

    for (ISystem *sys : mSystems) {
        sys->OnModeChanged(prevMode, mMode);
    }
    return true;
}

void Application::PausePlayMode() {
    if (mMode != EngineMode::Play) {
        return;
    }
    const EngineMode prevMode = mMode;
    mMode = EngineMode::Paused;
    for (ISystem *sys : mSystems) {
        sys->OnModeChanged(prevMode, mMode);
    }
}

void Application::ResumePlayMode() {
    if (mMode != EngineMode::Paused) {
        return;
    }
    const EngineMode prevMode = mMode;
    mMode = EngineMode::Play;
    for (ISystem *sys : mSystems) {
        sys->OnModeChanged(prevMode, mMode);
    }
}

void Application::ExitPlayMode() {
    if (mMode == EngineMode::Edit) {
        return;
    }

    WaitGpuIdle();
    const EngineMode prevMode = mMode;
    mMode = EngineMode::Edit;
    mFixedAccumulator = 0.0f;

    std::shared_ptr<Scene> restored = std::move(mEditSceneSnapshot);
    SetActiveScene(restored);

    for (ISystem *sys : mSystems) {
        sys->OnModeChanged(prevMode, mMode);
    }
}

void Application::SetActiveScene(const std::shared_ptr<Scene> &scene) {
    mScene = scene;
    if (mScene) {
        TransformPropagationSystem::Propagate(*mScene);
    }

    for (ISystem *sys : mSystems) {
        sys->OnSceneChanged(mScene);
    }
    mSceneChangedEvent(this, mScene);
}

void Application::WaitForFrame(u32 frameIndex) {
    if (!mCommandBuffer || !mRenderDevice || !mRenderDevice->IsValid()) {
        return;
    }
    if (frameIndex >= mImageCount) {
        frameIndex = 0;
    }
    mCommandBuffer->WaitForFrame(frameIndex);
}

void Application::Step(
    u32 frameIndex, f32 dt,
    std::function<void(const std::shared_ptr<CommandBuffer> &)>
        postRenderRecord,
    b8 waitBeforeBegin) {
    if (!mCommandBuffer || !mRenderDevice || !mRenderDevice->IsValid()) {
        return;
    }

    if (frameIndex >= mImageCount) {
        frameIndex = 0;
    }

    if (waitBeforeBegin) {
        WaitForFrame(frameIndex);
    }

    mCommandBuffer->Begin(frameIndex);

    StepContext ctx{
        .DeltaTime = dt,
        .FixedDeltaTime = mFixedDeltaTime,
        .InterpolationAlpha = 1.0f,
        .FrameIndex = frameIndex,
        .Mode = mMode,
        .ActiveScene = mScene.get(),
    };

    // 1. PreUpdate (commit ready background async asset uploads on main thread)
    AssetLoader::ProcessCompletedAsyncLoads(8);
    for (ISystem *sys : mSystems) {
        sys->OnPreUpdate(ctx);
    }

    // 2. FixedUpdate (deterministic simulation accumulator, Play mode only)
    if (mMode == EngineMode::Play && mFixedDeltaTime > 0.0f) {
        const f32 maxAccum =
            mFixedDeltaTime * static_cast<f32>(mMaxFixedStepsPerFrame);
        mFixedAccumulator = std::min(mFixedAccumulator + dt, maxAccum);

        StepContext fixedCtx = ctx;
        fixedCtx.DeltaTime = mFixedDeltaTime;
        u32 steps = 0;
        while (mFixedAccumulator >= mFixedDeltaTime &&
               steps < mMaxFixedStepsPerFrame) {
            for (ISystem *sys : mSystems) {
                sys->OnFixedUpdate(fixedCtx);
            }
            mFixedAccumulator -= mFixedDeltaTime;
            ++steps;
        }
        ctx.InterpolationAlpha =
            std::clamp(mFixedAccumulator / mFixedDeltaTime, 0.0f, 1.0f);
    }

    // 3. Update
    {
        for (ISystem *sys : mSystems) {
            sys->OnUpdate(ctx);
        }
    }

    // 4. PostUpdate (core TransformPropagation runs before late consumers)
    if (mTransformSystem) {
        mTransformSystem->OnPostUpdate(ctx);
    }
    for (ISystem *sys : mSystems) {
        sys->OnPostUpdate(ctx);
    }

    // 5. Extract (snapshot ECS state for renderer)
    for (ISystem *sys : mSystems) {
        sys->OnExtract(ctx);
    }

    // 6. Render (GPU command recording)
    {
        for (ISystem *sys : mSystems) {
            sys->OnRender(ctx);
        }
        if (postRenderRecord) {
            postRenderRecord(mCommandBuffer);
        }
    }

    mCommandBuffer->End();

    mRenderDevice->Submit(mCommandBuffer, frameIndex);
}

void Application::WaitGpuIdle() {
    if (mRenderDevice) {
        mRenderDevice->WaitIdle();
    }
}

void Application::AddSystem(ISystem *system) {
    if (!system) {
        return;
    }
    mSystems.push_back(system);
    system->OnAttach();
}

void Application::RemoveSystem(ISystem *system) {
    auto it = std::find(mSystems.begin(), mSystems.end(), system);
    if (it != mSystems.end()) {
        mSystems.erase(it);
        system->OnDetach();
    }
}

void Application::AddShutdownHook(std::function<void()> hook) {
    if (hook) {
        mShutdownHooks.push_back(std::move(hook));
    }
}
} // namespace SnowEngine
