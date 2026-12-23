using System.Numerics;
using SnowEditor.Engine.Interop;

namespace SnowEditor.Engine;

public sealed record ProjectSummary(
    bool HasProject,
    string Name,
    string RootPath,
    string AssetsPath,
    uint SceneCount,
    uint ActiveSceneIndex)
{
    public static ProjectSummary Empty { get; } = new(false, "Untitled", string.Empty, string.Empty, 1, 0);
}

public sealed record SceneSummary(
    uint Index,
    string Name,
    bool IsActive,
    uint EntityCount);

public sealed record EntitySnapshot(
    uint Id,
    string Tag,
    bool Visible,
    SnowEngineComponent Components,
    uint? ParentId = null);

public readonly record struct TransformDto(
    Vector3 Position,
    Vector3 Rotation,
    Vector3 Scale)
{
    public static TransformDto Identity { get; } = new(Vector3.Zero, Vector3.Zero, Vector3.One);
}

public readonly record struct MaterialSettingsDto(
    Vector3 Color,
    float MetallicFactor,
    Vector3 EmissiveColor,
    float RoughnessFactor,
    float EmissiveFactor,
    uint AlphaMode = 0,
    float AlphaCutoff = 0.5f,
    float Opacity = 1.0f,
    float IOR = 1.5f,
    bool DoubleSided = false)
{
    public static MaterialSettingsDto Default { get; } = new(Vector3.One, 0.0f, Vector3.Zero, 1.0f, 0.0f);
}

public sealed record MaterialSlotDto(
    string NodePath,
    uint SlotIndex,
    uint GpuMaterialIndex,
    bool IsInstance,
    bool IsUnique,
    string Name,
    string ManifestPath,
    string BaseManifestPath,
    MaterialSettingsDto Settings,
    string AlbedoTexture,
    string NormalTexture,
    string MetallicRoughnessTexture,
    string AmbientOcclusionTexture,
    string EmissionTexture);

public readonly record struct DirectionalLightDto(
    Vector3 Direction,
    Vector3 Color,
    float Intensity);

public readonly record struct PointLightDto(
    Vector3 Position,
    Vector3 Color,
    float Radius,
    float Intensity,
    float Falloff);

public readonly record struct SpotLightDto(
    Vector3 Position,
    Vector3 Direction,
    Vector3 Color,
    float InnerCutoffDegrees,
    float OuterCutoffDegrees,
    float Intensity,
    float Radius,
    float Falloff);

public readonly record struct CameraStateDto(
    Vector3 Target,
    float Distance,
    float Yaw,
    float Pitch,
    float Fov,
    float NearPlane,
    float FarPlane);

public sealed record CameraMatricesDto(
    Matrix4x4 View,
    Matrix4x4 Projection,
    Vector3 Position)
{
    public Matrix4x4 ViewProjection => Matrix4x4.Multiply(View, Projection);
}

public readonly record struct PickResultDto(
    bool Hit,
    uint? EntityId,
    float Distance,
    Vector3 WorldPosition)
{
    public static PickResultDto Miss { get; } = new(false, null, 0f, Vector3.Zero);
}

public readonly record struct RenderSettingsDto(
    Vector3 SunPosition,
    float SunIntensity,
    float SkyTime,
    float BloomThreshold,
    float BloomRadius,
    float BloomIntensity,
    float Exposure,
    int DebugView,
    float MotionScale,
    bool ShowAO,
    bool ShowMetalness,
    bool ShowRoughness,
    float ShadowSplitLambda,
    bool GpuCullingEnabled,
    bool OcclusionCullingEnabled,
    bool AutoExposureEnabled = true,
    float ExposureCompensationEV = 0.0f,
    float AutoExposureSpeedUp = 3.0f,
    float AutoExposureSpeedDown = 1.5f)
{
    public static RenderSettingsDto Default { get; } = new(
        new Vector3(0f, 1f, 0.2f), 1.0f, 0.0f,
        1.0f, 0.005f, 1.0f, 1.0f,
        0, 20.0f, true, true, true,
        0.95f, true, true,
        true, 0.0f, 3.0f, 1.5f);
}

public readonly record struct PassStatsDto(
    uint TotalVertices,
    uint DrawnVertices,
    uint TotalInstances,
    uint DrawnInstances,
    uint TotalMeshlets,
    uint DrawnMeshlets,
    uint DrawCalls,
    bool Valid);

public sealed record PerformanceStatsDto(
    float GpuWaitMs,
    float GlobalUpdateMs,
    float GlobalRenderMs,
    float GraphicsUpdateMs,
    float GraphicsRenderMs,
    bool GpuCullingEnabled,
    bool OcclusionCullingEnabled,
    PassStatsDto MainView,
    PassStatsDto Prepass,
    PassStatsDto Shadows,
    uint TotalVerticesDrawn,
    uint TotalInstancesDrawn,
    uint TotalMeshletsDrawn)
{
    public static PerformanceStatsDto Empty { get; } = new(
        0, 0, 0, 0, 0, false, false,
        default, default, default, 0, 0, 0);
}

public sealed record EntityDetailsDto(
    EntitySnapshot Summary,
    TransformDto? Transform,
    string? ModelPath,
    IReadOnlyList<MaterialSlotDto> MaterialSlots,
    DirectionalLightDto? DirectionalLight,
    PointLightDto? PointLight,
    SpotLightDto? SpotLight);
