#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#define SNOWENGINE_API extern "C" __declspec(dllexport)
#else
#define SNOWENGINE_API extern "C" __attribute__((visibility("default")))
#endif

#define SNOWENGINE_API_VERSION 1u

typedef enum SnowEngine_Result {
    SE_OK = 0,
    SE_NO_FRAME = 1,
    SE_ERROR_INVALID_ARGUMENT = 2,
    SE_ERROR_NOT_INITIALIZED = 3,
    SE_ERROR_ALREADY_EXISTS = 4,
    SE_ERROR_UNSUPPORTED = 5,
    SE_ERROR_OUT_OF_MEMORY = 6,
    SE_ERROR_DEVICE = 7,
    SE_ERROR_INTERNAL = 8
} SnowEngine_Result;

typedef enum SnowEngine_Backend {
    SE_BACKEND_AUTO = 0,
    SE_BACKEND_VULKAN = 1,
} SnowEngine_Backend;

typedef enum SnowEngine_PixelFormat {
    SE_PIXEL_FORMAT_RGBA8_UNORM = 1
} SnowEngine_PixelFormat;

typedef struct SnowEngine_Engine SnowEngine_Engine;

/*
 * Configuration passed to se_engine_create. All string
 * pointers are UTF-8 and only need to stay alive for the
 * duration of the create call.
 */
typedef struct SnowEngine_EngineConfig {
    uint32_t StructSize;
    uint32_t ApiVersion;
    const char *EngineAssetsRoot;
    const char *CacheRoot;
    uint32_t Backend;        /* se_backend */
    uint32_t FramesInFlight; /* 0 selects the engine default */
    uint32_t InitialWidth;
    uint32_t InitialHeight;
    uint32_t Flags; /* SE_ENGINE_FLAG_* */
    uint32_t Reserved[8];
} SnowEngine_EngineConfig;

/*
 * A borrowed view of a completed frame.
 *
 * data is tightly packed RGBA8 (R, G, B, A byte
 * order), top-left origin, and remains valid until
 * se_engine_release_frame is called with the same
 * view.
 */
typedef struct SnowEngine_FrameView {
    uint32_t Width;
    uint32_t Height;
    uint32_t Stride;
    uint32_t Format; /* se_pixel_format */
    uint64_t FrameId;
    uint64_t DataSize;
    uint64_t LeaseId;
    const uint8_t *Data;
    uint64_t Reserved[4];
} SnowEngine_FrameView;

/*
 * Threading contract:
 *  - se_engine_create, se_engine_destroy,
 * se_engine_set_viewport and se_engine_step must be
 * called from the same thread that owns the engine.
 *  - se_engine_try_acquire_frame and
 * se_engine_release_frame may be called from any
 * thread. All leases must be released before
 * se_engine_destroy.
 *  - Only one engine instance may exist per process.
 */
SNOWENGINE_API SnowEngine_Result SnowEngine_EngineCreate(
    const SnowEngine_EngineConfig *config, SnowEngine_Engine **outEngine);

SNOWENGINE_API void SnowEngine_EngineDestroy(SnowEngine_Engine *engine);

/* Requests a viewport size in pixels. Applied
                   on the next se_engine_step. */
SNOWENGINE_API SnowEngine_Result SnowEngine_SetViewport(
    SnowEngine_Engine *engine, uint32_t width, uint32_t height);

/* Advances and renders one frame.
                     frame_id increases for each step. */
SNOWENGINE_API SnowEngine_Result SnowEngine_Step(SnowEngine_Engine *engine,
                                                 float dt);

/*
 * Acquires the newest completed frame that has not been
 * leased yet. Returns SE_OK and fills out_frame, or
 * SE_NO_FRAME when nothing is ready.
 */
SNOWENGINE_API SnowEngine_Result SnowEngine_TryAcquireFrame(
    SnowEngine_Engine *engine, SnowEngine_FrameView *outFrame);
SNOWENGINE_API SnowEngine_Result SnowEngine_ReleaseFrame(
    SnowEngine_Engine *engine, const SnowEngine_FrameView *frame);