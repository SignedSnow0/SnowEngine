using System;
using System.CodeDom.Compiler;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

[assembly: GeneratedCode("ClangSharp", "23.1.5.0")]

namespace SnowEditor.Engine.Interop
{
    internal enum SnowEngineResult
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
        ErrorIo = 10,
        ErrorBufferTooSmall = 11,
    }

    internal enum SnowEngineBackend
    {
        Auto = 0,
        Vulkan = 1,
    }

    internal enum SnowEnginePixelFormat
    {
        Rgba8Unorm = 1,
    }

    internal enum SnowEngineLogLevel
    {
        Trace = 0,
        Info = 1,
        Warning = 2,
        Error = 3,
    }

    [Flags]
    internal enum SnowEngineEngineFlags
    {
        None = 0,
        Validation = ((int)(1U << 0)),
    }

    [Flags]
    internal enum SnowEngineWriteFlags
    {
        None = 0,
        SaveToDisk = ((int)(1U << 0)),
    }

    [Flags]
    internal enum SnowEngineSceneFlags
    {
        NoActivate = 0,
        Activate = ((int)(1U << 0)),
    }

    internal enum SnowEngineVisibility
    {
        Hidden = 0,
        Visible = 1,
    }

    [Flags]
    public enum SnowEngineComponent
    {
        None = 0,
        Tag = ((int)(1U << 0)),
        Transform = ((int)(1U << 1)),
        Model = ((int)(1U << 2)),
        DirectionalLight = ((int)(1U << 3)),
        PointLight = ((int)(1U << 4)),
        SpotLight = ((int)(1U << 5)),
    }

    internal partial struct SnowEngineEngine
    {
    }

    internal partial struct SnowEngineVec3
    {
        public float X;

        public float Y;

        public float Z;
    }

    internal unsafe partial struct SnowEngineConfig
    {
        [NativeTypeName("uint32_t")]
        public uint ApiVersion;

        [NativeTypeName("const char *")]
        public sbyte* EngineAssetsRoot;

        [NativeTypeName("uint32_t")]
        public uint Backend;

        [NativeTypeName("uint32_t")]
        public uint FramesInFlight;

        [NativeTypeName("uint32_t")]
        public uint InitialWidth;

        [NativeTypeName("uint32_t")]
        public uint InitialHeight;

        [NativeTypeName("uint32_t")]
        public uint Flags;
    }

    internal unsafe partial struct SnowEngineFrameView
    {
        [NativeTypeName("uint32_t")]
        public uint Width;

        [NativeTypeName("uint32_t")]
        public uint Height;

        [NativeTypeName("uint32_t")]
        public uint Stride;

        [NativeTypeName("uint32_t")]
        public uint Format;

        [NativeTypeName("uint64_t")]
        public ulong FrameId;

        [NativeTypeName("uint64_t")]
        public ulong DataSize;

        [NativeTypeName("uint64_t")]
        public ulong LeaseId;

        [NativeTypeName("const uint8_t *")]
        public byte* Data;
    }

    internal partial struct SnowEngineProjectInfo
    {
        [NativeTypeName("uint32_t")]
        public uint HasProject;

        [NativeTypeName("uint32_t")]
        public uint SceneCount;

        [NativeTypeName("uint32_t")]
        public uint ActiveSceneIndex;

        [NativeTypeName("uint32_t")]
        public uint Reserved;

        [NativeTypeName("char[128]")]
        public _Name_e__FixedBuffer Name;

        [NativeTypeName("char[512]")]
        public _RootPath_e__FixedBuffer RootPath;

        [NativeTypeName("char[512]")]
        public _AssetsPath_e__FixedBuffer AssetsPath;

        [InlineArray(128)]
        public partial struct _Name_e__FixedBuffer
        {
            public sbyte e0;
        }

        [InlineArray(512)]
        public partial struct _RootPath_e__FixedBuffer
        {
            public sbyte e0;
        }

        [InlineArray(512)]
        public partial struct _AssetsPath_e__FixedBuffer
        {
            public sbyte e0;
        }
    }

    internal partial struct SnowEngineSceneInfo
    {
        [NativeTypeName("uint32_t")]
        public uint Index;

        [NativeTypeName("uint32_t")]
        public uint IsActive;

        [NativeTypeName("uint32_t")]
        public uint EntityCount;

        [NativeTypeName("uint32_t")]
        public uint Reserved;

        [NativeTypeName("char[128]")]
        public _Name_e__FixedBuffer Name;

        [InlineArray(128)]
        public partial struct _Name_e__FixedBuffer
        {
            public sbyte e0;
        }
    }

    internal partial struct SnowEngineEntityInfo
    {
        [NativeTypeName("uint32_t")]
        public uint Id;

        [NativeTypeName("uint32_t")]
        public uint ComponentMask;

        [NativeTypeName("uint32_t")]
        public uint Visible;

        [NativeTypeName("uint32_t")]
        public uint ParentId;

        [NativeTypeName("char[128]")]
        public _Tag_e__FixedBuffer Tag;

        [InlineArray(128)]
        public partial struct _Tag_e__FixedBuffer
        {
            public sbyte e0;
        }
    }

    internal partial struct SnowEngineTransform
    {
        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Position;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Rotation;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Scale;
    }

    internal partial struct SnowEngineMaterialSettings
    {
        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Color;

        public float MetallicFactor;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 EmissiveColor;

        public float RoughnessFactor;

        public float EmissiveFactor;

        [NativeTypeName("uint32_t")]
        public uint AlphaMode;

        public float AlphaCutoff;

        public float Opacity;

        public float IOR;

        [NativeTypeName("uint32_t")]
        public uint DoubleSided;
    }

    internal partial struct SnowEngineMaterialSlotInfo
    {
        [NativeTypeName("uint32_t")]
        public uint SlotIndex;

        [NativeTypeName("uint32_t")]
        public uint GpuMaterialIndex;

        [NativeTypeName("uint32_t")]
        public uint IsInstance;

        [NativeTypeName("uint32_t")]
        public uint IsUnique;

        [NativeTypeName("SnowEngine_MaterialSettings")]
        public SnowEngineMaterialSettings Settings;

        [NativeTypeName("char[256]")]
        public _NodePath_e__FixedBuffer NodePath;

        [NativeTypeName("char[128]")]
        public _Name_e__FixedBuffer Name;

        [NativeTypeName("char[512]")]
        public _ManifestPath_e__FixedBuffer ManifestPath;

        [NativeTypeName("char[512]")]
        public _BaseManifestPath_e__FixedBuffer BaseManifestPath;

        [InlineArray(256)]
        public partial struct _NodePath_e__FixedBuffer
        {
            public sbyte e0;
        }

        [InlineArray(128)]
        public partial struct _Name_e__FixedBuffer
        {
            public sbyte e0;
        }

        [InlineArray(512)]
        public partial struct _ManifestPath_e__FixedBuffer
        {
            public sbyte e0;
        }

        [InlineArray(512)]
        public partial struct _BaseManifestPath_e__FixedBuffer
        {
            public sbyte e0;
        }
    }

    internal partial struct SnowEngineLightData
    {
        [NativeTypeName("uint32_t")]
        public uint Type;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Position;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Direction;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Color;

        public float InnerCutoffDegrees;

        public float OuterCutoffDegrees;

        public float Intensity;

        public float Radius;

        public float Falloff;
    }

    internal partial struct SnowEngineCameraState
    {
        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Target;

        public float Distance;

        public float Yaw;

        public float Pitch;

        public float Fov;

        public float NearPlane;

        public float FarPlane;
    }

    internal partial struct SnowEngineCameraMatrices
    {
        [NativeTypeName("float[16]")]
        public _View_e__FixedBuffer View;

        [NativeTypeName("float[16]")]
        public _Projection_e__FixedBuffer Projection;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 Position;

        public float Padding;

        [InlineArray(16)]
        public partial struct _View_e__FixedBuffer
        {
            public float e0;
        }

        [InlineArray(16)]
        public partial struct _Projection_e__FixedBuffer
        {
            public float e0;
        }
    }

    internal partial struct SnowEnginePickResult
    {
        [NativeTypeName("uint32_t")]
        public uint Hit;

        [NativeTypeName("uint32_t")]
        public uint EntityId;

        public float Distance;

        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 WorldPosition;
    }

    internal partial struct SnowEngineRenderSettings
    {
        [NativeTypeName("SnowEngine_Vec3")]
        public SnowEngineVec3 SunPosition;

        public float SunIntensity;

        public float SkyTime;

        public float BloomThreshold;

        public float BloomRadius;

        public float BloomIntensity;

        public float Exposure;

        [NativeTypeName("int32_t")]
        public int DebugView;

        public float MotionScale;

        [NativeTypeName("int32_t")]
        public int ShowAO;

        [NativeTypeName("int32_t")]
        public int ShowMetalness;

        [NativeTypeName("int32_t")]
        public int ShowRoughness;

        public float ShadowSplitLambda;

        [NativeTypeName("uint32_t")]
        public uint GpuCullingEnabled;

        [NativeTypeName("uint32_t")]
        public uint OcclusionCullingEnabled;

        [NativeTypeName("uint32_t")]
        public uint AutoExposureEnabled;

        public float ExposureCompensationEV;

        public float AutoExposureSpeedUp;

        public float AutoExposureSpeedDown;
    }

    internal partial struct SnowEnginePassStats
    {
        [NativeTypeName("uint32_t")]
        public uint TotalVertices;

        [NativeTypeName("uint32_t")]
        public uint DrawnVertices;

        [NativeTypeName("uint32_t")]
        public uint TotalInstances;

        [NativeTypeName("uint32_t")]
        public uint DrawnInstances;

        [NativeTypeName("uint32_t")]
        public uint TotalMeshlets;

        [NativeTypeName("uint32_t")]
        public uint DrawnMeshlets;

        [NativeTypeName("uint32_t")]
        public uint DrawCalls;

        [NativeTypeName("uint32_t")]
        public uint Valid;
    }

    internal partial struct SnowEnginePerformanceStats
    {
        public float GpuWaitMs;

        public float GlobalUpdateMs;

        public float GlobalRenderMs;

        public float GraphicsUpdateMs;

        public float GraphicsRenderMs;

        [NativeTypeName("uint32_t")]
        public uint GpuCullingEnabled;

        [NativeTypeName("uint32_t")]
        public uint OcclusionCullingEnabled;

        [NativeTypeName("SnowEngine_PassStats")]
        public SnowEnginePassStats MainView;

        [NativeTypeName("SnowEngine_PassStats")]
        public SnowEnginePassStats Prepass;

        [NativeTypeName("SnowEngine_PassStats")]
        public SnowEnginePassStats Shadows;

        [NativeTypeName("uint32_t")]
        public uint TotalVerticesDrawn;

        [NativeTypeName("uint32_t")]
        public uint TotalInstancesDrawn;

        [NativeTypeName("uint32_t")]
        public uint TotalMeshletsDrawn;
    }

    internal static unsafe partial class SnowEngineNative
    {
        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EngineCreate([NativeTypeName("const SnowEngine_EngineConfig *")] SnowEngineConfig* config, [NativeTypeName("SnowEngine_Engine **")] SnowEngineEngine** outEngine);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EngineDestroy([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SetViewport([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint width, [NativeTypeName("uint32_t")] uint height);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_Step([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, float dt);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_TryAcquireFrame([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_FrameView *")] SnowEngineFrameView* outFrame);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ReleaseFrame([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint64_t")] ulong leaseId);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SetLogCallback([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_LogCallback")] delegate* unmanaged[Cdecl]<uint, sbyte*, void*, void> callback, void* userData);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_GetLastError([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ProjectCreate([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* directoryPath, [NativeTypeName("const char *")] sbyte* name);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ProjectLoad([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* directoryPath);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ProjectSave([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ProjectClose([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_ProjectGetInfo([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_ProjectInfo *")] SnowEngineProjectInfo* outInfo);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneGetInfo([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint index, [NativeTypeName("SnowEngine_SceneInfo *")] SnowEngineSceneInfo* outInfo);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneCreate([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* name, [NativeTypeName("uint32_t")] uint flags, [NativeTypeName("uint32_t *")] uint* outIndex);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneSetActive([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint index);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneRename([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint index, [NativeTypeName("const char *")] sbyte* name);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneDelete([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint index);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraGetState([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_CameraState *")] SnowEngineCameraState* outState);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraSetState([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const SnowEngine_CameraState *")] SnowEngineCameraState* state);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraOrbit([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, float deltaX, float deltaY);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraPan([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, float deltaX, float deltaY);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraZoom([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, float delta);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraFocus([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_Vec3")] SnowEngineVec3 target, float distance);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_CameraGetMatrices([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_CameraMatrices *")] SnowEngineCameraMatrices* outMatrices);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_SceneGetEntities([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_EntityInfo *")] SnowEngineEntityInfo* outEntities, [NativeTypeName("uint32_t *")] uint* inOutCount);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityCreate([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* tag, [NativeTypeName("uint32_t *")] uint* outEntityId);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityDestroy([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityDuplicate([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t *")] uint* outNewEntityId);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetTag([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* tag);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetVisible([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t")] uint visibility);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetParent([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t")] uint parentId);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityAddComponent([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t")] uint component);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityRemoveComponent([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t")] uint component);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityGetTransform([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("SnowEngine_Transform *")] SnowEngineTransform* outTransform);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetTransform([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const SnowEngine_Transform *")] SnowEngineTransform* transform);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityGetModelPath([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetModel([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* manifestPath);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityGetMaterialSlots([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("SnowEngine_MaterialSlotInfo *")] SnowEngineMaterialSlotInfo* outSlots, [NativeTypeName("uint32_t *")] uint* inOutCount);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityGetMaterialTexturePath([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* nodePath, [NativeTypeName("uint32_t")] uint slotIndex, [NativeTypeName("const char *")] sbyte* bindingName, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetMaterialSettings([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* nodePath, [NativeTypeName("uint32_t")] uint slotIndex, [NativeTypeName("const SnowEngine_MaterialSettings *")] SnowEngineMaterialSettings* settings, [NativeTypeName("uint32_t")] uint writeFlags);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetMaterialTexture([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* nodePath, [NativeTypeName("uint32_t")] uint slotIndex, [NativeTypeName("const char *")] sbyte* bindingName, [NativeTypeName("const char *")] sbyte* texturePath, [NativeTypeName("uint32_t")] uint writeFlags);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityCreateMaterialInstance([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* nodePath, [NativeTypeName("uint32_t")] uint slotIndex, [NativeTypeName("const char *")] sbyte* suggestedName, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityAssignMaterial([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const char *")] sbyte* nodePath, [NativeTypeName("uint32_t")] uint slotIndex, [NativeTypeName("const char *")] sbyte* materialManifestPath);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_MaterialGetManifestInfo([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* manifestPath, [NativeTypeName("SnowEngine_MaterialSlotInfo *")] SnowEngineMaterialSlotInfo* outInfo);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_MaterialGetManifestTexturePath([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* manifestPath, [NativeTypeName("const char *")] sbyte* bindingName, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_MaterialSetManifestSettings([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* manifestPath, [NativeTypeName("const SnowEngine_MaterialSettings *")] SnowEngineMaterialSettings* settings, [NativeTypeName("uint32_t")] uint writeFlags);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_MaterialSetManifestTexture([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* manifestPath, [NativeTypeName("const char *")] sbyte* bindingName, [NativeTypeName("const char *")] sbyte* texturePath, [NativeTypeName("uint32_t")] uint writeFlags);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntityGetLight([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("uint32_t")] uint type, [NativeTypeName("SnowEngine_LightData *")] SnowEngineLightData* outData);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_EntitySetLight([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("uint32_t")] uint entityId, [NativeTypeName("const SnowEngine_LightData *")] SnowEngineLightData* data);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_AssetImportModel([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* sourcePath, [NativeTypeName("const char *")] sbyte* optionalName, [NativeTypeName("char *")] sbyte* buffer, [NativeTypeName("uint32_t *")] uint* inOutSize);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_AssetReimportModel([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const char *")] sbyte* manifestPath);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_GraphicsGetSettings([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_RenderSettings *")] SnowEngineRenderSettings* outSettings);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_GraphicsSetSettings([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("const SnowEngine_RenderSettings *")] SnowEngineRenderSettings* settings);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_GraphicsGetPerformanceStats([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, [NativeTypeName("SnowEngine_PerformanceStats *")] SnowEnginePerformanceStats* outStats);

        [DllImport("SnowEngine", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: NativeTypeName("SnowEngine_Result")]
        public static extern SnowEngineResult SnowEngine_PickEntity([NativeTypeName("SnowEngine_Engine *")] SnowEngineEngine* engine, float normalizedX, float normalizedY, [NativeTypeName("SnowEngine_PickResult *")] SnowEnginePickResult* outResult);

        [NativeTypeName("#define SNOWENGINE_API_VERSION 4u")]
        public const uint SNOWENGINE_API_VERSION = 4U;

        [NativeTypeName("#define SNOWENGINE_INVALID_ENTITY_ID 0xFFFFFFFFu")]
        public const uint SNOWENGINE_INVALID_ENTITY_ID = 0xFFFFFFFFU;
    }

    /// <summary>Defines the type of a member as it was used in the native signature.</summary>
    [AttributeUsage(AttributeTargets.Struct | AttributeTargets.Enum | AttributeTargets.Property | AttributeTargets.Field | AttributeTargets.Parameter | AttributeTargets.ReturnValue, AllowMultiple = false, Inherited = true)]
    [Conditional("DEBUG")]
    internal sealed partial class NativeTypeNameAttribute : Attribute
    {
        private readonly string _name;

        /// <summary>Initializes a new instance of the <see cref="NativeTypeNameAttribute" /> class.</summary>
        /// <param name="name">The name of the type that was used in the native signature.</param>
        public NativeTypeNameAttribute(string name)
        {
            _name = name;
        }

        /// <summary>Gets the name of the type that was used in the native signature.</summary>
        public string Name => _name;
    }

    /// <summary>Defines the annotation found in a native declaration.</summary>
    [AttributeUsage(AttributeTargets.Struct | AttributeTargets.Enum | AttributeTargets.Property | AttributeTargets.Field | AttributeTargets.Parameter | AttributeTargets.ReturnValue, AllowMultiple = true, Inherited = false)]
    [Conditional("DEBUG")]
    internal sealed partial class NativeAnnotationAttribute : Attribute
    {
        private readonly string _annotation;

        /// <summary>Initializes a new instance of the <see cref="NativeAnnotationAttribute" /> class.</summary>
        /// <param name="annotation">The annotation that was used in the native declaration.</param>
        public NativeAnnotationAttribute(string annotation)
        {
            _annotation = annotation;
        }

        /// <summary>Gets the annotation that was used in the native declaration.</summary>
        public string Annotation => _annotation;
    }
}
