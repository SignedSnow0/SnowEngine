using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop;

internal static partial class SnowEngineApi
{
    public const uint ApiVersion = 1u;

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
}
