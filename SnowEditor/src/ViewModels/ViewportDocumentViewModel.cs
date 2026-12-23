using System.Numerics;
using Avalonia.Controls;
using Avalonia.Threading;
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
    private readonly EditorEngineService? _engine;
    private uint? _selectedEntityId;
    private int _pickSequence;

    [ObservableProperty]
    private IFrameSource? _frameSource;

    [ObservableProperty]
    private bool _isPaused;

    [ObservableProperty]
    private string _resolutionText = "0 x 0";

    [ObservableProperty]
    private string _statusMessage = "Initializing...";

    [ObservableProperty]
    private bool _hasError;

    [ObservableProperty]
    private ViewportGizmoMode _gizmoMode = ViewportGizmoMode.Translate;

    [ObservableProperty]
    private bool _showGrid;

    [ObservableProperty]
    private bool _hasSelectedTransform;

    [ObservableProperty]
    private TransformDto _selectedTransform = TransformDto.Identity;

    [ObservableProperty]
    private bool _isModelDragOver;

    [ObservableProperty]
    private string _dragOverBannerText = string.Empty;

    public ViewportDocumentViewModel()
        : this(null, null)
    {
    }

    internal ViewportDocumentViewModel(IFrameSource? frameSource, EditorEngineService? engine)
    {
        _engine = engine;
        Id = "Viewport";
        Title = "Viewport";
        CanClose = false;
        CanFloat = true;
        CanPin = false;
        FrameSource = frameSource;

        if (Design.IsDesignMode)
        {
            ResolutionText = "1280 x 720";
            StatusMessage = "Design Preview";
            HasError = false;
        }
    }

    public string PauseButtonText => IsPaused ? "Resume" : "Pause";

    public bool IsSelectMode => GizmoMode == ViewportGizmoMode.Select;
    public bool IsTranslateMode => GizmoMode == ViewportGizmoMode.Translate;
    public bool IsRotateMode => GizmoMode == ViewportGizmoMode.Rotate;
    public bool IsScaleMode => GizmoMode == ViewportGizmoMode.Scale;

    public event Action<uint, TransformDto>? GizmoTransformEdited;
    public event Action? DeleteSelectedEntityRequested;
    public event Action<string>? ModelAssetDropped;
    public event Action<PickResultDto>? EntityPicked;

    partial void OnIsPausedChanged(bool value) => OnPropertyChanged(nameof(PauseButtonText));

    partial void OnGizmoModeChanged(ViewportGizmoMode value)
    {
        OnPropertyChanged(nameof(IsSelectMode));
        OnPropertyChanged(nameof(IsTranslateMode));
        OnPropertyChanged(nameof(IsRotateMode));
        OnPropertyChanged(nameof(IsScaleMode));
    }

    public void SetSelectedEntityTransform(uint? entityId, TransformDto? transform)
    {
        _selectedEntityId = entityId;
        if (entityId.HasValue && transform.HasValue)
        {
            SelectedTransform = transform.Value;
            HasSelectedTransform = true;
        }
        else
        {
            HasSelectedTransform = false;
        }
    }

    public void HandleCameraOrbit(float dx, float dy) => _engine?.OrbitCamera(dx, dy);
    public void HandleCameraPan(float dx, float dy) => _engine?.PanCamera(dx, dy);
    public void HandleCameraZoom(float delta) => _engine?.ZoomCamera(delta);

    public void HandleGizmoTransformChanged(TransformDto updated)
    {
        if (!_selectedEntityId.HasValue || _engine is null)
        {
            return;
        }

        SelectedTransform = updated;
        _engine.SetTransform(_selectedEntityId.Value, updated);
        GizmoTransformEdited?.Invoke(_selectedEntityId.Value, updated);
    }

    public void HandleDeleteRequested() => DeleteSelectedEntityRequested?.Invoke();

    public void HandleViewportPick(float normalizedX, float normalizedY)
    {
        if (_engine is null)
        {
            return;
        }

        var seq = Interlocked.Increment(ref _pickSequence);
        _ = PickEntityInternalAsync(normalizedX, normalizedY, seq);
    }

    private async Task PickEntityInternalAsync(float normalizedX, float normalizedY, int sequence)
    {
        try
        {
            var result = await _engine!.PickEntityAsync(normalizedX, normalizedY);
            if (Volatile.Read(ref _pickSequence) != sequence)
            {
                return;
            }

            Dispatcher.UIThread.Post(() =>
            {
                if (Volatile.Read(ref _pickSequence) == sequence)
                {
                    EntityPicked?.Invoke(result);
                }
            });
        }
        catch
        {
            // Ignore pick cancellation during shutdown.
        }
    }

    public void SetModelDragOver(bool active, string? fileName)
    {
        IsModelDragOver = active;
        if (active && !string.IsNullOrWhiteSpace(fileName))
        {
            var displayName = fileName.EndsWith(".model.yaml", StringComparison.OrdinalIgnoreCase)
                ? fileName[..^".model.yaml".Length]
                : fileName;
            DragOverBannerText = $"Drop to add '{displayName}' to Scene";
        }
        else
        {
            DragOverBannerText = string.Empty;
        }
    }

    public void HandleModelAssetDropped(string manifestPath)
    {
        if (!string.IsNullOrWhiteSpace(manifestPath))
        {
            ModelAssetDropped?.Invoke(manifestPath);
        }
    }

    public void UpdateFromSource(IFrameSource source)
    {
        var metrics = source.Metrics;
        IsPaused = source.IsPaused;
        ResolutionText = metrics.Width > 0 && metrics.Height > 0
            ? $"{metrics.Width} x {metrics.Height}"
            : "0 x 0";
        StatusMessage = source.StatusMessage;
        HasError = source.State == EngineState.Faulted;
    }

    [RelayCommand]
    public void SetGizmoMode(ViewportGizmoMode mode)
    {
        GizmoMode = mode;
    }

    [RelayCommand]
    public void FocusSelected()
    {
        if (_engine is null) return;
        if (HasSelectedTransform)
        {
            var scaleMag = MathF.Max(SelectedTransform.Scale.Length(), 1.0f);
            _engine.FocusCamera(SelectedTransform.Position, Math.Clamp(scaleMag * 4.0f, 3.0f, 40.0f));
        }
        else
        {
            _engine.ResetCamera();
        }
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
}
