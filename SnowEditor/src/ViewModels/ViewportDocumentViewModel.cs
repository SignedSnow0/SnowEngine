using Avalonia.Controls;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;
using SnowEditor.Engine;

namespace SnowEditor.ViewModels;

public enum ViewportGizmoMode
{
    Select,
    Translate,
    Rotate,
    Scale
}

public sealed partial class ViewportDocumentViewModel : Document
{
    [ObservableProperty]
    private IFrameSource? _frameSource;

    [ObservableProperty]
    private bool _showStatsOverlay = true;

    [ObservableProperty]
    private bool _isPaused;

    [ObservableProperty]
    private string _resolutionText = "0 x 0";

    [ObservableProperty]
    private string _fpsText = "-- FPS";

    [ObservableProperty]
    private string _frameTimeText = "-- ms";

    [ObservableProperty]
    private string _statusMessage = "Initializing...";

    [ObservableProperty]
    private bool _hasError;

    [ObservableProperty]
    private ViewportGizmoMode _gizmoMode = ViewportGizmoMode.Select;

    [ObservableProperty]
    private bool _showGrid = true;

    public ViewportDocumentViewModel()
        : this(null)
    {
    }

    public ViewportDocumentViewModel(IFrameSource? frameSource)
    {
        Id = "Viewport";
        Title = "Viewport";
        CanClose = false;
        CanFloat = true;
        CanPin = false;
        FrameSource = frameSource;

        if (Design.IsDesignMode)
        {
            ResolutionText = "1280 x 720";
            FpsText = "171 FPS";
            FrameTimeText = "5.83 ms";
            StatusMessage = "Design Preview";
            HasError = false;
        }
    }

    public string PauseButtonText => IsPaused ? "Resume" : "Pause";
    public string TelemetryCompactText => $"{FpsText}   {FrameTimeText}";

    public bool IsSelectMode => GizmoMode == ViewportGizmoMode.Select;
    public bool IsTranslateMode => GizmoMode == ViewportGizmoMode.Translate;
    public bool IsRotateMode => GizmoMode == ViewportGizmoMode.Rotate;
    public bool IsScaleMode => GizmoMode == ViewportGizmoMode.Scale;

    partial void OnIsPausedChanged(bool value)
    {
        OnPropertyChanged(nameof(PauseButtonText));
    }

    partial void OnFpsTextChanged(string value)
    {
        OnPropertyChanged(nameof(TelemetryCompactText));
    }

    partial void OnFrameTimeTextChanged(string value)
    {
        OnPropertyChanged(nameof(TelemetryCompactText));
    }

    partial void OnGizmoModeChanged(ViewportGizmoMode value)
    {
        OnPropertyChanged(nameof(IsSelectMode));
        OnPropertyChanged(nameof(IsTranslateMode));
        OnPropertyChanged(nameof(IsRotateMode));
        OnPropertyChanged(nameof(IsScaleMode));
    }

    public void UpdateFromSource(IFrameSource source)
    {
        var metrics = source.Metrics;
        IsPaused = source.IsPaused;
        ResolutionText = metrics.Width > 0 && metrics.Height > 0
            ? $"{metrics.Width} x {metrics.Height}"
            : "0 x 0";
        FpsText = metrics.Fps > 0.0 ? $"{metrics.Fps:F0} FPS" : "-- FPS";
        FrameTimeText = metrics.FrameTimeMs > 0.0 ? $"{metrics.FrameTimeMs:F2} ms" : "-- ms";
        StatusMessage = source.StatusMessage;
        HasError = source.State == EngineState.Faulted;
    }

    [RelayCommand]
    private void SetGizmoMode(ViewportGizmoMode mode)
    {
        GizmoMode = mode;
    }

    [RelayCommand]
    private void TogglePause()
    {
        if (FrameSource is null)
        {
            IsPaused = !IsPaused;
            return;
        }

        FrameSource.SetPaused(!FrameSource.IsPaused);
    }

    [RelayCommand]
    private void ToggleStatsOverlay()
    {
        ShowStatsOverlay = !ShowStatsOverlay;
    }
}
