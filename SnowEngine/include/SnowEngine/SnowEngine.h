#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#define SNOWENGINE_API extern "C" __declspec(dllexport)
#else
#define SNOWENGINE_API extern "C" __attribute__((visibility("default")))
#endif

#define SNOWENGINE_API_VERSION 2u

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
    SE_ERROR_IO = 10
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

typedef enum SnowEngine_ComponentFlags {
    SE_COMP_NONE = 0,
    SE_COMP_TAG = 1u << 0,
    SE_COMP_TRANSFORM = 1u << 1,
    SE_COMP_MODEL = 1u << 2,
    SE_COMP_DIRECTIONAL_LIGHT = 1u << 3,
    SE_COMP_POINT_LIGHT = 1u << 4,
    SE_COMP_SPOT_LIGHT = 1u << 5
} SnowEngine_ComponentFlags;

typedef enum SnowEngine_ComponentType {
    SE_COMPONENT_TRANSFORM = 1,
    SE_COMPONENT_MODEL = 2,
    SE_COMPONENT_DIRECTIONAL_LIGHT = 3,
    SE_COMPONENT_POINT_LIGHT = 4,
    SE_COMPONENT_SPOT_LIGHT = 5
} SnowEngine_ComponentType;

typedef struct SnowEngine_Engine SnowEngine_Engine;

typedef void (*SnowEngine_LogCallback)(uint32_t level, const char *message,
                                       void *userData);

typedef struct SnowEngine_Vec3 {
    float X;
    float Y;
    float Z;
} SnowEngine_Vec3;

typedef struct SnowEngine_EngineConfig {
    uint32_t StructSize;
    uint32_t ApiVersion;
    const char *EngineAssetsRoot;
    const char *CacheRoot;
    uint32_t Backend;        /* SnowEngine_Backend */
    uint32_t FramesInFlight; /* 0 selects the engine default */
    uint32_t InitialWidth;
    uint32_t InitialHeight;
    uint32_t Flags; /* SE_ENGINE_FLAG_* */
    uint32_t Reserved[8];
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
    uint64_t Reserved[4];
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
    uint32_t ComponentMask; /* SnowEngine_ComponentFlags */
    uint32_t Visible;       /* 0 or 1 */
    uint32_t Reserved;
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
    char AlbedoTexture[512];
    char NormalTexture[512];
    char MetallicRoughnessTexture[512];
    char AmbientOcclusionTexture[512];
    char EmissionTexture[512];
} SnowEngine_MaterialSlotInfo;

typedef struct SnowEngine_DirectionalLightData {
    SnowEngine_Vec3 Direction;
    SnowEngine_Vec3 Color;
    float Intensity;
} SnowEngine_DirectionalLightData;

typedef struct SnowEngine_PointLightData {
    SnowEngine_Vec3 Position;
    SnowEngine_Vec3 Color;
    float Radius;
    float Intensity;
    float Falloff;
} SnowEngine_PointLightData;

typedef struct SnowEngine_SpotLightData {
    SnowEngine_Vec3 Position;
    SnowEngine_Vec3 Direction;
    SnowEngine_Vec3 Color;
    float InnerCutoffDegrees;
    float OuterCutoffDegrees;
    float Intensity;
    float Radius;
    float Falloff;
} SnowEngine_SpotLightData;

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

SNOWENGINE_API SnowEngine_Result SnowEngine_EngineCreate(
    const SnowEngine_EngineConfig *config, SnowEngine_Engine **outEngine);

SNOWENGINE_API void SnowEngine_EngineDestroy(SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SnowEngine_SetViewport(
    SnowEngine_Engine *engine, uint32_t width, uint32_t height);

SNOWENGINE_API SnowEngine_Result SnowEngine_Step(SnowEngine_Engine *engine,
                                                 float dt);

SNOWENGINE_API SnowEngine_Result SnowEngine_TryAcquireFrame(
    SnowEngine_Engine *engine, SnowEngine_FrameView *outFrame);

SNOWENGINE_API SnowEngine_Result SnowEngine_ReleaseFrame(
    SnowEngine_Engine *engine, const SnowEngine_FrameView *frame);

SNOWENGINE_API SnowEngine_Result SnowEngine_SetLogCallback(
    SnowEngine_Engine *engine, SnowEngine_LogCallback callback, void *userData);

/* ── Project & Multi-Scene Management ───────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectCreate(
    SnowEngine_Engine *engine, const char *directoryPath, const char *name);

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectLoad(
    SnowEngine_Engine *engine, const char *directoryPath);

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectSave(
    SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectClose(
    SnowEngine_Engine *engine);

SNOWENGINE_API SnowEngine_Result SnowEngine_ProjectGetInfo(
    SnowEngine_Engine *engine, SnowEngine_ProjectInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetCount(
    SnowEngine_Engine *engine, uint32_t *outCount);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetInfo(
    SnowEngine_Engine *engine, uint32_t index, SnowEngine_SceneInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneCreate(
    SnowEngine_Engine *engine, const char *name, uint32_t activate,
    uint32_t *outIndex);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneSetActive(
    SnowEngine_Engine *engine, uint32_t index);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneRename(
    SnowEngine_Engine *engine, uint32_t index, const char *name);

SNOWENGINE_API SnowEngine_Result SnowEngine_SceneDelete(
    SnowEngine_Engine *engine, uint32_t index);

/* ── Editor Camera ──────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetState(
    SnowEngine_Engine *engine, SnowEngine_CameraState *outState);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraSetState(
    SnowEngine_Engine *engine, const SnowEngine_CameraState *state);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraOrbit(
    SnowEngine_Engine *engine, float deltaX, float deltaY);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraPan(
    SnowEngine_Engine *engine, float deltaX, float deltaY);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraZoom(
    SnowEngine_Engine *engine, float delta);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraFocus(
    SnowEngine_Engine *engine, SnowEngine_Vec3 target, float distance);

SNOWENGINE_API SnowEngine_Result SnowEngine_CameraGetMatrices(
    SnowEngine_Engine *engine, SnowEngine_CameraMatrices *outMatrices);

/* ── Scene Entities & Components ────────────────────────────────────────── */

/* Pass outEntities == NULL to query the required count in *inOutCount. */
SNOWENGINE_API SnowEngine_Result SnowEngine_SceneGetEntities(
    SnowEngine_Engine *engine, SnowEngine_EntityInfo *outEntities,
    uint32_t *inOutCount);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreate(
    SnowEngine_Engine *engine, const char *tag, uint32_t *outEntityId);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityDestroy(
    SnowEngine_Engine *engine, uint32_t entityId);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityDuplicate(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t *outNewEntityId);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetTag(
    SnowEngine_Engine *engine, uint32_t entityId, const char *tag);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetVisible(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t visible);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAddComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityRemoveComponent(
    SnowEngine_Engine *engine, uint32_t entityId, uint32_t componentType);

/* Transform */
SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetTransform(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_Transform *outTransform);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetTransform(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_Transform *transform);

/* Model & Materials */
SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetModelPath(
    SnowEngine_Engine *engine, uint32_t entityId, char *outBuffer,
    uint32_t bufferSize);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetModel(
    SnowEngine_Engine *engine, uint32_t entityId, const char *manifestPath);

/* Pass outSlots == NULL to query count in *inOutCount. */
SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetMaterialSlots(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_MaterialSlotInfo *outSlots, uint32_t *inOutCount);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialSettings(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const SnowEngine_MaterialSettings *settings,
    uint32_t saveToDisk);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetMaterialTexture(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *bindingName, const char *texturePath,
    uint32_t saveToDisk);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityCreateMaterialInstance(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *suggestedName, char *outManifestPath,
    uint32_t outManifestPathSize);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityAssignMaterial(
    SnowEngine_Engine *engine, uint32_t entityId, const char *nodePath,
    uint32_t slotIndex, const char *materialManifestPath);

/* Standalone Material Manifest Editing (Asset Browser) */
SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialGetManifestInfo(
    SnowEngine_Engine *engine, const char *manifestPath,
    SnowEngine_MaterialSlotInfo *outInfo);

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestSettings(
    SnowEngine_Engine *engine, const char *manifestPath,
    const SnowEngine_MaterialSettings *settings, uint32_t saveToDisk);

SNOWENGINE_API SnowEngine_Result SnowEngine_MaterialSetManifestTexture(
    SnowEngine_Engine *engine, const char *manifestPath,
    const char *bindingName, const char *texturePath, uint32_t saveToDisk);

/* Lights */
SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetDirectionalLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_DirectionalLightData *outData);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetDirectionalLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_DirectionalLightData *data);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetPointLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_PointLightData *outData);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetPointLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_PointLightData *data);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntityGetSpotLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    SnowEngine_SpotLightData *outData);

SNOWENGINE_API SnowEngine_Result SnowEngine_EntitySetSpotLight(
    SnowEngine_Engine *engine, uint32_t entityId,
    const SnowEngine_SpotLightData *data);

/* ── Assets ─────────────────────────────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetImportModel(
    SnowEngine_Engine *engine, const char *sourcePath,
    const char *optionalName, char *outManifestPath,
    uint32_t outManifestPathSize);

SNOWENGINE_API SnowEngine_Result SnowEngine_AssetReimportModel(
    SnowEngine_Engine *engine, const char *manifestPath);

/* ── Graphics Settings & Telemetry ──────────────────────────────────────── */

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetSettings(
    SnowEngine_Engine *engine, SnowEngine_RenderSettings *outSettings);

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsSetSettings(
    SnowEngine_Engine *engine, const SnowEngine_RenderSettings *settings);

SNOWENGINE_API SnowEngine_Result SnowEngine_GraphicsGetPerformanceStats(
    SnowEngine_Engine *engine, SnowEngine_PerformanceStats *outStats);
