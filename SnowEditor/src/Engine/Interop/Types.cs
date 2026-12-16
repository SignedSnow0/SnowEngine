using System;
using System.Runtime.InteropServices;

namespace SnowEditor.Engine.Interop.EngineType;

internal enum Result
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
}

internal enum Backend : uint
{
    Auto = 0,
    Vulkan = 1,
}

internal enum PixelFormat : uint
{
    Rgba8Unorm = 1,
}

[Flags]
internal enum Flags : uint
{
    None = 0,
    Validation = 1u << 0,
}

[StructLayout(LayoutKind.Sequential)]
internal struct EngineConfig
{
    public uint StructSize;
    public uint ApiVersion;
    public IntPtr EngineAssetsRoot;
    public IntPtr CacheRoot;
    public uint Backend;
    public uint FramesInFlight;
    public uint InitialWidth;
    public uint InitialHeight;
    public uint Flags;
    public uint Reserved0;
    public uint Reserved1;
    public uint Reserved2;
    public uint Reserved3;
    public uint Reserved4;
    public uint Reserved5;
    public uint Reserved6;
    public uint Reserved7;
}

[StructLayout(LayoutKind.Sequential)]
internal struct FrameView
{
    public uint Width;
    public uint Height;
    public uint Stride;
    public uint Format;
    public ulong FrameId;
    public ulong DataSize;
    public ulong LeaseId;
    public IntPtr Data;
    public ulong Reserved0;
    public ulong Reserved1;
    public ulong Reserved2;
    public ulong Reserved3;
}
