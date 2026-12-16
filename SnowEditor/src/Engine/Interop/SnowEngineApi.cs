using System;
using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop;

internal static partial class SnowEngineApi
{
    public const uint ApiVersion = 1;

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EngineCreate")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial EngineType.Result EngineCreate(
        ref EngineType.EngineConfig engineConfig,
        out IntPtr engine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_EngineDestroy")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial void EngineDestroy(IntPtr engine);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_SetViewport")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial EngineType.Result EngineSetViewport(
        IntPtr engine,
        uint width,
        uint height);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_Step")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial EngineType.Result EngineStep(IntPtr engine, float dtSeconds);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_TryAcquireFrame")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial EngineType.Result EngineTryAcquireFrame(
        IntPtr engine,
        out EngineType.FrameView frame);

    [LibraryImport("SnowEngine", EntryPoint = "SnowEngine_ReleaseFrame")]
    [UnmanagedCallConv(CallConvs = [typeof(System.Runtime.CompilerServices.CallConvCdecl)])]
    public static partial EngineType.Result EngineReleaseFrame(
        IntPtr engine,
        ref EngineType.FrameView frame);
}
