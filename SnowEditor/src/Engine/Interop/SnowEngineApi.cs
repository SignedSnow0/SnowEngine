using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop;

internal static unsafe partial class SnowEngineApi
{
    public const uint ApiVersion = 2u;

    /* ── Lifecycle & Frame Readback ─────────────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EngineCreate")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EngineCreate(
        in SnowEngineConfig config,
        out IntPtr outEngine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EngineDestroy")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial void EngineDestroy(IntPtr engine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SetViewport")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SetViewport(
        IntPtr engine,
        uint width,
        uint height);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_Step")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult Step(
        IntPtr engine,
        float dtSeconds);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_TryAcquireFrame")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult TryAcquireFrame(
        IntPtr engine,
        out SnowEngineFrameView outFrame);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ReleaseFrame")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ReleaseFrame(
        IntPtr engine,
        in SnowEngineFrameView frame);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SetLogCallback")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SetLogCallback(
        IntPtr engine,
        IntPtr callback,
        IntPtr userData);

    /* ── Project & Multi-Scene Management ───────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ProjectCreate", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ProjectCreate(
        IntPtr engine,
        string directoryPath,
        string? name);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ProjectLoad", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ProjectLoad(
        IntPtr engine,
        string directoryPath);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ProjectSave")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ProjectSave(IntPtr engine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ProjectClose")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ProjectClose(IntPtr engine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ProjectGetInfo")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult ProjectGetInfo(
        IntPtr engine,
        out SnowEngineProjectInfo outInfo);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneGetCount")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneGetCount(
        IntPtr engine,
        out uint outCount);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneGetInfo")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneGetInfo(
        IntPtr engine,
        uint index,
        out SnowEngineSceneInfo outInfo);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneCreate", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneCreate(
        IntPtr engine,
        string? name,
        uint activate,
        out uint outIndex);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneSetActive")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneSetActive(
        IntPtr engine,
        uint index);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneRename", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneRename(
        IntPtr engine,
        uint index,
        string name);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneDelete")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneDelete(
        IntPtr engine,
        uint index);

    /* ── Editor Camera ──────────────────────────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraGetState")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraGetState(
        IntPtr engine,
        out SnowEngineCameraState outState);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraSetState")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraSetState(
        IntPtr engine,
        in SnowEngineCameraState state);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraOrbit")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraOrbit(
        IntPtr engine,
        float deltaX,
        float deltaY);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraPan")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraPan(
        IntPtr engine,
        float deltaX,
        float deltaY);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraZoom")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraZoom(
        IntPtr engine,
        float delta);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraFocus")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraFocus(
        IntPtr engine,
        SnowEngineVec3 target,
        float distance);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_CameraGetMatrices")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult CameraGetMatrices(
        IntPtr engine,
        out SnowEngineCameraMatrices outMatrices);

    /* ── Scene Entities & Components ────────────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SceneGetEntities")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult SceneGetEntities(
        IntPtr engine,
        SnowEngineEntityInfo* outEntities,
        ref uint inOutCount);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityCreate", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityCreate(
        IntPtr engine,
        string? tag,
        out uint outEntityId);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityDestroy")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityDestroy(
        IntPtr engine,
        uint entityId);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityDuplicate")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityDuplicate(
        IntPtr engine,
        uint entityId,
        out uint outNewEntityId);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetTag", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetTag(
        IntPtr engine,
        uint entityId,
        string tag);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetVisible")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetVisible(
        IntPtr engine,
        uint entityId,
        uint visible);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityAddComponent")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityAddComponent(
        IntPtr engine,
        uint entityId,
        uint componentType);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityRemoveComponent")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityRemoveComponent(
        IntPtr engine,
        uint entityId,
        uint componentType);

    /* Transform */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetTransform")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetTransform(
        IntPtr engine,
        uint entityId,
        out SnowEngineTransform outTransform);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetTransform")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetTransform(
        IntPtr engine,
        uint entityId,
        in SnowEngineTransform transform);

    /* Model & Materials */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetModelPath")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetModelPath(
        IntPtr engine,
        uint entityId,
        byte* outBuffer,
        uint bufferSize);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetModel", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetModel(
        IntPtr engine,
        uint entityId,
        string manifestPath);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetMaterialSlots")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetMaterialSlots(
        IntPtr engine,
        uint entityId,
        SnowEngineMaterialSlotInfo* outSlots,
        ref uint inOutCount);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetMaterialSettings", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetMaterialSettings(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        in SnowEngineMaterialSettings settings,
        uint saveToDisk);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetMaterialTexture", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetMaterialTexture(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string bindingName,
        string? texturePath,
        uint saveToDisk);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityCreateMaterialInstance", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityCreateMaterialInstance(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string? suggestedName,
        byte* outManifestPath,
        uint outManifestPathSize);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityAssignMaterial", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityAssignMaterial(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string materialManifestPath);

    /* Standalone Material Manifests */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_MaterialGetManifestInfo", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult MaterialGetManifestInfo(
        IntPtr engine,
        string manifestPath,
        out SnowEngineMaterialSlotInfo outInfo);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_MaterialSetManifestSettings", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult MaterialSetManifestSettings(
        IntPtr engine,
        string manifestPath,
        in SnowEngineMaterialSettings settings,
        uint saveToDisk);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_MaterialSetManifestTexture", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult MaterialSetManifestTexture(
        IntPtr engine,
        string manifestPath,
        string bindingName,
        string? texturePath,
        uint saveToDisk);

    /* Lights */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetDirectionalLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetDirectionalLight(
        IntPtr engine,
        uint entityId,
        out SnowEngineDirectionalLightData outData);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetDirectionalLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetDirectionalLight(
        IntPtr engine,
        uint entityId,
        in SnowEngineDirectionalLightData data);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetPointLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetPointLight(
        IntPtr engine,
        uint entityId,
        out SnowEnginePointLightData outData);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetPointLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetPointLight(
        IntPtr engine,
        uint entityId,
        in SnowEnginePointLightData data);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntityGetSpotLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntityGetSpotLight(
        IntPtr engine,
        uint entityId,
        out SnowEngineSpotLightData outData);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EntitySetSpotLight")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult EntitySetSpotLight(
        IntPtr engine,
        uint entityId,
        in SnowEngineSpotLightData data);

    /* ── Assets ─────────────────────────────────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_AssetImportModel", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult AssetImportModel(
        IntPtr engine,
        string sourcePath,
        string? optionalName,
        byte* outManifestPath,
        uint outManifestPathSize);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_AssetReimportModel", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult AssetReimportModel(
        IntPtr engine,
        string manifestPath);

    /* ── Graphics Settings & Telemetry ──────────────────────────────────── */

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_GraphicsGetSettings")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult GraphicsGetSettings(
        IntPtr engine,
        out SnowEngineRenderSettings outSettings);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_GraphicsSetSettings")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult GraphicsSetSettings(
        IntPtr engine,
        in SnowEngineRenderSettings settings);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_GraphicsGetPerformanceStats")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    public static partial SnowEngineResult GraphicsGetPerformanceStats(
        IntPtr engine,
        out SnowEnginePerformanceStats outStats);
}
