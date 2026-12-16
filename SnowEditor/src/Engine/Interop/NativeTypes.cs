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
    ErrorInternal = 8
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

[Flags]
internal enum SnowEngineFlags : uint
{
    None = 0,
    Validation = 1u << 0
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
