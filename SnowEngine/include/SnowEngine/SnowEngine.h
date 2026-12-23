#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define SNOWENGINE_EXTERN_C extern "C"
#else
#define SNOWENGINE_EXTERN_C
#endif

#if defined(_WIN32)
#define SNOWENGINE_CALL __cdecl
#if defined(SNOWENGINE_EXPORTS)
#define SNOWENGINE_API SNOWENGINE_EXTERN_C __declspec(dllexport)
#else
#define SNOWENGINE_API SNOWENGINE_EXTERN_C __declspec(dllimport)
#endif
#else
#define SNOWENGINE_CALL
#define SNOWENGINE_API SNOWENGINE_EXTERN_C __attribute__((visibility("default")))
#endif

#define SNOWENGINE_API_VERSION 4u
#define SNOWENGINE_INVALID_ENTITY_ID 0xFFFFFFFFu

typedef enum SnowEngine_Result {
    SE_OK = 0,
    SE_NO_FRAME = 1,
    SE_ERROR_INVALID_ARGUMENT = 2,
    SE_ERROR_NOT_INITIALIZED = 3,
    SE_ERROR_ALREADY_EXISTS = 4,
    SE_ERROR_UNSUPPORTED = 5,
    SE_ERROR_OUT_OF_MEMORY = 6,
    SE_ERROR_DEVICE = 7,
    SE_ERROR_INTERNAL = 8,
    SE_ERROR_NOT_FOUND = 9,
    SE_ERROR_IO = 10,
    SE_ERROR_BUFFER_TOO_SMALL = 11
} SnowEngine_Result;

typedef enum SnowEngine_Backend {
    SE_BACKEND_AUTO = 0,
    SE_BACKEND_VULKAN = 1,
} SnowEngine_Backend;

typedef enum SnowEngine_PixelFormat {
    SE_PIXEL_FORMAT_RGBA8_UNORM = 1
} SnowEngine_PixelFormat;

typedef enum SnowEngine_LogLevel {
    SE_LOG_TRACE = 0,
    SE_LOG_INFO = 1,
    SE_LOG_WARNING = 2,
    SE_LOG_ERROR = 3
} SnowEngine_LogLevel;

typedef enum SnowEngine_EngineFlags {
    SE_ENGINE_FLAG_NONE = 0,
    SE_ENGINE_FLAG_VALIDATION = 1u << 0
} SnowEngine_EngineFlags;

typedef enum SnowEngine_WriteFlags {
    SE_WRITE_NONE = 0,
    SE_WRITE_SAVE_TO_DISK = 1u << 0
} SnowEngine_WriteFlags;

typedef enum SnowEngine_SceneFlags {
    SE_SCENE_NO_ACTIVATE = 0,
    SE_SCENE_ACTIVATE = 1u << 0
} SnowEngine_SceneFlags;

typedef enum SnowEngine_Visibility {
    SE_HIDDEN = 0,
    SE_VISIBLE = 1
} SnowEngine_Visibility;

typedef enum SnowEngine_Component {
    SE_COMP_NONE = 0,
    SE_COMP_TAG = 1u << 0,
    SE_COMP_TRANSFORM = 1u << 1,
    SE_COMP_MODEL = 1u << 2,
    SE_COMP_DIRECTIONAL_LIGHT = 1u << 3,
    SE_COMP_POINT_LIGHT = 1u << 4,
    SE_COMP_SPOT_LIGHT = 1u << 5
} SnowEngine_Component;

typedef struct SnowEngine_Engine SnowEngine_Engine;

typedef void (*SnowEngine_LogCallback)(uint32_t level, const char *message,
                                       void *userData);

typedef struct SnowEngine_Vec3 {
    float X;
    float Y;
    float Z;
} SnowEngine_Vec3;

typedef struct SnowEngine_EngineConfig {
    uint32_t ApiVersion;
    const char *EngineAssetsRoot;
    uint32_t Backend;        /* SnowEngine_Backend */
    uint32_t FramesInFlight; /* 0 selects the engine default */
    uint32_t InitialWidth;
    uint32_t InitialHeight;
    uint32_t Flags; /* SnowEngine_EngineFlags */
} SnowEngine_EngineConfig;

typedef struct SnowEngine_FrameView {
    uint32_t Width;
    uint32_t Height;
    uint32_t Stride;
    uint32_t Format; /* SnowEngine_PixelFormat */
    uint64_t FrameId;
    uint64_t DataSize;
    uint64_t LeaseId;
    const uint8_t *Data;
} SnowEngine_FrameView;

typedef struct SnowEngine_ProjectInfo {
    uint32_t HasProject;
    uint32_t SceneCount;
    uint32_t ActiveSceneIndex;
    uint32_t Reserved;
    char Name[128];
    char RootPath[512];
    char AssetsPath[512];
} SnowEngine_ProjectInfo;

typedef struct SnowEngine_SceneInfo {
    uint32_t Index;
    uint32_t IsActive;
    uint32_t EntityCount;
    uint32_t Reserved;
    char Name[128];
} SnowEngine_SceneInfo;

typedef struct SnowEngine_EntityInfo {
    uint32_t Id;
    uint32_t ComponentMask; /* SnowEngine_Component */
    uint32_t Visible;       /* SnowEngine_Visibility */
    uint32_t ParentId;      /* SNOWENGINE_INVALID_ENTITY_ID if root entity */
    char Tag[128];
} SnowEngine_EntityInfo;

typedef struct SnowEngine_Transform {
    SnowEngine_Vec3 Position;
    SnowEngine_Vec3 Rotation; /* Euler degrees */
    SnowEngine_Vec3 Scale;
} SnowEngine_Transform;

typedef struct SnowEngine_MaterialSettings {
    SnowEngine_Vec3 Color;
    float MetallicFactor;
    SnowEngine_Vec3 EmissiveColor;
    float RoughnessFactor;
    float EmissiveFactor;
    uint32_t AlphaMode; /* 0 = Opaque, 1 = Mask, 2 = Blend */
    float AlphaCutoff;
    float Opacity;
    float IOR;
    uint32_t DoubleSided;
} SnowEngine_MaterialSettings;

typedef struct SnowEngine_MaterialSlotInfo {
    uint32_t SlotIndex;
    uint32_t GpuMaterialIndex;
    uint32_t IsInstance;
    uint32_t IsUnique;
    SnowEngine_MaterialSettings Settings;
    char NodePath[256];
    char Name[128];
    char ManifestPath[512];
    char BaseManifestPath[512];
    /* Texture paths are queried on demand with
       SnowEngine_EntityGetMaterialTexturePath / SnowEngine_MaterialGetManifestTexturePath. */
} SnowEngine_MaterialSlotInfo;

typedef struct SnowEngine_LightData {
    uint32_t Type; /* SnowEngine_Component */
    SnowEngine_Vec3 Position;
    SnowEngine_Vec3 Direction;
    SnowEngine_Vec3 Color;
    float InnerCutoffDegrees;
    float OuterCutoffDegrees;
    float Intensity;
    float Radius;
    float Falloff;
} SnowEngine_LightData;

typedef struct SnowEngine_CameraState {
    SnowEngine_Vec3 Target;
    float Distance;
    float Yaw;
    float Pitch;
    float Fov;
    float NearPlane;
    float FarPlane;
} SnowEngine_CameraState;

typedef struct SnowEngine_CameraMatrices {
    float View[16];       /* column-major 4x4 */
    float Projection[16]; /* column-major 4x4 */
    SnowEngine_Vec3 Position;
    float Padding;
} SnowEngine_CameraMatrices;

typedef struct SnowEngine_PickResult {
    uint32_t Hit;
    uint32_t EntityId; /* SNOWENGINE_INVALID_ENTITY_ID when Hit == 0 */
    float Distance;
    SnowEngine_Vec3 WorldPosition;
} SnowEngine_PickResult;

typedef struct SnowEngine_RenderSettings {
    SnowEngine_Vec3 SunPosition;
    float SunIntensity;
    float SkyTime;
    float BloomThreshold;
    float BloomRadius;
    float BloomIntensity;
    float Exposure;
    int32_t DebugView; /* 0..6 matching CompositeDebugView */
    float MotionScale;
    int32_t ShowAO;
    int32_t ShowMetalness;
    int32_t ShowRoughness;
    float ShadowSplitLambda;
    uint32_t GpuCullingEnabled;
    uint32_t OcclusionCullingEnabled;
    uint32_t AutoExposureEnabled;
    float ExposureCompensationEV;
    float AutoExposureSpeedUp;
    float AutoExposureSpeedDown;
} SnowEngine_RenderSettings;

typedef struct SnowEngine_PassStats {
    uint32_t TotalVertices;
    uint32_t DrawnVertices;
    uint32_t TotalInstances;
    uint32_t DrawnInstances;
    uint32_t TotalMeshlets;
    uint32_t DrawnMeshlets;
    uint32_t DrawCalls;
    uint32_t Valid;
} SnowEngine_PassStats;

typedef struct SnowEngine_PerformanceStats {
    float GpuWaitMs;
    float GlobalUpdateMs;
    float GlobalRenderMs;
    float GraphicsUpdateMs;
    float GraphicsRenderMs;
    uint32_t GpuCullingEnabled;
    uint32_t OcclusionCullingEnabled;
    SnowEngine_PassStats MainView;
    SnowEngine_PassStats Prepass;
    SnowEngine_PassStats Shadows;
    uint32_t TotalVerticesDrawn;
    uint32_t TotalInstancesDrawn;
    uint32_t TotalMeshletsDrawn;
} SnowEngine_PerformanceStats;

/* ── Lifecycle & Frame Readback ─────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EngineCreate(
    const SnowEngine_EngineConfig *config, SnowEngine_Engine **outEngine);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_EngineDestroy(SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_SetViewport(
    SnowEngine_Engine *engine, uint32_t width, uint32_t height);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_Step(SnowEngine_Engine *engine,
                                                 float dt);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_TryAcquireFrame(
    SnowEngine_Engine *engine, SnowEngine_FrameView *outFrame);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_ReleaseFrame(SnowEngine_Engine *engine, uint64_t leaseId);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_SetLogCallback(
    SnowEngine_Engine *engine, SnowEngine_LogCallback callback, void *userData);

/* Writes the message for the last failed call on engine. Pass buffer == NULL
   to query the required size in *inOutSize. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_GetLastError(
    SnowEngine_Engine *engine, char *buffer, uint32_t *inOutSize);

/* ── Project & Multi-Scene Management ───────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_ProjectCreate(
    SnowEngine_Engine *engine, const char *directoryPath, const char *name);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_ProjectLoad(SnowEngine_Engine *engine, const char *directoryPath);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_ProjectSave(SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_ProjectClose(SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_ProjectGetInfo(
    SnowEngine_Engine *engine, SnowEngine_ProjectInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_SceneGetInfo(
    SnowEngine_Engine *engine, uint32_t index, SnowEngine_SceneInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_SceneCreate(SnowEngine_Engine *engine, const char *name,
                       uint32_t flags /* SnowEngine_SceneFlags */,
                       uint32_t *outIndex);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_SceneSetActive(SnowEngine_Engine *engine, uint32_t index);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_SceneRename(
    SnowEngine_Engine *engine, uint32_t index, const char *name);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_SceneDelete(SnowEngine_Engine *engine, uint32_t index);

/* ── Editor Camera ──────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_CameraGetState(
    SnowEngine_Engine *engine, SnowEngine_CameraState *outState);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_CameraSetState(
    SnowEngine_Engine *engine, const SnowEngine_CameraState *state);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_CameraOrbit(SnowEngine_Engine *engine, float deltaX, float deltaY);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_CameraPan(SnowEngine_Engine *engine,
                                                      float deltaX,
                                                      float deltaY);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_CameraZoom(SnowEngine_Engine *engine, float delta);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_CameraFocus(
    SnowEngine_Engine *engine, SnowEngine_Vec3 target, float distance);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_CameraGetMatrices(
    SnowEngine_Engine *engine, SnowEngine_CameraMatrices *outMatrices);

/* ── Scene Entities & Components ────────────────────────────────────────── */

/* Pass outEntities == NULL to query the required count in *inOutCount. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_SceneGetEntities(
    SnowEngine_Engine *engine, SnowEngine_EntityInfo *outEntities,
    uint32_t *inOutCount);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityCreate(
    SnowEngine_Engine *engine, const char *tag, uint32_t *outEntityId);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_EntityDestroy(SnowEngine_Engine *engine, uint32_t entityId);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityDuplicate(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t *outNewEntityId);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetTag(
    SnowEngine_Engine *engine, uint32_t entityId, const char *tag);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetVisible(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t visibility);

/* Sets parentId as the parent of entityId, or unparents entityId when
   parentId == SNOWENGINE_INVALID_ENTITY_ID. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetParent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t parentId);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityAddComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t component);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityRemoveComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t component);

/* Transform */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_EntityGetTransform(SnowEngine_Engine *engine, uint32_t entityId,
                              SnowEngine_Transform *outTransform);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_EntitySetTransform(SnowEngine_Engine *engine, uint32_t entityId,
                              const SnowEngine_Transform *transform);

/* Model & Materials */

/* Pass buffer == NULL to query the required size in *inOutSize. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL
SnowEngine_EntityGetModelPath(SnowEngine_Engine *engine, uint32_t entityId,
                              char *buffer, uint32_t *inOutSize);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetModel(
    SnowEngine_Engine *engine, uint32_t entityId, const char *manifestPath);

/* Pass outSlots == NULL to query count in *inOutCount. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityGetMaterialSlots(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_MaterialSlotInfo *outSlots, uint32_t *inOutCount);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityGetMaterialTexturePath(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, char *buffer,
    uint32_t *inOutSize);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetMaterialSettings(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const SnowEngine_MaterialSettings *settings,
    uint32_t writeFlags /* SnowEngine_WriteFlags */);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetMaterialTexture(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, const char *texturePath,
    uint32_t writeFlags /* SnowEngine_WriteFlags */);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityCreateMaterialInstance(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *suggestedName, char *buffer,
    uint32_t *inOutSize);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityAssignMaterial(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *materialManifestPath);

/* Standalone Material Manifest Editing (Asset Browser) */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_MaterialGetManifestInfo(
    SnowEngine_Engine *engine, const char *manifestPath,
    SnowEngine_MaterialSlotInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_MaterialGetManifestTexturePath(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, char *buffer, uint32_t *inOutSize);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_MaterialSetManifestSettings(
    SnowEngine_Engine *engine, const char *manifestPath,
    const SnowEngine_MaterialSettings *settings,
    uint32_t writeFlags /* SnowEngine_WriteFlags */);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_MaterialSetManifestTexture(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, const char *texturePath,
    uint32_t writeFlags /* SnowEngine_WriteFlags */);

/* Lights */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntityGetLight(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t type,
    SnowEngine_LightData *outData);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_EntitySetLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_LightData *data);

/* ── Assets ─────────────────────────────────────────────────────────────── */

/* Pass buffer == NULL to query the required size in *inOutSize. */
SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_AssetImportModel(
    SnowEngine_Engine *engine, const char *sourcePath, const char *optionalName,
    char *buffer, uint32_t *inOutSize);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_AssetReimportModel(
    SnowEngine_Engine *engine, const char *manifestPath);

/* ── Graphics Settings & Telemetry ──────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_GraphicsGetSettings(
    SnowEngine_Engine *engine, SnowEngine_RenderSettings *outSettings);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_GraphicsSetSettings(
    SnowEngine_Engine *engine, const SnowEngine_RenderSettings *settings);

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_GraphicsGetPerformanceStats(
    SnowEngine_Engine *engine, SnowEngine_PerformanceStats *outStats);

/* ── Viewport Picking ───────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SNOWENGINE_CALL SnowEngine_PickEntity(
    SnowEngine_Engine *engine, float normalizedX, float normalizedY,
    SnowEngine_PickResult *outResult);
