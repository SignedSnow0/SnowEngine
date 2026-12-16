using System.ComponentModel;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Media;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Controls;
using Dock.Model.Core;
using SnowEditor.Docking;
using SnowEditor.Engine;

namespace SnowEditor.ViewModels;

public sealed partial class MainWindowViewModel : ObservableObject, IDisposable
{
    private static readonly IBrush RunningDotBrush = new SolidColorBrush(Color.Parse("#22C55E"));
    private static readonly IBrush PausedDotBrush = new SolidColorBrush(Color.Parse("#EAB308"));
    private static readonly IBrush FaultedDotBrush = new SolidColorBrush(Color.Parse("#EF4444"));
    private static readonly IBrush IdleDotBrush = new SolidColorBrush(Color.Parse("#60A5FA"));

    private readonly EngineHost? _engineHost;
    private readonly EditorDockFactory _dockFactory;
    private bool _disposed;

    [ObservableProperty]
    private IRootDock? _layout;

    [ObservableProperty]
    private string _engineStatusText = "Ready";

    [ObservableProperty]
    private string _connectionBadgeText = "Connected";

    [ObservableProperty]
    private IBrush _connectionDotBrush = RunningDotBrush;

    [ObservableProperty]
    private string _resolutionText = "0 x 0";

    [ObservableProperty]
    private string _fpsText = "-- FPS";

    [ObservableProperty]
    private string _backendText = "Vulkan";

    [ObservableProperty]
    private string _selectedEntityText = "None";

    [ObservableProperty]
    private bool _isPaused;

    public MainWindowViewModel()
    {
        string assetsRoot = string.Empty;

        if (!Design.IsDesignMode)
        {
            var paths = EditorPaths.Resolve();
            assetsRoot = paths.EngineAssetsRoot;
            _engineHost = new EngineHost(paths);
        }

        ViewportDocument = new ViewportDocumentViewModel(_engineHost);
        SceneHierarchy = new SceneHierarchyViewModel();
        Inspector = new InspectorViewModel();
        Assets = new AssetsViewModel(assetsRoot);
        Output = new OutputViewModel();

        SceneHierarchy.PropertyChanged += OnSceneHierarchyPropertyChanged;
        SyncSelectionToInspector();

        _dockFactory = new EditorDockFactory(
            ViewportDocument,
            SceneHierarchy,
            Inspector,
            Assets,
            Output);

        BuildLayout();

        if (_engineHost is not null)
        {
            _engineHost.StateChanged += OnEngineStateChanged;
            _engineHost.LogMessage += OnEngineLogMessage;
            _engineHost.Start();
        }
        else
        {
            EngineStatusText = "Design preview ready.";
            ResolutionText = "1280 x 720";
            FpsText = "60.0 FPS";
            ConnectionBadgeText = "Design";
            ConnectionDotBrush = IdleDotBrush;
            Output.AppendLine("[Editor] Design preview initialized.");
        }
    }

    public ViewportDocumentViewModel ViewportDocument { get; }
    public SceneHierarchyViewModel SceneHierarchy { get; }
    public InspectorViewModel Inspector { get; }
    public AssetsViewModel Assets { get; }
    public OutputViewModel Output { get; }

    public string PauseMenuHeader => IsPaused ? "_Resume Rendering" : "_Pause Rendering";
    public string PauseToolTip => IsPaused ? "Resume Engine Rendering" : "Pause Engine Rendering";
    public string BackendArchText => $"{BackendText} x64";

    partial void OnIsPausedChanged(bool value)
    {
        OnPropertyChanged(nameof(PauseMenuHeader));
        OnPropertyChanged(nameof(PauseToolTip));
    }

    partial void OnBackendTextChanged(string value)
    {
        OnPropertyChanged(nameof(BackendArchText));
    }

    private void OnSceneHierarchyPropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(SceneHierarchyViewModel.SelectedEntity))
        {
            SyncSelectionToInspector();
        }
    }

    private void SyncSelectionToInspector()
    {
        var selected = SceneHierarchy.SelectedEntity;
        if (selected is null)
        {
            SelectedEntityText = "None";
            Inspector.SetSelectedEntity(null);
            return;
        }

        SelectedEntityText = selected.Name;
        Inspector.SetSelectedEntity(selected);
    }

    private void BuildLayout()
    {
        var layout = _dockFactory.CreateLayout();
        _dockFactory.InitLayout(layout);
        Layout = layout;
    }

    private void OnEngineStateChanged()
    {
        if (_engineHost is null)
        {
            return;
        }

        Dispatcher.UIThread.Post(() =>
        {
            if (_disposed || _engineHost is null)
            {
                return;
            }

            var metrics = _engineHost.Metrics;
            EngineStatusText = string.IsNullOrWhiteSpace(_engineHost.StatusMessage)
                ? _engineHost.State.ToString()
                : _engineHost.StatusMessage;

            ResolutionText = metrics.Width > 0 && metrics.Height > 0
                ? $"{metrics.Width} x {metrics.Height}"
                : "0 x 0";
            FpsText = metrics.Fps > 0.0
                ? $"{metrics.Fps:F1} FPS ({metrics.FrameTimeMs:F2} ms)"
                : "-- FPS";
            BackendText = string.IsNullOrWhiteSpace(metrics.BackendName) ? "Vulkan" : metrics.BackendName;
            IsPaused = _engineHost.IsPaused;

            (ConnectionBadgeText, ConnectionDotBrush) = _engineHost.State switch
            {
                EngineState.Running => ("Connected", RunningDotBrush),
                EngineState.Paused => ("Paused", PausedDotBrush),
                EngineState.Faulted => ("Faulted", FaultedDotBrush),
                EngineState.Initializing => ("Starting", IdleDotBrush),
                _ => (_engineHost.State.ToString(), IdleDotBrush)
            };

            ViewportDocument.UpdateFromSource(_engineHost);
        }, DispatcherPriority.Background);
    }

    private void OnEngineLogMessage(string line)
    {
        Dispatcher.UIThread.Post(() =>
        {
            if (!_disposed)
            {
                Output.AppendLine(line);
            }
        }, DispatcherPriority.Background);
    }

    [RelayCommand]
    private void TogglePause()
    {
        if (_engineHost is null)
        {
            IsPaused = !IsPaused;
            ViewportDocument.IsPaused = IsPaused;
            ConnectionBadgeText = IsPaused ? "Paused" : "Connected";
            ConnectionDotBrush = IsPaused ? PausedDotBrush : RunningDotBrush;
            return;
        }

        _engineHost.SetPaused(!_engineHost.IsPaused);
    }

    [RelayCommand]
    private void ToggleStatsOverlay()
    {
        ViewportDocument.ShowStatsOverlay = !ViewportDocument.ShowStatsOverlay;
    }

    [RelayCommand]
    private void ResetLayout()
    {
        BuildLayout();
    }

    [RelayCommand]
    private void RefreshAssets()
    {
        Assets.Refresh();
    }

    [RelayCommand]
    private void Exit()
    {
        if (Application.Current?.ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            desktop.Shutdown();
        }
    }

    public void Dispose()
    {
        if (_disposed)
        {
            return;
        }

        _disposed = true;
        SceneHierarchy.PropertyChanged -= OnSceneHierarchyPropertyChanged;

        if (_engineHost is not null)
        {
            _engineHost.StateChanged -= OnEngineStateChanged;
            _engineHost.LogMessage -= OnEngineLogMessage;
            _engineHost.Dispose();
        }
    }
}
