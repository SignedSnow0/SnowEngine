using System.Numerics;
using System.Runtime.InteropServices;
using System.Text;
using SnowEditor.Engine.Interop;

namespace SnowEditor.Engine;

internal sealed class EditorEngineService
{
    private readonly EngineHost _host;
    private bool _isProjectDirty;
    private ProjectSummary _currentProject = ProjectSummary.Empty;

    public EditorEngineService(EngineHost host)
    {
        _host = host;
    }

    public EngineHost Host => _host;
    public ProjectSummary CurrentProject => _currentProject;
    public bool IsProjectDirty => _isProjectDirty;

    public event Action<ProjectSummary>? ProjectChanged;
    public event Action? ScenesChanged;
    public event Action? EntitiesChanged;
    public event Action<bool>? DirtyChanged;
    public event Action? RenderSettingsChanged;
    public event Action<string>? EditorLog;

    private void MarkDirty()
    {
        if (!_currentProject.HasProject || _isProjectDirty)
        {
            return;
        }

        _isProjectDirty = true;
        DirtyChanged?.Invoke(true);
    }

    private void ClearDirty()
    {
        if (!_isProjectDirty)
        {
            return;
        }

        _isProjectDirty = false;
        DirtyChanged?.Invoke(false);
    }

    /* ── Project & Multi-Scene ──────────────────────────────────────────── */

    public async Task<bool> CreateProjectAsync(string directoryPath, string name)
    {
        var result = await _host.InvokeAsync(
            h => SnowEngineApi.ProjectCreate(h, directoryPath, name),
            requestRedrawIfPaused: true);

        if (result != SnowEngineResult.Ok)
        {
            Log($"Failed to create project '{name}' at {directoryPath} ({result}).");
            return false;
        }

        await RefreshProjectStateAsync();
        ClearDirty();
        return true;
    }

    public async Task<bool> LoadProjectAsync(string directoryPath)
    {
        var result = await _host.InvokeAsync(
            h => SnowEngineApi.ProjectLoad(h, directoryPath),
            requestRedrawIfPaused: true);

        if (result != SnowEngineResult.Ok)
        {
            Log($"Failed to load project from {directoryPath} ({result}).");
            return false;
        }

        await RefreshProjectStateAsync();
        ClearDirty();
        return true;
    }

    public async Task<bool> SaveProjectAsync()
    {
        var result = await _host.InvokeAsync(
            h => SnowEngineApi.ProjectSave(h),
            requestRedrawIfPaused: false);

        if (result != SnowEngineResult.Ok)
        {
            Log($"Failed to save project ({result}).");
            return false;
        }

        ClearDirty();
        Log($"Project '{_currentProject.Name}' saved.");
        return true;
    }

    public async Task<bool> CloseProjectAsync()
    {
        var result = await _host.InvokeAsync(
            h => SnowEngineApi.ProjectClose(h),
            requestRedrawIfPaused: true);

        if (result != SnowEngineResult.Ok)
        {
            return false;
        }

        await RefreshProjectStateAsync();
        ClearDirty();
        return true;
    }

    public async Task<ProjectSummary> GetProjectInfoAsync()
    {
        var info = await _host.InvokeAsync(ReadProjectInfo);
        _currentProject = info;
        return info;
    }

    public async Task<IReadOnlyList<SceneSummary>> GetScenesAsync()
    {
        return await _host.InvokeAsync(ReadScenes);
    }

    public async Task<uint?> CreateSceneAsync(string name, bool activate = true)
    {
        var (res, idx) = await _host.InvokeAsync(h =>
        {
            var r = SnowEngineApi.SceneCreate(h, name, activate ? SnowEngineSceneFlags.Activate : SnowEngineSceneFlags.NoActivate, out var outIdx);
            return (r, outIdx);
        }, requestRedrawIfPaused: activate);

        if (res != SnowEngineResult.Ok)
        {
            Log($"Failed to create scene '{name}' ({res}).");
            return null;
        }

        MarkDirty();
        await RefreshProjectStateAsync();
        return idx;
    }

    public async Task<bool> SetActiveSceneAsync(uint index)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.SceneSetActive(h, index),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        await RefreshProjectStateAsync();
        return true;
    }

    public async Task<bool> RenameSceneAsync(uint index, string newName)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.SceneRename(h, index, newName),
            requestRedrawIfPaused: false);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        ScenesChanged?.Invoke();
        return true;
    }

    public async Task<bool> DeleteSceneAsync(uint index)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.SceneDelete(h, index),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        await RefreshProjectStateAsync();
        return true;
    }

    private async Task RefreshProjectStateAsync()
    {
        _currentProject = await _host.InvokeAsync(ReadProjectInfo);
        ProjectChanged?.Invoke(_currentProject);
        ScenesChanged?.Invoke();
        EntitiesChanged?.Invoke();
        RenderSettingsChanged?.Invoke();
    }

    /* ── Entities & Components ──────────────────────────────────────────── */

    public Task<IReadOnlyList<EntitySnapshot>> GetEntitiesAsync() =>
        _host.InvokeAsync(ReadEntities);

    public Task<EntityDetailsDto?> GetEntityDetailsAsync(uint entityId) =>
        _host.InvokeAsync(h => ReadEntityDetails(h, entityId));

    public async Task<uint?> CreateEntityAsync(string tag, SnowEngineComponent? initialComponent = null, uint? parentId = null)
    {
        var (res, id) = await _host.InvokeAsync(h =>
        {
            var r = SnowEngineApi.EntityCreate(h, tag, out var outId);
            if (r == SnowEngineResult.Ok && initialComponent.HasValue)
            {
                SnowEngineApi.EntityAddComponent(h, outId, initialComponent.Value);
            }

            if (r == SnowEngineResult.Ok && parentId.HasValue)
            {
                SnowEngineApi.EntitySetParent(h, outId, parentId.Value);
            }

            return (r, outId);
        }, requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return null;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return id;
    }

    public async Task<uint?> CreateModelEntityAsync(string manifestPath, string? tag = null, uint? parentId = null)
    {
        var entityName = string.IsNullOrWhiteSpace(tag)
            ? StripManifestSuffix(Path.GetFileName(manifestPath))
            : tag;

        var (res, id) = await _host.InvokeAsync(h =>
        {
            var r = SnowEngineApi.EntityCreate(h, entityName, out var outId);
            if (r != SnowEngineResult.Ok)
            {
                return (r, 0u);
            }

            var modelRes = SnowEngineApi.EntitySetModel(h, outId, manifestPath);
            if (modelRes != SnowEngineResult.Ok)
            {
                SnowEngineApi.EntityDestroy(h, outId);
                return (modelRes, 0u);
            }

            if (parentId.HasValue)
            {
                SnowEngineApi.EntitySetParent(h, outId, parentId.Value);
            }

            return (SnowEngineResult.Ok, outId);
        }, requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            Log($"Failed to spawn model '{manifestPath}' ({res}).");
            return null;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return id;
    }

    public async Task<bool> SetEntityParentAsync(uint entityId, uint? parentId)
    {
        var nativeParent = parentId ?? SnowEngineApi.InvalidEntityId;
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntitySetParent(h, entityId, nativeParent),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return true;
    }

    public async Task<bool> DestroyEntityAsync(uint entityId)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntityDestroy(h, entityId),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return true;
    }

    public async Task<uint?> DuplicateEntityAsync(uint entityId)
    {
        var (res, newId) = await _host.InvokeAsync(h =>
        {
            var r = SnowEngineApi.EntityDuplicate(h, entityId, out var outId);
            return (r, outId);
        }, requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return null;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return newId;
    }

    public void SetEntityTag(uint entityId, string tag)
    {
        _host.PostCommand(h => SnowEngineApi.EntitySetTag(h, entityId, tag), requestRedrawIfPaused: false);
        MarkDirty();
    }

    public void SetEntityVisible(uint entityId, bool visible)
    {
        _host.PostCommand(h => SnowEngineApi.EntitySetVisible(h, entityId, visible ? SnowEngineVisibility.Visible : SnowEngineVisibility.Hidden), requestRedrawIfPaused: true);
        MarkDirty();
    }

    public async Task<bool> AddComponentAsync(uint entityId, SnowEngineComponent componentType)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntityAddComponent(h, entityId, componentType),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return true;
    }

    public async Task<bool> RemoveComponentAsync(uint entityId, SnowEngineComponent componentType)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntityRemoveComponent(h, entityId, componentType),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            return false;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return true;
    }

    public void SetTransform(uint entityId, TransformDto transform)
    {
        var native = new SnowEngineTransform
        {
            Position = new SnowEngineVec3(transform.Position.X, transform.Position.Y, transform.Position.Z),
            Rotation = new SnowEngineVec3(transform.Rotation.X, transform.Rotation.Y, transform.Rotation.Z),
            Scale = new SnowEngineVec3(transform.Scale.X, transform.Scale.Y, transform.Scale.Z)
        };
        _host.PostCommand(h => SnowEngineApi.EntitySetTransform(h, entityId, in native), requestRedrawIfPaused: true);
        MarkDirty();
    }

    public async Task<bool> SetEntityModelAsync(uint entityId, string manifestPath)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntitySetModel(h, entityId, manifestPath),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            Log($"Failed to assign model '{manifestPath}' ({res}).");
            return false;
        }

        MarkDirty();
        EntitiesChanged?.Invoke();
        return true;
    }

    public void SetEntityMaterialSettings(uint entityId, string nodePath, uint slotIndex, MaterialSettingsDto settings, bool saveToDisk)
    {
        var native = ToNative(settings);
        _host.PostCommand(
            h => SnowEngineApi.EntitySetMaterialSettings(h, entityId, nodePath, slotIndex, in native, saveToDisk ? SnowEngineWriteFlags.SaveToDisk : SnowEngineWriteFlags.None),
            requestRedrawIfPaused: true);
        MarkDirty();
    }

    public async Task<bool> SetEntityMaterialTextureAsync(uint entityId, string nodePath, uint slotIndex, string bindingName, string? texturePath, bool saveToDisk)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntitySetMaterialTexture(h, entityId, nodePath, slotIndex, bindingName, texturePath, saveToDisk ? SnowEngineWriteFlags.SaveToDisk : SnowEngineWriteFlags.None),
            requestRedrawIfPaused: true);
        if (res == SnowEngineResult.Ok)
        {
            MarkDirty();
            return true;
        }

        return false;
    }

    public async Task<string?> CreateMaterialInstanceAsync(uint entityId, string nodePath, uint slotIndex, string? suggestedName = null)
    {
        var (res, path) = await _host.InvokeAsync(h => CreateMaterialInstanceNative(h, entityId, nodePath, slotIndex, suggestedName), requestRedrawIfPaused: true);
        if (res != SnowEngineResult.Ok)
        {
            Log($"Failed to create material instance ({res}).");
            return null;
        }

        MarkDirty();
        Log($"Created material instance: {path}");
        return path;
    }

    public async Task<bool> AssignEntityMaterialAsync(uint entityId, string nodePath, uint slotIndex, string manifestPath)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.EntityAssignMaterial(h, entityId, nodePath, slotIndex, manifestPath),
            requestRedrawIfPaused: true);
        if (res == SnowEngineResult.Ok)
        {
            MarkDirty();
            return true;
        }

        return false;
    }

    /* ── Standalone Material Manifests ──────────────────────────────────── */

    public Task<MaterialSlotDto?> GetMaterialManifestInfoAsync(string manifestPath) =>
        _host.InvokeAsync(h => ReadMaterialManifest(h, manifestPath));

    public void SetMaterialManifestSettings(string manifestPath, MaterialSettingsDto settings, bool saveToDisk)
    {
        var native = ToNative(settings);
        _host.PostCommand(
            h => SnowEngineApi.MaterialSetManifestSettings(h, manifestPath, in native, saveToDisk ? SnowEngineWriteFlags.SaveToDisk : SnowEngineWriteFlags.None),
            requestRedrawIfPaused: true);
        MarkDirty();
    }

    public async Task<bool> SetMaterialManifestTextureAsync(string manifestPath, string bindingName, string? texturePath, bool saveToDisk)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.MaterialSetManifestTexture(h, manifestPath, bindingName, texturePath, saveToDisk ? SnowEngineWriteFlags.SaveToDisk : SnowEngineWriteFlags.None),
            requestRedrawIfPaused: true);
        if (res == SnowEngineResult.Ok)
        {
            MarkDirty();
            return true;
        }
        return false;
    }

    /* ── Lights ─────────────────────────────────────────────────────────── */

    public void SetDirectionalLight(uint entityId, DirectionalLightDto light)
    {
        var native = new SnowEngineLightData
        {
            Type = (uint)SnowEngineComponent.DirectionalLight,
            Direction = new SnowEngineVec3(light.Direction.X, light.Direction.Y, light.Direction.Z),
            Color = new SnowEngineVec3(light.Color.X, light.Color.Y, light.Color.Z),
            Intensity = light.Intensity
        };
        _host.PostCommand(h => SnowEngineApi.EntitySetLight(h, entityId, in native), requestRedrawIfPaused: true);
        MarkDirty();
    }

    public void SetPointLight(uint entityId, PointLightDto light)
    {
        var native = new SnowEngineLightData
        {
            Type = (uint)SnowEngineComponent.PointLight,
            Position = new SnowEngineVec3(light.Position.X, light.Position.Y, light.Position.Z),
            Color = new SnowEngineVec3(light.Color.X, light.Color.Y, light.Color.Z),
            Radius = light.Radius,
            Intensity = light.Intensity,
            Falloff = light.Falloff
        };
        _host.PostCommand(h => SnowEngineApi.EntitySetLight(h, entityId, in native), requestRedrawIfPaused: true);
        MarkDirty();
    }

    public void SetSpotLight(uint entityId, SpotLightDto light)
    {
        var native = new SnowEngineLightData
        {
            Type = (uint)SnowEngineComponent.SpotLight,
            Position = new SnowEngineVec3(light.Position.X, light.Position.Y, light.Position.Z),
            Direction = new SnowEngineVec3(light.Direction.X, light.Direction.Y, light.Direction.Z),
            Color = new SnowEngineVec3(light.Color.X, light.Color.Y, light.Color.Z),
            InnerCutoffDegrees = light.InnerCutoffDegrees,
            OuterCutoffDegrees = light.OuterCutoffDegrees,
            Intensity = light.Intensity,
            Radius = light.Radius,
            Falloff = light.Falloff
        };
        _host.PostCommand(h => SnowEngineApi.EntitySetLight(h, entityId, in native), requestRedrawIfPaused: true);
        MarkDirty();
    }

    /* ── Camera ─────────────────────────────────────────────────────────── */

    public void OrbitCamera(float dx, float dy) =>
        _host.PostCommand(h => SnowEngineApi.CameraOrbit(h, dx, dy), requestRedrawIfPaused: true);

    public void PanCamera(float dx, float dy) =>
        _host.PostCommand(h => SnowEngineApi.CameraPan(h, dx, dy), requestRedrawIfPaused: true);

    public void ZoomCamera(float delta) =>
        _host.PostCommand(h => SnowEngineApi.CameraZoom(h, delta), requestRedrawIfPaused: true);

    public void FocusCamera(Vector3 target, float distance = 0f) =>
        _host.PostCommand(h => SnowEngineApi.CameraFocus(h, new SnowEngineVec3(target.X, target.Y, target.Z), distance), requestRedrawIfPaused: true);

    public void ResetCamera() =>
        _host.PostCommand(h =>
        {
            var state = new SnowEngineCameraState
            {
                Target = new SnowEngineVec3(0f, 0f, 0f),
                Distance = 8.0f,
                Yaw = 45.0f,
                Pitch = 25.0f,
                Fov = 45.0f
            };
            SnowEngineApi.CameraSetState(h, in state);
        }, requestRedrawIfPaused: true);

    /* ── Assets ─────────────────────────────────────────────────────────── */

    public async Task<string?> ImportModelAsync(string sourcePath, string? optionalName = null)
    {
        var (res, manifestPath) = await _host.InvokeAsync(
            h => ImportModelNative(h, sourcePath, optionalName),
            requestRedrawIfPaused: false);

        if (res != SnowEngineResult.Ok)
        {
            Log($"Model import failed for '{sourcePath}' ({res}).");
            return null;
        }

        Log($"Imported model manifest: {manifestPath}");
        return manifestPath;
    }

    public async Task<bool> ReimportModelAsync(string manifestPath)
    {
        var res = await _host.InvokeAsync(
            h => SnowEngineApi.AssetReimportModel(h, manifestPath),
            requestRedrawIfPaused: true);

        if (res != SnowEngineResult.Ok)
        {
            Log($"Reimport failed for '{manifestPath}' ({res}).");
            return false;
        }

        Log($"Reimported model: {manifestPath}");
        return true;
    }

    /* ── Render Settings & Performance ──────────────────────────────────── */

    public Task<RenderSettingsDto> GetRenderSettingsAsync() =>
        _host.InvokeAsync(ReadRenderSettings);

    public void SetRenderSettings(RenderSettingsDto settings)
    {
        var native = new SnowEngineRenderSettings
        {
            SunPosition = new SnowEngineVec3(settings.SunPosition.X, settings.SunPosition.Y, settings.SunPosition.Z),
            SunIntensity = settings.SunIntensity,
            SkyTime = settings.SkyTime,
            BloomThreshold = settings.BloomThreshold,
            BloomRadius = settings.BloomRadius,
            BloomIntensity = settings.BloomIntensity,
            Exposure = settings.Exposure,
            DebugView = settings.DebugView,
            MotionScale = settings.MotionScale,
            ShowAO = settings.ShowAO ? 1 : 0,
            ShowMetalness = settings.ShowMetalness ? 1 : 0,
            ShowRoughness = settings.ShowRoughness ? 1 : 0,
            ShadowSplitLambda = settings.ShadowSplitLambda,
            GpuCullingEnabled = settings.GpuCullingEnabled ? 1u : 0u,
            OcclusionCullingEnabled = settings.OcclusionCullingEnabled ? 1u : 0u,
            AutoExposureEnabled = settings.AutoExposureEnabled ? 1u : 0u,
            ExposureCompensationEV = settings.ExposureCompensationEV,
            AutoExposureSpeedUp = settings.AutoExposureSpeedUp,
            AutoExposureSpeedDown = settings.AutoExposureSpeedDown
        };

        _host.PostCommand(h => SnowEngineApi.GraphicsSetSettings(h, in native), requestRedrawIfPaused: true);
        MarkDirty();
    }

    public Task<PerformanceStatsDto> GetPerformanceStatsAsync() =>
        _host.InvokeAsync(ReadPerformanceStats);

    /* ── Unsafe Marshaling Helpers ──────────────────────────────────────── */

    private static unsafe ProjectSummary ReadProjectInfo(IntPtr handle)
    {
        if (SnowEngineApi.ProjectGetInfo(handle, out var raw) != SnowEngineResult.Ok)
        {
            return ProjectSummary.Empty;
        }

        return new ProjectSummary(
            raw.HasProject != 0,
            ReadFixedUtf8(raw.Name),
            ReadFixedUtf8(raw.RootPath),
            ReadFixedUtf8(raw.AssetsPath),
            raw.SceneCount,
            raw.ActiveSceneIndex);
    }

    private static unsafe IReadOnlyList<SceneSummary> ReadScenes(IntPtr handle)
    {
        if (SnowEngineApi.ProjectGetInfo(handle, out var project) != SnowEngineResult.Ok ||
            project.SceneCount == 0)
        {
            return [];
        }

        var count = project.SceneCount;
        var list = new List<SceneSummary>((int)count);
        for (uint i = 0; i < count; i++)
        {
            if (SnowEngineApi.SceneGetInfo(handle, i, out var raw) == SnowEngineResult.Ok)
            {
                list.Add(new SceneSummary(raw.Index, ReadFixedUtf8(raw.Name), raw.IsActive != 0, raw.EntityCount));
            }
        }

        return list;
    }

    private static unsafe IReadOnlyList<EntitySnapshot> ReadEntities(IntPtr handle)
    {
        uint count = 0;
        if (SnowEngineApi.SceneGetEntities(handle, null, ref count) != SnowEngineResult.Ok || count == 0)
        {
            return [];
        }

        var buffer = new SnowEngineEntityInfo[count];
        fixed (SnowEngineEntityInfo* ptr = buffer)
        {
            if (SnowEngineApi.SceneGetEntities(handle, ptr, ref count) != SnowEngineResult.Ok)
            {
                return [];
            }

            var list = new List<EntitySnapshot>((int)count);
            for (int i = 0; i < count; i++)
            {
                uint? parentId = ptr[i].ParentId == SnowEngineApi.InvalidEntityId
                    ? null
                    : ptr[i].ParentId;
                list.Add(new EntitySnapshot(
                    ptr[i].Id,
                    ReadFixedUtf8(ptr[i].Tag),
                    ptr[i].Visible != 0,
                    (SnowEngineComponent)ptr[i].ComponentMask,
                    parentId));
            }

            return list;
        }
    }

    private static unsafe EntityDetailsDto? ReadEntityDetails(IntPtr handle, uint entityId)
    {
        var entities = ReadEntities(handle);
        var summary = entities.FirstOrDefault(e => e.Id == entityId);
        if (summary is null)
        {
            return null;
        }

        TransformDto? transform = null;
        if (summary.Components.HasFlag(SnowEngineComponent.Transform) &&
            SnowEngineApi.EntityGetTransform(handle, entityId, out var rawTf) == SnowEngineResult.Ok)
        {
            transform = new TransformDto(
                new Vector3(rawTf.Position.X, rawTf.Position.Y, rawTf.Position.Z),
                new Vector3(rawTf.Rotation.X, rawTf.Rotation.Y, rawTf.Rotation.Z),
                new Vector3(rawTf.Scale.X, rawTf.Scale.Y, rawTf.Scale.Z));
        }

        string? modelPath = null;
        var slots = new List<MaterialSlotDto>();
        if (summary.Components.HasFlag(SnowEngineComponent.Model))
        {
            var modelPathValue = SnowEngineApi.EntityGetModelPathText(handle, entityId);
            if (!string.IsNullOrEmpty(modelPathValue))
            {
                modelPath = modelPathValue;
            }

            uint slotCount = 0;
            if (SnowEngineApi.EntityGetMaterialSlots(handle, entityId, null, ref slotCount) == SnowEngineResult.Ok && slotCount > 0)
            {
                var rawSlots = new SnowEngineMaterialSlotInfo[slotCount];
                fixed (SnowEngineMaterialSlotInfo* slotPtr = rawSlots)
                {
                    if (SnowEngineApi.EntityGetMaterialSlots(handle, entityId, slotPtr, ref slotCount) == SnowEngineResult.Ok)
                    {
                        for (int i = 0; i < slotCount; i++)
                        {
                            slots.Add(ConvertEntityMaterialSlot(handle, entityId, &slotPtr[i]));
                        }
                    }
                }
            }
        }

        DirectionalLightDto? dirLight = null;
        if (summary.Components.HasFlag(SnowEngineComponent.DirectionalLight) &&
            SnowEngineApi.EntityGetLight(handle, entityId, SnowEngineComponent.DirectionalLight, out var rawDl) == SnowEngineResult.Ok)
        {
            dirLight = new DirectionalLightDto(
                new Vector3(rawDl.Direction.X, rawDl.Direction.Y, rawDl.Direction.Z),
                new Vector3(rawDl.Color.X, rawDl.Color.Y, rawDl.Color.Z),
                rawDl.Intensity);
        }

        PointLightDto? pointLight = null;
        if (summary.Components.HasFlag(SnowEngineComponent.PointLight) &&
            SnowEngineApi.EntityGetLight(handle, entityId, SnowEngineComponent.PointLight, out var rawPl) == SnowEngineResult.Ok)
        {
            pointLight = new PointLightDto(
                new Vector3(rawPl.Position.X, rawPl.Position.Y, rawPl.Position.Z),
                new Vector3(rawPl.Color.X, rawPl.Color.Y, rawPl.Color.Z),
                rawPl.Radius,
                rawPl.Intensity,
                rawPl.Falloff);
        }

        SpotLightDto? spotLight = null;
        if (summary.Components.HasFlag(SnowEngineComponent.SpotLight) &&
            SnowEngineApi.EntityGetLight(handle, entityId, SnowEngineComponent.SpotLight, out var rawSl) == SnowEngineResult.Ok)
        {
            spotLight = new SpotLightDto(
                new Vector3(rawSl.Position.X, rawSl.Position.Y, rawSl.Position.Z),
                new Vector3(rawSl.Direction.X, rawSl.Direction.Y, rawSl.Direction.Z),
                new Vector3(rawSl.Color.X, rawSl.Color.Y, rawSl.Color.Z),
                rawSl.InnerCutoffDegrees,
                rawSl.OuterCutoffDegrees,
                rawSl.Intensity,
                rawSl.Radius,
                rawSl.Falloff);
        }

        return new EntityDetailsDto(summary, transform, modelPath, slots, dirLight, pointLight, spotLight);
    }

    private static unsafe MaterialSlotDto? ReadMaterialManifest(IntPtr handle, string manifestPath)
    {
        if (SnowEngineApi.MaterialGetManifestInfo(handle, manifestPath, out var raw) != SnowEngineResult.Ok)
        {
            return null;
        }

        return ConvertManifestMaterialSlot(handle, &raw);
    }

    private static (SnowEngineResult, string) CreateMaterialInstanceNative(
        IntPtr handle, uint entityId, string nodePath, uint slotIndex, string? suggestedName) =>
        SnowEngineApi.EntityCreateMaterialInstanceText(handle, entityId, nodePath, slotIndex, suggestedName);

    private static (SnowEngineResult, string) ImportModelNative(
        IntPtr handle, string sourcePath, string? optionalName) =>
        SnowEngineApi.ImportModelText(handle, sourcePath, optionalName);

    private static RenderSettingsDto ReadRenderSettings(IntPtr handle)
    {
        if (SnowEngineApi.GraphicsGetSettings(handle, out var raw) != SnowEngineResult.Ok)
        {
            return RenderSettingsDto.Default;
        }

        return new RenderSettingsDto(
            new Vector3(raw.SunPosition.X, raw.SunPosition.Y, raw.SunPosition.Z),
            raw.SunIntensity,
            raw.SkyTime,
            raw.BloomThreshold,
            raw.BloomRadius,
            raw.BloomIntensity,
            raw.Exposure,
            raw.DebugView,
            raw.MotionScale,
            raw.ShowAO != 0,
            raw.ShowMetalness != 0,
            raw.ShowRoughness != 0,
            raw.ShadowSplitLambda,
            raw.GpuCullingEnabled != 0,
            raw.OcclusionCullingEnabled != 0,
            raw.AutoExposureEnabled != 0,
            raw.ExposureCompensationEV,
            raw.AutoExposureSpeedUp,
            raw.AutoExposureSpeedDown);
    }

    private static PerformanceStatsDto ReadPerformanceStats(IntPtr handle)
    {
        if (SnowEngineApi.GraphicsGetPerformanceStats(handle, out var raw) != SnowEngineResult.Ok)
        {
            return PerformanceStatsDto.Empty;
        }

        return new PerformanceStatsDto(
            raw.GpuWaitMs,
            raw.GlobalUpdateMs,
            raw.GlobalRenderMs,
            raw.GraphicsUpdateMs,
            raw.GraphicsRenderMs,
            raw.GpuCullingEnabled != 0,
            raw.OcclusionCullingEnabled != 0,
            ConvertPass(raw.MainView),
            ConvertPass(raw.Prepass),
            ConvertPass(raw.Shadows),
            raw.TotalVerticesDrawn,
            raw.TotalInstancesDrawn,
            raw.TotalMeshletsDrawn);
    }

    private static PassStatsDto ConvertPass(SnowEnginePassStats p) =>
        new(p.TotalVertices, p.DrawnVertices, p.TotalInstances, p.DrawnInstances,
            p.TotalMeshlets, p.DrawnMeshlets, p.DrawCalls, p.Valid != 0);

    private static readonly string[] TextureBindings =
    [
        "uAlbedoMap",
        "uNormalMap",
        "uMetallicRoughnessMap",
        "uAmbientOcclusionMap",
        "uEmissionMap"
    ];

    private static unsafe MaterialSlotDto ConvertEntityMaterialSlot(
        IntPtr handle, uint entityId, SnowEngineMaterialSlotInfo* s)
    {
        var nodePath = ReadFixedUtf8(s->NodePath);
        var slotIndex = s->SlotIndex;
        var textures = new string[TextureBindings.Length];
        for (int i = 0; i < TextureBindings.Length; i++)
        {
            textures[i] = SnowEngineApi.EntityGetMaterialTexturePathText(
                handle, entityId, nodePath, slotIndex, TextureBindings[i]);
        }

        return BuildMaterialSlot(s, nodePath, textures);
    }

    private static unsafe MaterialSlotDto ConvertManifestMaterialSlot(
        IntPtr handle, SnowEngineMaterialSlotInfo* s)
    {
        var nodePath = ReadFixedUtf8(s->NodePath);
        var manifestPath = ReadFixedUtf8(s->ManifestPath);
        var textures = new string[TextureBindings.Length];
        for (int i = 0; i < TextureBindings.Length; i++)
        {
            textures[i] = SnowEngineApi.MaterialGetManifestTexturePathText(
                handle, manifestPath, TextureBindings[i]);
        }

        return BuildMaterialSlot(s, nodePath, textures);
    }

    private static unsafe MaterialSlotDto BuildMaterialSlot(
        SnowEngineMaterialSlotInfo* s, string nodePath, string[] textures) =>
        new(
            nodePath,
            s->SlotIndex,
            s->GpuMaterialIndex,
            s->IsInstance != 0,
            s->IsUnique != 0,
            ReadFixedUtf8(s->Name),
            ReadFixedUtf8(s->ManifestPath),
            ReadFixedUtf8(s->BaseManifestPath),
            new MaterialSettingsDto(
                new Vector3(s->Settings.Color.X, s->Settings.Color.Y, s->Settings.Color.Z),
                s->Settings.MetallicFactor,
                new Vector3(s->Settings.EmissiveColor.X, s->Settings.EmissiveColor.Y, s->Settings.EmissiveColor.Z),
                s->Settings.RoughnessFactor,
                s->Settings.EmissiveFactor,
                s->Settings.AlphaMode,
                s->Settings.AlphaCutoff,
                s->Settings.Opacity,
                s->Settings.IOR,
                s->Settings.DoubleSided != 0),
            textures[0],
            textures[1],
            textures[2],
            textures[3],
            textures[4]);

    private static SnowEngineMaterialSettings ToNative(MaterialSettingsDto s) =>
        new()
        {
            Color = new SnowEngineVec3(s.Color.X, s.Color.Y, s.Color.Z),
            MetallicFactor = s.MetallicFactor,
            EmissiveColor = new SnowEngineVec3(s.EmissiveColor.X, s.EmissiveColor.Y, s.EmissiveColor.Z),
            RoughnessFactor = s.RoughnessFactor,
            EmissiveFactor = s.EmissiveFactor,
            AlphaMode = s.AlphaMode,
            AlphaCutoff = s.AlphaCutoff,
            Opacity = s.Opacity,
            IOR = s.IOR,
            DoubleSided = s.DoubleSided ? 1u : 0u
        };

    private static string ReadFixedUtf8(ReadOnlySpan<sbyte> buffer)
    {
        if (buffer.IsEmpty)
        {
            return string.Empty;
        }

        int len = buffer.IndexOf((sbyte)0);
        if (len < 0)
        {
            len = buffer.Length;
        }

        return len == 0 ? string.Empty : Encoding.UTF8.GetString(MemoryMarshal.Cast<sbyte, byte>(buffer[..len]));
    }

    private static string StripManifestSuffix(string fileName)
    {
        const string suffix = ".model.yaml";
        if (fileName.EndsWith(suffix, StringComparison.OrdinalIgnoreCase))
        {
            return fileName[..^suffix.Length];
        }

        return Path.GetFileNameWithoutExtension(fileName);
    }

    private void Log(string message) =>
        EditorLog?.Invoke($"[{DateTime.Now:HH:mm:ss}] [Editor] {message}");

    /* ── Viewport Picking ───────────────────────────────────────────────── */

    public Task<PickResultDto> PickEntityAsync(float normalizedX, float normalizedY)
    {
        return _host.InvokeAsync(h =>
        {
            var res = SnowEngineApi.PickEntity(h, normalizedX, normalizedY, out var raw);
            if (res != SnowEngineResult.Ok || raw.Hit == 0 || raw.EntityId == SnowEngineApi.InvalidEntityId)
            {
                return PickResultDto.Miss;
            }

            return new PickResultDto(
                Hit: true,
                EntityId: raw.EntityId,
                Distance: raw.Distance,
                WorldPosition: new Vector3(
                    raw.WorldPosition.X,
                    raw.WorldPosition.Y,
                    raw.WorldPosition.Z));
        }, requestRedrawIfPaused: false);
    }
}
