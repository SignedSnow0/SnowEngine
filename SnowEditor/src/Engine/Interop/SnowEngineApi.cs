using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop;

/// <summary>
/// Hand-written ergonomic facade over the ClangSharp-generated raw bindings in
/// Generated/SnowEngine.Generated.cs. Editor code should call these wrappers
/// (and the string helpers in SnowEngineApi.Helpers.cs) rather than the raw
/// SnowEngineNative methods directly.
/// </summary>
internal static unsafe partial class SnowEngineApi
{
    public const uint ApiVersion = SnowEngineNative.SNOWENGINE_API_VERSION;
    public const uint InvalidEntityId = SnowEngineNative.SNOWENGINE_INVALID_ENTITY_ID;

    private static SnowEngineEngine* Native(IntPtr engine) => (SnowEngineEngine*)engine;

    private sealed class NativeUtf8 : IDisposable
    {
        public sbyte* Ptr;

        public NativeUtf8(string? value)
        {
            Ptr = value == null ? null : (sbyte*)Marshal.StringToCoTaskMemUTF8(value);
        }

        public void Dispose()
        {
            if (Ptr != null)
            {
                Marshal.FreeCoTaskMem((IntPtr)Ptr);
                Ptr = null;
            }
        }
    }

    /* ── Lifecycle & Frame Readback ─────────────────────────────────────── */

    public static SnowEngineResult EngineCreate(
        in SnowEngineConfig config,
        out IntPtr outEngine)
    {
        var local = config;
        SnowEngineEngine* nativeOut = null;
        var result = SnowEngineNative.SnowEngine_EngineCreate(&local, &nativeOut);
        outEngine = (IntPtr)nativeOut;
        return result;
    }

    public static SnowEngineResult EngineDestroy(IntPtr engine) =>
        SnowEngineNative.SnowEngine_EngineDestroy(Native(engine));

    public static SnowEngineResult SetViewport(IntPtr engine, uint width, uint height) =>
        SnowEngineNative.SnowEngine_SetViewport(Native(engine), width, height);

    public static SnowEngineResult Step(IntPtr engine, float dtSeconds) =>
        SnowEngineNative.SnowEngine_Step(Native(engine), dtSeconds);

    public static SnowEngineResult TryAcquireFrame(
        IntPtr engine,
        out SnowEngineFrameView outFrame)
    {
        SnowEngineFrameView frame = default;
        var result = SnowEngineNative.SnowEngine_TryAcquireFrame(Native(engine), &frame);
        outFrame = frame;
        return result;
    }

    public static SnowEngineResult ReleaseFrame(IntPtr engine, ulong leaseId) =>
        SnowEngineNative.SnowEngine_ReleaseFrame(Native(engine), leaseId);

    public static SnowEngineResult SetLogCallback(
        IntPtr engine,
        IntPtr callback,
        IntPtr userData) =>
        SnowEngineNative.SnowEngine_SetLogCallback(
            Native(engine),
            (delegate* unmanaged[Cdecl]<uint, sbyte*, void*, void>)callback,
            (void*)userData);

    public static SnowEngineResult GetLastError(
        IntPtr engine,
        byte* buffer,
        ref uint inOutSize)
    {
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_GetLastError(
            Native(engine), (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    /* ── Project & Multi-Scene Management ───────────────────────────────── */

    public static SnowEngineResult ProjectCreate(IntPtr engine, string directoryPath, string? name)
    {
        using var path = new NativeUtf8(directoryPath);
        using var nativeName = new NativeUtf8(name);
        return SnowEngineNative.SnowEngine_ProjectCreate(Native(engine), path.Ptr, nativeName.Ptr);
    }

    public static SnowEngineResult ProjectLoad(IntPtr engine, string directoryPath)
    {
        using var path = new NativeUtf8(directoryPath);
        return SnowEngineNative.SnowEngine_ProjectLoad(Native(engine), path.Ptr);
    }

    public static SnowEngineResult ProjectSave(IntPtr engine) =>
        SnowEngineNative.SnowEngine_ProjectSave(Native(engine));

    public static SnowEngineResult ProjectClose(IntPtr engine) =>
        SnowEngineNative.SnowEngine_ProjectClose(Native(engine));

    public static SnowEngineResult ProjectGetInfo(
        IntPtr engine,
        out SnowEngineProjectInfo outInfo)
    {
        SnowEngineProjectInfo info = default;
        var result = SnowEngineNative.SnowEngine_ProjectGetInfo(Native(engine), &info);
        outInfo = info;
        return result;
    }

    public static SnowEngineResult SceneGetInfo(
        IntPtr engine,
        uint index,
        out SnowEngineSceneInfo outInfo)
    {
        SnowEngineSceneInfo info = default;
        var result = SnowEngineNative.SnowEngine_SceneGetInfo(Native(engine), index, &info);
        outInfo = info;
        return result;
    }

    public static SnowEngineResult SceneCreate(
        IntPtr engine,
        string? name,
        SnowEngineSceneFlags flags,
        out uint outIndex)
    {
        using var nativeName = new NativeUtf8(name);
        uint index = 0;
        var result = SnowEngineNative.SnowEngine_SceneCreate(
            Native(engine), nativeName.Ptr, (uint)flags, &index);
        outIndex = index;
        return result;
    }

    public static SnowEngineResult SceneSetActive(IntPtr engine, uint index) =>
        SnowEngineNative.SnowEngine_SceneSetActive(Native(engine), index);

    public static SnowEngineResult SceneRename(IntPtr engine, uint index, string name)
    {
        using var nativeName = new NativeUtf8(name);
        return SnowEngineNative.SnowEngine_SceneRename(Native(engine), index, nativeName.Ptr);
    }

    public static SnowEngineResult SceneDelete(IntPtr engine, uint index) =>
        SnowEngineNative.SnowEngine_SceneDelete(Native(engine), index);

    /* ── Editor Camera ──────────────────────────────────────────────────── */

    public static SnowEngineResult CameraGetState(
        IntPtr engine,
        out SnowEngineCameraState outState)
    {
        SnowEngineCameraState state = default;
        var result = SnowEngineNative.SnowEngine_CameraGetState(Native(engine), &state);
        outState = state;
        return result;
    }

    public static SnowEngineResult CameraSetState(
        IntPtr engine,
        in SnowEngineCameraState state)
    {
        var local = state;
        return SnowEngineNative.SnowEngine_CameraSetState(Native(engine), &local);
    }

    public static SnowEngineResult CameraOrbit(IntPtr engine, float deltaX, float deltaY) =>
        SnowEngineNative.SnowEngine_CameraOrbit(Native(engine), deltaX, deltaY);

    public static SnowEngineResult CameraPan(IntPtr engine, float deltaX, float deltaY) =>
        SnowEngineNative.SnowEngine_CameraPan(Native(engine), deltaX, deltaY);

    public static SnowEngineResult CameraZoom(IntPtr engine, float delta) =>
        SnowEngineNative.SnowEngine_CameraZoom(Native(engine), delta);

    public static SnowEngineResult CameraFocus(
        IntPtr engine,
        SnowEngineVec3 target,
        float distance) =>
        SnowEngineNative.SnowEngine_CameraFocus(Native(engine), target, distance);

    public static SnowEngineResult CameraGetMatrices(
        IntPtr engine,
        out SnowEngineCameraMatrices outMatrices)
    {
        SnowEngineCameraMatrices matrices = default;
        var result = SnowEngineNative.SnowEngine_CameraGetMatrices(Native(engine), &matrices);
        outMatrices = matrices;
        return result;
    }

    /* ── Scene Entities & Components ────────────────────────────────────── */

    public static SnowEngineResult SceneGetEntities(
        IntPtr engine,
        SnowEngineEntityInfo* outEntities,
        ref uint inOutCount)
    {
        uint count = inOutCount;
        var result = SnowEngineNative.SnowEngine_SceneGetEntities(
            Native(engine), outEntities, &count);
        inOutCount = count;
        return result;
    }

    public static SnowEngineResult EntityCreate(
        IntPtr engine,
        string? tag,
        out uint outEntityId)
    {
        using var nativeTag = new NativeUtf8(tag);
        uint entityId = 0;
        var result = SnowEngineNative.SnowEngine_EntityCreate(
            Native(engine), nativeTag.Ptr, &entityId);
        outEntityId = entityId;
        return result;
    }

    public static SnowEngineResult EntityDestroy(IntPtr engine, uint entityId) =>
        SnowEngineNative.SnowEngine_EntityDestroy(Native(engine), entityId);

    public static SnowEngineResult EntityDuplicate(
        IntPtr engine,
        uint entityId,
        out uint outNewEntityId)
    {
        uint newId = 0;
        var result = SnowEngineNative.SnowEngine_EntityDuplicate(
            Native(engine), entityId, &newId);
        outNewEntityId = newId;
        return result;
    }

    public static SnowEngineResult EntitySetTag(IntPtr engine, uint entityId, string tag)
    {
        using var nativeTag = new NativeUtf8(tag);
        return SnowEngineNative.SnowEngine_EntitySetTag(Native(engine), entityId, nativeTag.Ptr);
    }

    public static SnowEngineResult EntitySetVisible(
        IntPtr engine,
        uint entityId,
        SnowEngineVisibility visibility) =>
        SnowEngineNative.SnowEngine_EntitySetVisible(Native(engine), entityId, (uint)visibility);

    public static SnowEngineResult EntitySetParent(
        IntPtr engine,
        uint entityId,
        uint parentId) =>
        SnowEngineNative.SnowEngine_EntitySetParent(Native(engine), entityId, parentId);

    public static SnowEngineResult EntityAddComponent(
        IntPtr engine,
        uint entityId,
        SnowEngineComponent component) =>
        SnowEngineNative.SnowEngine_EntityAddComponent(Native(engine), entityId, (uint)component);

    public static SnowEngineResult EntityRemoveComponent(
        IntPtr engine,
        uint entityId,
        SnowEngineComponent component) =>
        SnowEngineNative.SnowEngine_EntityRemoveComponent(Native(engine), entityId, (uint)component);

    /* Transform */

    public static SnowEngineResult EntityGetTransform(
        IntPtr engine,
        uint entityId,
        out SnowEngineTransform outTransform)
    {
        SnowEngineTransform transform = default;
        var result = SnowEngineNative.SnowEngine_EntityGetTransform(
            Native(engine), entityId, &transform);
        outTransform = transform;
        return result;
    }

    public static SnowEngineResult EntitySetTransform(
        IntPtr engine,
        uint entityId,
        in SnowEngineTransform transform)
    {
        var local = transform;
        return SnowEngineNative.SnowEngine_EntitySetTransform(Native(engine), entityId, &local);
    }

    /* Model & Materials */

    public static SnowEngineResult EntityGetModelPath(
        IntPtr engine,
        uint entityId,
        byte* buffer,
        ref uint inOutSize)
    {
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_EntityGetModelPath(
            Native(engine), entityId, (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    public static SnowEngineResult EntitySetModel(
        IntPtr engine,
        uint entityId,
        string manifestPath)
    {
        using var path = new NativeUtf8(manifestPath);
        return SnowEngineNative.SnowEngine_EntitySetModel(Native(engine), entityId, path.Ptr);
    }

    public static SnowEngineResult EntityGetMaterialSlots(
        IntPtr engine,
        uint entityId,
        SnowEngineMaterialSlotInfo* outSlots,
        ref uint inOutCount)
    {
        uint count = inOutCount;
        var result = SnowEngineNative.SnowEngine_EntityGetMaterialSlots(
            Native(engine), entityId, outSlots, &count);
        inOutCount = count;
        return result;
    }

    public static SnowEngineResult EntityGetMaterialTexturePath(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string bindingName,
        byte* buffer,
        ref uint inOutSize)
    {
        using var nativeNode = new NativeUtf8(nodePath);
        using var nativeBinding = new NativeUtf8(bindingName);
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_EntityGetMaterialTexturePath(
            Native(engine), entityId, nativeNode.Ptr, slotIndex, nativeBinding.Ptr,
            (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    public static SnowEngineResult EntitySetMaterialSettings(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        in SnowEngineMaterialSettings settings,
        SnowEngineWriteFlags writeFlags)
    {
        using var nativeNode = new NativeUtf8(nodePath);
        var local = settings;
        return SnowEngineNative.SnowEngine_EntitySetMaterialSettings(
            Native(engine), entityId, nativeNode.Ptr, slotIndex, &local, (uint)writeFlags);
    }

    public static SnowEngineResult EntitySetMaterialTexture(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string bindingName,
        string? texturePath,
        SnowEngineWriteFlags writeFlags)
    {
        using var nativeNode = new NativeUtf8(nodePath);
        using var nativeBinding = new NativeUtf8(bindingName);
        using var nativeTexture = new NativeUtf8(texturePath);
        return SnowEngineNative.SnowEngine_EntitySetMaterialTexture(
            Native(engine), entityId, nativeNode.Ptr, slotIndex, nativeBinding.Ptr,
            nativeTexture.Ptr, (uint)writeFlags);
    }

    public static SnowEngineResult EntityCreateMaterialInstance(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string? suggestedName,
        byte* buffer,
        ref uint inOutSize)
    {
        using var nativeNode = new NativeUtf8(nodePath);
        using var nativeName = new NativeUtf8(suggestedName);
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_EntityCreateMaterialInstance(
            Native(engine), entityId, nativeNode.Ptr, slotIndex, nativeName.Ptr,
            (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    public static SnowEngineResult EntityAssignMaterial(
        IntPtr engine,
        uint entityId,
        string nodePath,
        uint slotIndex,
        string materialManifestPath)
    {
        using var nativeNode = new NativeUtf8(nodePath);
        using var nativePath = new NativeUtf8(materialManifestPath);
        return SnowEngineNative.SnowEngine_EntityAssignMaterial(
            Native(engine), entityId, nativeNode.Ptr, slotIndex, nativePath.Ptr);
    }

    /* Standalone Material Manifests */

    public static SnowEngineResult MaterialGetManifestInfo(
        IntPtr engine,
        string manifestPath,
        out SnowEngineMaterialSlotInfo outInfo)
    {
        using var nativePath = new NativeUtf8(manifestPath);
        SnowEngineMaterialSlotInfo info = default;
        var result = SnowEngineNative.SnowEngine_MaterialGetManifestInfo(
            Native(engine), nativePath.Ptr, &info);
        outInfo = info;
        return result;
    }

    public static SnowEngineResult MaterialGetManifestTexturePath(
        IntPtr engine,
        string manifestPath,
        string bindingName,
        byte* buffer,
        ref uint inOutSize)
    {
        using var nativePath = new NativeUtf8(manifestPath);
        using var nativeBinding = new NativeUtf8(bindingName);
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_MaterialGetManifestTexturePath(
            Native(engine), nativePath.Ptr, nativeBinding.Ptr, (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    public static SnowEngineResult MaterialSetManifestSettings(
        IntPtr engine,
        string manifestPath,
        in SnowEngineMaterialSettings settings,
        SnowEngineWriteFlags writeFlags)
    {
        using var nativePath = new NativeUtf8(manifestPath);
        var local = settings;
        return SnowEngineNative.SnowEngine_MaterialSetManifestSettings(
            Native(engine), nativePath.Ptr, &local, (uint)writeFlags);
    }

    public static SnowEngineResult MaterialSetManifestTexture(
        IntPtr engine,
        string manifestPath,
        string bindingName,
        string? texturePath,
        SnowEngineWriteFlags writeFlags)
    {
        using var nativePath = new NativeUtf8(manifestPath);
        using var nativeBinding = new NativeUtf8(bindingName);
        using var nativeTexture = new NativeUtf8(texturePath);
        return SnowEngineNative.SnowEngine_MaterialSetManifestTexture(
            Native(engine), nativePath.Ptr, nativeBinding.Ptr, nativeTexture.Ptr,
            (uint)writeFlags);
    }

    /* Lights */

    public static SnowEngineResult EntityGetLight(
        IntPtr engine,
        uint entityId,
        SnowEngineComponent type,
        out SnowEngineLightData outData)
    {
        SnowEngineLightData data = default;
        var result = SnowEngineNative.SnowEngine_EntityGetLight(
            Native(engine), entityId, (uint)type, &data);
        outData = data;
        return result;
    }

    public static SnowEngineResult EntitySetLight(
        IntPtr engine,
        uint entityId,
        in SnowEngineLightData data)
    {
        var local = data;
        return SnowEngineNative.SnowEngine_EntitySetLight(Native(engine), entityId, &local);
    }

    /* ── Assets ─────────────────────────────────────────────────────────── */

    public static SnowEngineResult AssetImportModel(
        IntPtr engine,
        string sourcePath,
        string? optionalName,
        byte* buffer,
        ref uint inOutSize)
    {
        using var nativeSource = new NativeUtf8(sourcePath);
        using var nativeName = new NativeUtf8(optionalName);
        uint size = inOutSize;
        var result = SnowEngineNative.SnowEngine_AssetImportModel(
            Native(engine), nativeSource.Ptr, nativeName.Ptr, (sbyte*)buffer, &size);
        inOutSize = size;
        return result;
    }

    public static SnowEngineResult AssetReimportModel(IntPtr engine, string manifestPath)
    {
        using var nativePath = new NativeUtf8(manifestPath);
        return SnowEngineNative.SnowEngine_AssetReimportModel(Native(engine), nativePath.Ptr);
    }

    /* ── Graphics Settings & Telemetry ──────────────────────────────────── */

    public static SnowEngineResult GraphicsGetSettings(
        IntPtr engine,
        out SnowEngineRenderSettings outSettings)
    {
        SnowEngineRenderSettings settings = default;
        var result = SnowEngineNative.SnowEngine_GraphicsGetSettings(Native(engine), &settings);
        outSettings = settings;
        return result;
    }

    public static SnowEngineResult GraphicsSetSettings(
        IntPtr engine,
        in SnowEngineRenderSettings settings)
    {
        var local = settings;
        return SnowEngineNative.SnowEngine_GraphicsSetSettings(Native(engine), &local);
    }

    public static SnowEngineResult GraphicsGetPerformanceStats(
        IntPtr engine,
        out SnowEnginePerformanceStats outStats)
    {
        SnowEnginePerformanceStats stats = default;
        var result = SnowEngineNative.SnowEngine_GraphicsGetPerformanceStats(
            Native(engine), &stats);
        outStats = stats;
        return result;
    }

    /* ── Viewport Picking ───────────────────────────────────────────────── */

    public static SnowEngineResult PickEntity(
        IntPtr engine,
        float normalizedX,
        float normalizedY,
        out SnowEnginePickResult outResult)
    {
        SnowEnginePickResult picked = default;
        var result = SnowEngineNative.SnowEngine_PickEntity(
            Native(engine), normalizedX, normalizedY, &picked);
        outResult = picked;
        return result;
    }
}
