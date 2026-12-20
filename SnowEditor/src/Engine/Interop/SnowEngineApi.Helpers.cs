using System.Runtime.InteropServices;
using System.Text;

namespace SnowEditor.Engine.Interop;

/// <summary>
/// Hand-written ergonomic facade over the raw P/Invoke surface. All string
/// out-parameters follow the native contract: pass a buffer and size, retry
/// with the required size reported on SE_ERROR_BUFFER_TOO_SMALL.
/// </summary>
internal static unsafe partial class SnowEngineApi
{
    public static string GetLastErrorText(IntPtr engine)
    {
        uint size = 1024;
        var scratch = stackalloc byte[1024];
        var result = GetLastError(engine, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = GetLastError(engine, p, ref size);
                return result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty;
            }
        }

        return result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty;
    }

    public static string EntityGetModelPathText(IntPtr engine, uint entityId)
    {
        uint size = 512;
        var scratch = stackalloc byte[512];
        var result = EntityGetModelPath(engine, entityId, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = EntityGetModelPath(engine, entityId, p, ref size);
                return result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty;
            }
        }

        return result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty;
    }

    public static string EntityGetMaterialTexturePathText(
        IntPtr engine, uint entityId, string nodePath, uint slotIndex, string bindingName)
    {
        uint size = 512;
        var scratch = stackalloc byte[512];
        var result = EntityGetMaterialTexturePath(
            engine, entityId, nodePath, slotIndex, bindingName, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = EntityGetMaterialTexturePath(
                    engine, entityId, nodePath, slotIndex, bindingName, p, ref size);
                return result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty;
            }
        }

        return result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty;
    }

    public static string MaterialGetManifestTexturePathText(
        IntPtr engine, string manifestPath, string bindingName)
    {
        uint size = 512;
        var scratch = stackalloc byte[512];
        var result = MaterialGetManifestTexturePath(
            engine, manifestPath, bindingName, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = MaterialGetManifestTexturePath(
                    engine, manifestPath, bindingName, p, ref size);
                return result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty;
            }
        }

        return result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty;
    }

    public static (SnowEngineResult Result, string Value) EntityCreateMaterialInstanceText(
        IntPtr engine, uint entityId, string nodePath, uint slotIndex, string? suggestedName)
    {
        uint size = 512;
        var scratch = stackalloc byte[512];
        var result = EntityCreateMaterialInstance(
            engine, entityId, nodePath, slotIndex, suggestedName, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = EntityCreateMaterialInstance(
                    engine, entityId, nodePath, slotIndex, suggestedName, p, ref size);
                return (result, result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty);
            }
        }

        return (result, result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty);
    }

    public static (SnowEngineResult Result, string Value) ImportModelText(
        IntPtr engine, string sourcePath, string? optionalName)
    {
        uint size = 512;
        var scratch = stackalloc byte[512];
        var result = AssetImportModel(engine, sourcePath, optionalName, scratch, ref size);
        if (result == SnowEngineResult.ErrorBufferTooSmall)
        {
            var heap = new byte[size];
            fixed (byte* p = heap)
            {
                result = AssetImportModel(engine, sourcePath, optionalName, p, ref size);
                return (result, result == SnowEngineResult.Ok ? DecodeUtf8(p, size) : string.Empty);
            }
        }

        return (result, result == SnowEngineResult.Ok ? DecodeUtf8(scratch, size) : string.Empty);
    }

    private static string DecodeUtf8(byte* buffer, uint size)
    {
        if (buffer == null || size == 0)
        {
            return string.Empty;
        }

        uint len = 0;
        var max = size - 1; // buffer includes the NUL terminator
        while (len < max && buffer[len] != 0)
        {
            len++;
        }

        return len == 0 ? string.Empty : Encoding.UTF8.GetString(buffer, (int)len);
    }
}

internal partial struct SnowEngineVec3
{
    public SnowEngineVec3(float x, float y, float z)
    {
        X = x;
        Y = y;
        Z = z;
    }
}

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate void SnowEngineNativeLogCallback(uint level, IntPtr messagePtr, IntPtr userData);
