using System;
using System.Threading;

namespace SnowEditor.Gui.Viewport;

/// <summary>
/// A borrowed, tightly described RGBA8 frame. Dispose it to release the lease
/// back to the source.
/// </summary>
public sealed class FrameLease : IDisposable
{
    private Action? _release;

    public FrameLease(
        ReadOnlyMemory<byte> pixels,
        int width,
        int height,
        int stride,
        Action? release = null)
    {
        if (width <= 0)
        {
            throw new ArgumentOutOfRangeException(nameof(width));
        }
        if (height <= 0)
        {
            throw new ArgumentOutOfRangeException(nameof(height));
        }
        if (stride < width * 4)
        {
            throw new ArgumentOutOfRangeException(nameof(stride));
        }

        var required = (long)stride * (height - 1) + (long)width * 4;
        if (pixels.Length < required)
        {
            throw new ArgumentException(
                "Pixel buffer is too small for the supplied dimensions.",
                nameof(pixels));
        }

        Pixels = pixels;
        Width = width;
        Height = height;
        Stride = stride;
        _release = release;
    }

    public ReadOnlyMemory<byte> Pixels { get; }
    public int Width { get; }
    public int Height { get; }
    public int Stride { get; }

    public void Dispose()
    {
        Interlocked.Exchange(ref _release, null)?.Invoke();
    }
}

/// <summary>
/// Supplies the viewport with renderer frames and accepts viewport size hints.
/// </summary>
public interface IFrameSource
{
    /// <summary>
    /// Returns the newest available frame, or null when none is ready. The
    /// caller must dispose a returned lease.
    /// </summary>
    FrameLease? TryAcquireFrame();

    /// <summary>
    /// Requests a viewport size in physical pixels. The request is a hint and
    /// may be applied on a later frame.
    /// </summary>
    void RequestViewportSize(int width, int height);
}
