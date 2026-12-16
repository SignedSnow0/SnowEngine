using System;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform;

namespace SnowEditor.Gui.Viewport;

/// <summary>
/// Presents renderer frames in Avalonia using a reusable WriteableBitmap.
/// Frames are polled while the control is attached to a visual tree.
/// </summary>
public sealed class ViewportControl : Control
{
    private const int MaxViewportDimension = 16384;

    private IFrameSource? _frameSource;
    private TopLevel? _topLevel;
    private WriteableBitmap? _bitmap;
    private bool _isAttached;
    private bool _frameRequestPending;
    private int _requestedHeight;

    public IFrameSource? FrameSource
    {
        get => _frameSource;
        set
        {
            if (ReferenceEquals(_frameSource, value))
            {
                return;
            }

            _frameSource = value;
            _bitmap?.Dispose();
            _bitmap = null;
            RequestedWidth = 0;
            _requestedHeight = 0;

            if (_isAttached)
            {
                RequestViewportSize(Bounds.Size);
            }

            InvalidateVisual();
        }
    }

    private int RequestedWidth { get; set; }
    private int RequestedHeight { get; set; }

    protected override void OnAttachedToVisualTree(VisualTreeAttachmentEventArgs e)
    {
        base.OnAttachedToVisualTree(e);

        _topLevel = TopLevel.GetTopLevel(this);
        _isAttached = true;
        RequestViewportSize(Bounds.Size);
        ScheduleFrame();
    }

    protected override void OnDetachedFromVisualTree(VisualTreeAttachmentEventArgs e)
    {
        _isAttached = false;
        _topLevel = null;
        base.OnDetachedFromVisualTree(e);
    }

    protected override Size ArrangeOverride(Size finalSize)
    {
        var result = base.ArrangeOverride(finalSize);
        RequestViewportSize(finalSize);
        return result;
    }

    public override void Render(DrawingContext context)
    {
        base.Render(context);

        var bounds = new Rect(Bounds.Size);
        context.FillRectangle(Brushes.Black, bounds);

        if (_bitmap is null)
        {
            return;
        }

        var source = new Rect(
            0,
            0,
            _bitmap.PixelSize.Width,
            _bitmap.PixelSize.Height);
        context.DrawImage(_bitmap, source, bounds);
    }

    private void ScheduleFrame()
    {
        if (!_isAttached || _frameRequestPending || _topLevel is null)
        {
            return;
        }

        _frameRequestPending = true;
        _topLevel.RequestAnimationFrame(OnAnimationFrame);
    }

    private void OnAnimationFrame(TimeSpan frameTime)
    {
        _frameRequestPending = false;
        if (!_isAttached)
        {
            return;
        }

        RequestViewportSize(Bounds.Size);
        PollFrame();
        ScheduleFrame();
    }

    private void PollFrame()
    {
        var source = _frameSource;
        if (source is null)
        {
            return;
        }

        using var lease = source.TryAcquireFrame();
        if (lease is null)
        {
            return;
        }

        if (_bitmap is null ||
            _bitmap.PixelSize.Width != lease.Width ||
            _bitmap.PixelSize.Height != lease.Height)
        {
            _bitmap?.Dispose();
            _bitmap = new WriteableBitmap(
                new PixelSize(lease.Width, lease.Height),
                new Vector(96, 96),
                PixelFormat.Rgba8888,
                AlphaFormat.Unpremul);
        }

        using (var framebuffer = _bitmap.Lock())
        {
            CopyPixels(lease, framebuffer);
        }

        InvalidateVisual();
    }

    private void RequestViewportSize(Size logicalSize)
    {
        var source = _frameSource;
        if (source is null || logicalSize.Width <= 0 || logicalSize.Height <= 0)
        {
            return;
        }

        var scale = _topLevel?.RenderScaling ?? 1.0;
        if (!double.IsFinite(scale) || scale <= 0)
        {
            scale = 1.0;
        }

        var width = Math.Clamp(
            (int)Math.Round(logicalSize.Width * scale),
            1,
            MaxViewportDimension);
        var height = Math.Clamp(
            (int)Math.Round(logicalSize.Height * scale),
            1,
            MaxViewportDimension);

        if (width == RequestedWidth && height == _requestedHeight)
        {
            return;
        }

        RequestedWidth = width;
        _requestedHeight = height;
        source.RequestViewportSize(width, height);
    }

    private static unsafe void CopyPixels(FrameLease lease, ILockedFramebuffer framebuffer)
    {
        var copyWidth = Math.Min(lease.Width, framebuffer.Size.Width);
        var copyHeight = Math.Min(lease.Height, framebuffer.Size.Height);
        var rowBytes = copyWidth * 4;
        if (rowBytes <= 0 || copyHeight <= 0)
        {
            return;
        }

        var source = lease.Pixels.Span;
        var destinationBase = (byte*)framebuffer.Address;

        for (var y = 0; y < copyHeight; y++)
        {
            var sourceRow = source.Slice(y * lease.Stride, rowBytes);
            var destination = new Span<byte>(
                destinationBase + (long)y * framebuffer.RowBytes,
                rowBytes);
            sourceRow.CopyTo(destination);
        }
    }
}
