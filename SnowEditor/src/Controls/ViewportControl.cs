using System.Globalization;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform;
using Avalonia.Threading;
using SnowEditor.Engine;
using SnowEditor.ViewModels;

namespace SnowEditor.Controls;

public sealed class ViewportControl : Control
{
    private static readonly IBrush BackgroundBrush = new SolidColorBrush(Color.FromRgb(18, 20, 24));
    private static readonly IPen GridPen = new Pen(new SolidColorBrush(Color.FromArgb(40, 255, 255, 255)), 1.0);
    private static readonly IBrush PlaceholderTextBrush = new SolidColorBrush(Color.FromRgb(180, 188, 200));

    public static readonly StyledProperty<IFrameSource?> FrameSourceProperty =
        AvaloniaProperty.Register<ViewportControl, IFrameSource?>(nameof(FrameSource));

    public static readonly StyledProperty<ViewportGizmoMode> GizmoModeProperty =
        AvaloniaProperty.Register<ViewportControl, ViewportGizmoMode>(nameof(GizmoMode), ViewportGizmoMode.Select);

    public static readonly StyledProperty<bool> ShowGridProperty =
        AvaloniaProperty.Register<ViewportControl, bool>(nameof(ShowGrid), false);

    public static readonly StyledProperty<bool> HasSelectedTransformProperty =
        AvaloniaProperty.Register<ViewportControl, bool>(nameof(HasSelectedTransform), false);

    public static readonly StyledProperty<TransformDto> SelectedTransformProperty =
        AvaloniaProperty.Register<ViewportControl, TransformDto>(nameof(SelectedTransform), TransformDto.Identity);

    private enum CameraDragMode
    {
        None,
        Orbit,
        Pan,
        Zoom
    }

    private readonly ViewportGizmoOverlay _gizmoOverlay = new();
    private IFrameSource? _subscribedSource;
    private WriteableBitmap? _bitmap;
    private uint _bitmapWidth;
    private uint _bitmapHeight;
    private int _renderQueued;
    private bool _isAttached;

    private CameraDragMode _cameraDragMode = CameraDragMode.None;
    private Point _lastPointerPos;

    static ViewportControl()
    {
        AffectsRender<ViewportControl>(
            FrameSourceProperty,
            GizmoModeProperty,
            ShowGridProperty,
            HasSelectedTransformProperty,
            SelectedTransformProperty);
    }

    public ViewportControl()
    {
        ClipToBounds = true;
        Focusable = true;
    }

    public IFrameSource? FrameSource
    {
        get => GetValue(FrameSourceProperty);
        set => SetValue(FrameSourceProperty, value);
    }

    public ViewportGizmoMode GizmoMode
    {
        get => GetValue(GizmoModeProperty);
        set => SetValue(GizmoModeProperty, value);
    }

    public bool ShowGrid
    {
        get => GetValue(ShowGridProperty);
        set => SetValue(ShowGridProperty, value);
    }

    public bool HasSelectedTransform
    {
        get => GetValue(HasSelectedTransformProperty);
        set => SetValue(HasSelectedTransformProperty, value);
    }

    public TransformDto SelectedTransform
    {
        get => GetValue(SelectedTransformProperty);
        set => SetValue(SelectedTransformProperty, value);
    }

    public event Action<float, float>? CameraOrbitRequested;
    public event Action<float, float>? CameraPanRequested;
    public event Action<float>? CameraZoomRequested;
    public event Action? FocusSelectedRequested;
    public event Action? DeleteSelectedRequested;
    public event Action<ViewportGizmoMode>? GizmoModeChangeRequested;
    public event Action<TransformDto>? GizmoTransformChanged;
    public event Action<float, float>? PickRequested;

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);

        if (change.Property == FrameSourceProperty)
        {
            RebindSource();
            PushCurrentViewportSize();
            InvalidateVisual();
        }
        else if (change.Property == BoundsProperty)
        {
            PushCurrentViewportSize();
        }
    }

    protected override void OnAttachedToVisualTree(VisualTreeAttachmentEventArgs e)
    {
        base.OnAttachedToVisualTree(e);
        _isAttached = true;
        RebindSource();
        PushCurrentViewportSize();
        InvalidateVisual();
    }

    protected override void OnDetachedFromVisualTree(VisualTreeAttachmentEventArgs e)
    {
        _isAttached = false;
        UnsubscribeSource();
        Interlocked.Exchange(ref _renderQueued, 0);
        _bitmap?.Dispose();
        _bitmap = null;
        base.OnDetachedFromVisualTree(e);
    }

    protected override void OnPointerPressed(PointerPressedEventArgs e)
    {
        base.OnPointerPressed(e);
        Focus();

        var pos = e.GetPosition(this);
        var props = e.GetCurrentPoint(this).Properties;
        var mods = e.KeyModifiers;
        var bounds = new Rect(Bounds.Size);
        var camera = FrameSource?.LatestCameraMatrices;

        // 1. Check gizmo hit first on plain Left-Click
        if (props.IsLeftButtonPressed && !mods.HasFlag(KeyModifiers.Alt) &&
            HasSelectedTransform && GizmoMode != ViewportGizmoMode.Select)
        {
            if (_gizmoOverlay.TryBeginDrag(pos, bounds, camera, SelectedTransform, GizmoMode))
            {
                e.Pointer.Capture(this);
                InvalidateVisual();
                e.Handled = true;
                return;
            }
        }

        // 1b. Mouse picking on plain Left-Click in all modes when not dragging a gizmo handle
        if (props.IsLeftButtonPressed && !mods.HasFlag(KeyModifiers.Alt))
        {
            if (bounds.Width >= 1.0 && bounds.Height >= 1.0)
            {
                float u = (float)((pos.X - bounds.X) / bounds.Width);
                float v = (float)((pos.Y - bounds.Y) / bounds.Height);
                if (u is >= 0f and <= 1f && v is >= 0f and <= 1f)
                {
                    PickRequested?.Invoke(u, v);
                    e.Handled = true;
                    return;
                }
            }
        }

        // 2. Camera navigation (Blender-style MMB + Alt/RMB convenience)
        if (props.IsMiddleButtonPressed)
        {
            if (mods.HasFlag(KeyModifiers.Shift) || mods.HasFlag(KeyModifiers.Alt))
            {
                _cameraDragMode = CameraDragMode.Pan;
            }
            else if (mods.HasFlag(KeyModifiers.Control))
            {
                _cameraDragMode = CameraDragMode.Zoom;
            }
            else
            {
                _cameraDragMode = CameraDragMode.Orbit;
            }
        }
        else if (props.IsRightButtonPressed)
        {
            _cameraDragMode = mods.HasFlag(KeyModifiers.Shift) ? CameraDragMode.Pan : CameraDragMode.Orbit;
        }
        else if (props.IsLeftButtonPressed && mods.HasFlag(KeyModifiers.Alt))
        {
            _cameraDragMode = mods.HasFlag(KeyModifiers.Shift) ? CameraDragMode.Pan : CameraDragMode.Orbit;
        }

        if (_cameraDragMode != CameraDragMode.None)
        {
            _lastPointerPos = pos;
            e.Pointer.Capture(this);
            e.Handled = true;
        }
    }

    protected override void OnPointerMoved(PointerEventArgs e)
    {
        base.OnPointerMoved(e);

        var pos = e.GetPosition(this);
        var bounds = new Rect(Bounds.Size);

        if (_gizmoOverlay.IsDragging)
        {
            if (_gizmoOverlay.TryUpdateDrag(pos, bounds, GizmoMode, out var updated))
            {
                SelectedTransform = updated;
                GizmoTransformChanged?.Invoke(updated);
                InvalidateVisual();
            }

            e.Handled = true;
            return;
        }

        if (_cameraDragMode != CameraDragMode.None)
        {
            float dx = (float)(pos.X - _lastPointerPos.X);
            float dy = (float)(pos.Y - _lastPointerPos.Y);
            _lastPointerPos = pos;

            switch (_cameraDragMode)
            {
                case CameraDragMode.Orbit:
                    CameraOrbitRequested?.Invoke(dx, dy);
                    break;
                case CameraDragMode.Pan:
                    CameraPanRequested?.Invoke(dx, dy);
                    break;
                case CameraDragMode.Zoom:
                    CameraZoomRequested?.Invoke(-dy * 0.05f);
                    break;
            }

            e.Handled = true;
            return;
        }

        if (HasSelectedTransform && GizmoMode != ViewportGizmoMode.Select)
        {
            var camera = FrameSource?.LatestCameraMatrices;
            if (_gizmoOverlay.UpdateHover(pos, bounds, camera, SelectedTransform, GizmoMode))
            {
                InvalidateVisual();
            }
        }
    }

    protected override void OnPointerReleased(PointerReleasedEventArgs e)
    {
        base.OnPointerReleased(e);

        if (_gizmoOverlay.IsDragging)
        {
            _gizmoOverlay.EndDrag();
            e.Pointer.Capture(null);
            InvalidateVisual();
            e.Handled = true;
            return;
        }

        if (_cameraDragMode != CameraDragMode.None)
        {
            _cameraDragMode = CameraDragMode.None;
            e.Pointer.Capture(null);
            e.Handled = true;
        }
    }

    protected override void OnPointerCaptureLost(PointerCaptureLostEventArgs e)
    {
        base.OnPointerCaptureLost(e);
        _gizmoOverlay.EndDrag();
        _cameraDragMode = CameraDragMode.None;
    }

    protected override void OnPointerWheelChanged(PointerWheelEventArgs e)
    {
        base.OnPointerWheelChanged(e);

        if (Math.Abs(e.Delta.Y) > 1e-5)
        {
            CameraZoomRequested?.Invoke((float)e.Delta.Y);
            e.Handled = true;
        }
    }

    protected override void OnKeyDown(KeyEventArgs e)
    {
        base.OnKeyDown(e);

        if (e.KeyModifiers != KeyModifiers.None)
        {
            return;
        }

        switch (e.Key)
        {
            case Key.Q:
                GizmoModeChangeRequested?.Invoke(ViewportGizmoMode.Select);
                e.Handled = true;
                break;
            case Key.W:
                GizmoModeChangeRequested?.Invoke(ViewportGizmoMode.Translate);
                e.Handled = true;
                break;
            case Key.E:
                GizmoModeChangeRequested?.Invoke(ViewportGizmoMode.Rotate);
                e.Handled = true;
                break;
            case Key.R:
                GizmoModeChangeRequested?.Invoke(ViewportGizmoMode.Scale);
                e.Handled = true;
                break;
            case Key.F:
                FocusSelectedRequested?.Invoke();
                e.Handled = true;
                break;
            case Key.Delete:
                DeleteSelectedRequested?.Invoke();
                e.Handled = true;
                break;
        }
    }

    public override void Render(DrawingContext context)
    {
        base.Render(context);

        var bounds = new Rect(Bounds.Size);
        if (bounds.Width <= 0 || bounds.Height <= 0)
        {
            return;
        }

        context.FillRectangle(BackgroundBrush, bounds);

        if (Design.IsDesignMode)
        {
            DrawPlaceholder(context, bounds, "SnowEngine Viewport (Design Preview)");
            return;
        }

        var source = FrameSource;
        if (source is null)
        {
            DrawPlaceholder(context, bounds, "No engine frame source attached");
            return;
        }

        if (source.TryAcquireFrame(out var lease) && lease is not null)
        {
            using (lease)
            {
                CopyLeaseToBitmap(lease);
            }
        }

        if (_bitmap is not null && _bitmapWidth > 0 && _bitmapHeight > 0)
        {
            var srcRect = new Rect(0, 0, _bitmapWidth, _bitmapHeight);
            using (context.PushRenderOptions(new RenderOptions
            {
                BitmapInterpolationMode = BitmapInterpolationMode.LowQuality
            }))
            {
                context.DrawImage(_bitmap, srcRect, bounds);
            }

            var camera = source.LatestCameraMatrices;
            if (camera is not null)
            {
                if (ShowGrid)
                {
                    _gizmoOverlay.RenderGrid(context, bounds, camera);
                }

                if (HasSelectedTransform && GizmoMode != ViewportGizmoMode.Select)
                {
                    _gizmoOverlay.RenderGizmo(context, bounds, camera, SelectedTransform, GizmoMode);
                }
            }
        }
        else
        {
            var label = source.State switch
            {
                EngineState.Initializing => source.StatusMessage,
                EngineState.Faulted => source.StatusMessage,
                _ => "Waiting for first frame from SnowEngine..."
            };
            DrawPlaceholder(context, bounds, label);
        }
    }

    private void RebindSource()
    {
        UnsubscribeSource();

        if (!_isAttached || Design.IsDesignMode)
        {
            return;
        }

        var source = FrameSource;
        if (source is null)
        {
            return;
        }

        _subscribedSource = source;
        source.FrameReady += OnSourceFrameReady;
        source.StateChanged += OnSourceStateChanged;
    }

    private void UnsubscribeSource()
    {
        if (_subscribedSource is null)
        {
            return;
        }

        _subscribedSource.FrameReady -= OnSourceFrameReady;
        _subscribedSource.StateChanged -= OnSourceStateChanged;
        _subscribedSource = null;
    }

    private void OnSourceFrameReady() => QueueInvalidateVisual();
    private void OnSourceStateChanged() => QueueInvalidateVisual();

    private void QueueInvalidateVisual()
    {
        if (!_isAttached)
        {
            return;
        }

        if (Interlocked.CompareExchange(ref _renderQueued, 1, 0) != 0)
        {
            return;
        }

        Dispatcher.UIThread.Post(() =>
        {
            Interlocked.Exchange(ref _renderQueued, 0);
            if (_isAttached)
            {
                InvalidateVisual();
            }
        }, DispatcherPriority.Render);
    }

    private void PushCurrentViewportSize()
    {
        if (!_isAttached || Design.IsDesignMode)
        {
            return;
        }

        var source = FrameSource;
        if (source is null)
        {
            return;
        }

        var size = Bounds.Size;
        if (size.Width < 1.0 || size.Height < 1.0)
        {
            return;
        }

        var scaling = TopLevel.GetTopLevel(this)?.RenderScaling ?? 1.0;
        var pixelWidth = (uint)Math.Clamp((int)Math.Round(size.Width * scaling), 1, 16384);
        var pixelHeight = (uint)Math.Clamp((int)Math.Round(size.Height * scaling), 1, 16384);

        source.RequestResize(pixelWidth, pixelHeight);
    }

    private unsafe void CopyLeaseToBitmap(FrameLease lease)
    {
        if (!lease.IsRgba8 || lease.Data == IntPtr.Zero || lease.Width == 0 || lease.Height == 0)
        {
            return;
        }

        if (_bitmap is null || _bitmapWidth != lease.Width || _bitmapHeight != lease.Height)
        {
            _bitmap?.Dispose();
            _bitmap = new WriteableBitmap(
                new PixelSize((int)lease.Width, (int)lease.Height),
                new Vector(96, 96),
                PixelFormats.Rgba8888,
                AlphaFormat.Opaque);
            _bitmapWidth = lease.Width;
            _bitmapHeight = lease.Height;
        }

        using var fb = _bitmap.Lock();
        var srcPtr = (byte*)lease.Data;
        var dstPtr = (byte*)fb.Address;

        var srcStride = (long)lease.Stride;
        var dstStride = (long)fb.RowBytes;
        var rowBytes = Math.Min(srcStride, dstStride);
        var height = (int)lease.Height;

        if (srcStride == dstStride)
        {
            var totalBytes = Math.Min((long)lease.DataSize, dstStride * height);
            if (totalBytes > 0)
            {
                Buffer.MemoryCopy(srcPtr, dstPtr, dstStride * height, totalBytes);
            }
        }
        else
        {
            for (var y = 0; y < height; y++)
            {
                Buffer.MemoryCopy(
                    srcPtr + (y * srcStride),
                    dstPtr + (y * dstStride),
                    dstStride,
                    rowBytes);
            }
        }
    }

    private static void DrawPlaceholder(DrawingContext context, Rect bounds, string message)
    {
        const double step = 32.0;
        for (var x = step; x < bounds.Width; x += step)
        {
            context.DrawLine(GridPen, new Point(x, 0), new Point(x, bounds.Height));
        }

        for (var y = step; y < bounds.Height; y += step)
        {
            context.DrawLine(GridPen, new Point(0, y), new Point(bounds.Width, y));
        }

        var maxWidth = Math.Max(1.0, bounds.Width - 32.0);
        var formatted = new FormattedText(
            message,
            CultureInfo.CurrentCulture,
            FlowDirection.LeftToRight,
            Typeface.Default,
            14,
            PlaceholderTextBrush)
        {
            MaxTextWidth = maxWidth,
            TextAlignment = TextAlignment.Center
        };

        var origin = new Point(
            (bounds.Width - maxWidth) * 0.5,
            (bounds.Height - formatted.Height) * 0.5);

        context.DrawText(formatted, origin);
    }
}
