using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop;

internal enum SnowEngineResult : uint
{
    Ok = 0,
    NoFrame = 1,
    ErrorInvalidArgument = 2,
    ErrorNotInitialized = 3,
    ErrorAlreadyExists = 4,
    ErrorUnsupported = 5,
    ErrorOutOfMemory = 6,
    ErrorDevice = 7,
    ErrorInternal = 8,
    ErrorNotFound = 9,
    ErrorIo = 10
}

internal enum SnowEngineBackend : uint
{
    Auto = 0,
    Vulkan = 1
}

internal enum SnowEnginePixelFormat : uint
{
    Rgba8Unorm = 1
}

internal enum SnowEngineLogLevel : uint
{
    Trace = 0,
    Info = 1,
    Warning = 2,
    Error = 3
}

[Flags]
internal enum SnowEngineFlags : uint
{
    None = 0,
    Validation = 1u << 0
}

[Flags]
public enum SnowEngineComponentFlags : uint
{
    None = 0,
    Tag = 1u << 0,
    Transform = 1u << 1,
    Model = 1u << 2,
    DirectionalLight = 1u << 3,
    PointLight = 1u << 4,
    SpotLight = 1u << 5
}

public enum SnowEngineComponentType : uint
{
    Transform = 1,
    Model = 2,
    DirectionalLight = 3,
    PointLight = 4,
    SpotLight = 5
}

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate void SnowEngineNativeLogCallback(uint level, IntPtr messagePtr, IntPtr userData);

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineVec3
{
    public float X;
    public float Y;
    public float Z;

    public SnowEngineVec3(float x, float y, float z)
    {
        X = x;
        Y = y;
        Z = z;
    }
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineConfig
{
    public uint StructSize;
    public uint ApiVersion;
    public byte* EngineAssetsRoot;
    public byte* CacheRoot;
    public SnowEngineBackend Backend;
    public uint FramesInFlight;
    public uint InitialWidth;
    public uint InitialHeight;
    public SnowEngineFlags Flags;
    public fixed uint Reserved[8];
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineFrameView
{
    public uint Width;
    public uint Height;
    public uint Stride;
    public SnowEnginePixelFormat Format;
    public ulong FrameId;
    public ulong DataSize;
    public ulong LeaseId;
    public byte* Data;
    public fixed ulong Reserved[4];
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineProjectInfo
{
    public uint HasProject;
    public uint SceneCount;
    public uint ActiveSceneIndex;
    public uint Reserved;
    public fixed byte Name[128];
    public fixed byte RootPath[512];
    public fixed byte AssetsPath[512];
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineSceneInfo
{
    public uint Index;
    public uint IsActive;
    public uint EntityCount;
    public uint Reserved;
    public fixed byte Name[128];
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineEntityInfo
{
    public uint Id;
    public uint ComponentMask;
    public uint Visible;
    public uint Reserved;
    public fixed byte Tag[128];
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineTransform
{
    public SnowEngineVec3 Position;
    public SnowEngineVec3 Rotation;
    public SnowEngineVec3 Scale;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineMaterialSettings
{
    public SnowEngineVec3 Color;
    public float MetallicFactor;
    public SnowEngineVec3 EmissiveColor;
    public float RoughnessFactor;
    public float EmissiveFactor;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineMaterialSlotInfo
{
    public uint SlotIndex;
    public uint GpuMaterialIndex;
    public uint IsInstance;
    public uint IsUnique;
    public SnowEngineMaterialSettings Settings;
    public fixed byte NodePath[256];
    public fixed byte Name[128];
    public fixed byte ManifestPath[512];
    public fixed byte BaseManifestPath[512];
    public fixed byte AlbedoTexture[512];
    public fixed byte NormalTexture[512];
    public fixed byte MetallicRoughnessTexture[512];
    public fixed byte AmbientOcclusionTexture[512];
    public fixed byte EmissionTexture[512];
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineDirectionalLightData
{
    public SnowEngineVec3 Direction;
    public SnowEngineVec3 Color;
    public float Intensity;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEnginePointLightData
{
    public SnowEngineVec3 Position;
    public SnowEngineVec3 Color;
    public float Radius;
    public float Intensity;
    public float Falloff;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineSpotLightData
{
    public SnowEngineVec3 Position;
    public SnowEngineVec3 Direction;
    public SnowEngineVec3 Color;
    public float InnerCutoffDegrees;
    public float OuterCutoffDegrees;
    public float Intensity;
    public float Radius;
    public float Falloff;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineCameraState
{
    public SnowEngineVec3 Target;
    public float Distance;
    public float Yaw;
    public float Pitch;
    public float Fov;
    public float NearPlane;
    public float FarPlane;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct SnowEngineCameraMatrices
{
    public fixed float View[16];
    public fixed float Projection[16];
    public SnowEngineVec3 Position;
    public float Padding;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEngineRenderSettings
{
    public SnowEngineVec3 SunPosition;
    public float SunIntensity;
    public float SkyTime;
    public float BloomThreshold;
    public float BloomRadius;
    public float BloomIntensity;
    public float Exposure;
    public int DebugView;
    public float MotionScale;
    public int ShowAO;
    public int ShowMetalness;
    public int ShowRoughness;
    public float ShadowSplitLambda;
    public uint GpuCullingEnabled;
    public uint OcclusionCullingEnabled;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEnginePassStats
{
    public uint TotalVertices;
    public uint DrawnVertices;
    public uint TotalInstances;
    public uint DrawnInstances;
    public uint TotalMeshlets;
    public uint DrawnMeshlets;
    public uint DrawCalls;
    public uint Valid;
}

[StructLayout(LayoutKind.Sequential)]
internal struct SnowEnginePerformanceStats
{
    public float GpuWaitMs;
    public float GlobalUpdateMs;
    public float GlobalRenderMs;
    public float GraphicsUpdateMs;
    public float GraphicsRenderMs;
    public uint GpuCullingEnabled;
    public uint OcclusionCullingEnabled;
    public SnowEnginePassStats MainView;
    public SnowEnginePassStats Prepass;
    public SnowEnginePassStats Shadows;
    public uint TotalVerticesDrawn;
    public uint TotalInstancesDrawn;
    public uint TotalMeshletsDrawn;
}
