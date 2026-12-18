using System.Collections.ObjectModel;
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

public sealed class RecentProjectMenuItem
{
    public RecentProjectMenuItem(string name, string path, IRelayCommand<string> openCommand)
    {
        Name = name;
        Path = path;
        Header = $"{name}  ({path})";
        OpenCommand = openCommand;
    }

    public string Name { get; }
    public string Path { get; }
    public string Header { get; }
    public IRelayCommand<string> OpenCommand { get; }
}

public sealed partial class MainWindowViewModel : ObservableObject, IDisposable
{
    private static readonly IBrush RunningDotBrush = new SolidColorBrush(Color.Parse("#22C55E"));
    private static readonly IBrush PausedDotBrush = new SolidColorBrush(Color.Parse("#EAB308"));
    private static readonly IBrush FaultedDotBrush = new SolidColorBrush(Color.Parse("#EF4444"));
    private static readonly IBrush IdleDotBrush = new SolidColorBrush(Color.Parse("#60A5FA"));

    private readonly EngineHost? _engineHost;
    private readonly EditorEngineService? _engineService;
    private readonly RecentProjectsStore? _recentProjectsStore;
    private readonly EditorDockFactory _dockFactory;
    private readonly DispatcherTimer? _perfTimer;
    private readonly string? _startupProjectArg;

    private bool _startupProjectHandled;
    private bool _suppressSceneSwitch;
    private bool _disposed;

    [ObservableProperty] private IRootDock? _layout;
    [ObservableProperty] private string _windowTitle = "SnowEditor";
    [ObservableProperty] private string _projectBannerText = "Untitled";
    [ObservableProperty] private bool _hasActiveProject;
    [ObservableProperty] private bool _isProjectDirty;
    [ObservableProperty] private SceneSummary? _selectedScene;

    [ObservableProperty] private string _engineStatusText = "Ready";
    [ObservableProperty] private string _connectionBadgeText = "Connected";
    [ObservableProperty] private IBrush _connectionDotBrush = RunningDotBrush;
    [ObservableProperty] private string _resolutionText = "0 x 0";
    [ObservableProperty] private string _fpsText = "-- FPS";
    [ObservableProperty] private string _backendText = "Vulkan";
    [ObservableProperty] private string _selectedEntityText = "None";
    [ObservableProperty] private bool _isPaused;

    public MainWindowViewModel()
        : this(null)
    {
    }

    public MainWindowViewModel(string? startupProjectArg)
    {
        _startupProjectArg = startupProjectArg;
        string assetsRoot = string.Empty;

        if (!Design.IsDesignMode)
        {
            var paths = EditorPaths.Resolve();
            assetsRoot = paths.EngineAssetsRoot;
            _engineHost = new EngineHost(paths);
            _engineService = new EditorEngineService(_engineHost);
            _recentProjectsStore = new RecentProjectsStore();
        }

        ViewportDocument = new ViewportDocumentViewModel(_engineHost, _engineService);
        SceneHierarchy = new SceneHierarchyViewModel(_engineService);
        Inspector = new InspectorViewModel(_engineService);
        RenderSettings = new RenderSettingsViewModel(_engineService);
        Assets = new AssetsViewModel(assetsRoot);
        Output = new OutputViewModel();
        Performance = new PerformanceViewModel(_engineService);

        WirePanelEvents();
        RefreshRecentProjectsMenu();

        _dockFactory = new EditorDockFactory(
            ViewportDocument,
            SceneHierarchy,
            Inspector,
            RenderSettings,
            Assets,
            Output,
            Performance);

        BuildLayout();

        if (_engineHost is not null && _engineService is not null)
        {
            _engineHost.StateChanged += OnEngineStateChanged;
            _engineHost.LogMessage += OnEngineLogMessage;
            _engineService.EditorLog += OnEngineLogMessage;
            _engineService.ProjectChanged += OnProjectChanged;
            _engineService.ScenesChanged += OnScenesChanged;
            _engineService.EntitiesChanged += OnEntitiesChanged;
            _engineService.DirtyChanged += OnDirtyChanged;
            _engineService.RenderSettingsChanged += OnRenderSettingsChanged;

            _perfTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(250) };
            _perfTimer.Tick += OnPerfTimerTick;
            _perfTimer.Start();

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
    public RenderSettingsViewModel RenderSettings { get; }
    public AssetsViewModel Assets { get; }
    public OutputViewModel Output { get; }
    public PerformanceViewModel Performance { get; }

    public ObservableCollection<RecentProjectMenuItem> RecentProjects { get; } = [];
    public ObservableCollection<SceneSummary> Scenes { get; } = [];

    public bool HasRecentProjects => RecentProjects.Count > 0;
    public bool CanDeleteActiveScene => HasActiveProject && Scenes.Count > 1;
    public string PauseMenuHeader => IsPaused ? "_Resume Rendering" : "_Pause Rendering";
    public string PauseToolTip => IsPaused ? "Resume Engine Rendering" : "Pause Engine Rendering";
    public string BackendArchText => $"{BackendText} x64";

    // Dialog hooks provided by MainWindow (Avalonia StorageProvider)
    public Func<string?, Task<string?>>? RequestPickFolderAsync { get; set; }
    public Func<string, string[], string?, Task<string?>>? RequestPickFileAsync { get; set; }
    public Func<string, Task<bool?>>? RequestConfirmSaveAsync { get; set; }

    public void RequestRenderDocCapture()
    {
        if (_engineHost is null)
        {
            return;
        }

        if (!_engineHost.IsRenderDocAvailable)
        {
            Output.AppendLine("[Editor] RenderDoc is not attached. Launch SnowEditor under RenderDoc first.");
            return;
        }

        _engineHost.RequestRenderDocCapture();
        Output.AppendLine("[Editor] RenderDoc capture requested for the next frame.");
    }

    partial void OnIsPausedChanged(bool value)
    {
        OnPropertyChanged(nameof(PauseMenuHeader));
        OnPropertyChanged(nameof(PauseToolTip));
    }

    partial void OnBackendTextChanged(string value) => OnPropertyChanged(nameof(BackendArchText));

    partial void OnSelectedSceneChanged(SceneSummary? value)
    {
        if (_suppressSceneSwitch || value is null || _engineService is null || value.IsActive)
        {
            return;
        }

        _ = SwitchSceneAsync(value.Index);
    }

    private void WirePanelEvents()
    {
        SceneHierarchy.PropertyChanged += OnSceneHierarchyPropertyChanged;
        SceneHierarchy.EntityVisibilityChanged += (id, vis) => Inspector.ApplyVisibilityFromOutliner(id, vis);
        SceneHierarchy.RequestPickModelManifestAsync = PickModelManifestAsync;

        Inspector.RequestPickModelManifestAsync = PickModelManifestAsync;
        Inspector.RequestPickMaterialManifestAsync = PickMaterialManifestAsync;
        Inspector.RequestPickTextureFileAsync = PickTextureFileAsync;
        Inspector.EntityNameChanged += (id, name) =>
        {
            SceneHierarchy.UpdateEntityNameInList(id, name);
            SelectedEntityText = name;
        };
        Inspector.EntityVisibilityChanged += (id, vis) => SceneHierarchy.UpdateEntityVisibilityInList(id, vis);
        Inspector.EntityTransformChanged += (id, tf) => ViewportDocument.SetSelectedEntityTransform(id, tf);
        Inspector.EntityDeletedRequested += async id =>
        {
            if (_engineService is null) return;
            SceneHierarchy.SelectedEntity = null;
            await _engineService.DestroyEntityAsync(id);
            await SceneHierarchy.RefreshFromEngineAsync();
        };
        Inspector.AssetsMayHaveChanged += () => Assets.Refresh();

        ViewportDocument.GizmoTransformEdited += (id, tf) => Inspector.ApplyTransformFromGizmo(id, tf);
        ViewportDocument.DeleteSelectedEntityRequested += () => _ = SceneHierarchy.DeleteSelectedEntityAsync();

        Assets.SpawnModelRequested += path => _ = SpawnModelFromAssetsAsync(path);
        Assets.ReimportModelRequested += path => _ = ReimportModelAsync(path);
        Assets.ImportSourceModelRequested += path => _ = ImportModelPathAsync(path);
        Assets.InspectMaterialRequested += path => _ = InspectMaterialAssetAsync(path);
        Assets.ImportNewModelDialogRequested += () => _ = ImportModelDialogAsync();
    }

    private void OnSceneHierarchyPropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(SceneHierarchyViewModel.SelectedEntity))
        {
            _ = SyncSelectionToInspectorAsync();
        }
    }

    private async Task SyncSelectionToInspectorAsync()
    {
        var selected = SceneHierarchy.SelectedEntity;
        if (selected is null || selected.IsRoot)
        {
            SelectedEntityText = "None";
            ViewportDocument.SetSelectedEntityTransform(null, null);
            await Inspector.SetSelectedEntityAsync(null);
            return;
        }

        SelectedEntityText = selected.Name;
        await Inspector.SetSelectedEntityAsync(selected.EntityId);
        if (SceneHierarchy.SelectedEntity == selected)
        {
            ViewportDocument.SetSelectedEntityTransform(selected.EntityId, Inspector.GetCurrentTransform());
        }
    }

    private void BuildLayout()
    {
        var layout = _dockFactory.CreateLayout();
        _dockFactory.InitLayout(layout);
        Layout = layout;
    }

    private int _perfPollInFlight;

    private async void OnPerfTimerTick(object? sender, EventArgs e)
    {
        if (_disposed) return;
        if (Interlocked.CompareExchange(ref _perfPollInFlight, 1, 0) != 0) return;
        try
        {
            await Performance.PollAsync();
        }
        finally
        {
            Interlocked.Exchange(ref _perfPollInFlight, 0);
        }
    }

    private void OnEngineStateChanged()
    {
        if (_engineHost is null) return;

        Dispatcher.UIThread.Post(() =>
        {
            if (_disposed || _engineHost is null) return;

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

            if (!_startupProjectHandled && _engineHost.State == EngineState.Running)
            {
                _startupProjectHandled = true;
                _ = HandleStartupProjectLoadAsync();
            }
        }, DispatcherPriority.Background);
    }

    private async Task HandleStartupProjectLoadAsync()
    {
        if (_engineService is null) return;

        string? pathToOpen = null;
        if (!string.IsNullOrWhiteSpace(_startupProjectArg) &&
            RecentProjectsStore.IsValidProjectDirectory(_startupProjectArg))
        {
            pathToOpen = _startupProjectArg;
        }
        else if (_recentProjectsStore?.LastOpenedProjectPath is { } lastPath)
        {
            pathToOpen = lastPath;
        }

        if (!string.IsNullOrWhiteSpace(pathToOpen))
        {
            await OpenProjectPathAsync(pathToOpen);
        }
        else
        {
            await RefreshAllPanelsAsync();
        }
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

    private void OnProjectChanged(ProjectSummary project)
    {
        Dispatcher.UIThread.Post(() =>
        {
            if (_disposed) return;
            HasActiveProject = project.HasProject;
            UpdateTitleAndBanner(project.Name, IsProjectDirty);
            Assets.SetProjectAssetsRoot(project.HasProject ? project.AssetsPath : null);
            OnPropertyChanged(nameof(CanDeleteActiveScene));
        });
    }

    private void OnDirtyChanged(bool dirty)
    {
        Dispatcher.UIThread.Post(() =>
        {
            if (_disposed) return;
            IsProjectDirty = dirty;
            var name = _engineService?.CurrentProject.Name ?? "Untitled";
            UpdateTitleAndBanner(name, dirty);
        });
    }

    private void OnScenesChanged() =>
        Dispatcher.UIThread.Post(() => { if (!_disposed) _ = RefreshScenesListAsync(); });

    private void OnEntitiesChanged() =>
        Dispatcher.UIThread.Post(() => { if (!_disposed) _ = SceneHierarchy.RefreshFromEngineAsync(); });

    private void OnRenderSettingsChanged() =>
        Dispatcher.UIThread.Post(() => { if (!_disposed) _ = RenderSettings.RefreshFromEngineAsync(); });

    private void UpdateTitleAndBanner(string projectName, bool dirty)
    {
        var suffix = dirty ? "*" : string.Empty;
        ProjectBannerText = $"{projectName}{suffix}";
        WindowTitle = HasActiveProject ? $"SnowEditor — {projectName}{suffix}" : "SnowEditor";
    }

    private async Task RefreshAllPanelsAsync()
    {
        await RefreshScenesListAsync();
        await SceneHierarchy.RefreshFromEngineAsync();
        await RenderSettings.RefreshFromEngineAsync();
        await SyncSelectionToInspectorAsync();
    }

    private async Task RefreshScenesListAsync()
    {
        if (_engineService is null) return;
        var scenes = await _engineService.GetScenesAsync();
        _suppressSceneSwitch = true;
        try
        {
            Scenes.Clear();
            foreach (var s in scenes)
            {
                Scenes.Add(s);
            }

            SelectedScene = Scenes.FirstOrDefault(s => s.IsActive);
            OnPropertyChanged(nameof(CanDeleteActiveScene));
        }
        finally
        {
            _suppressSceneSwitch = false;
        }
    }

    private void RefreshRecentProjectsMenu()
    {
        RecentProjects.Clear();
        if (_recentProjectsStore is null) return;

        foreach (var entry in _recentProjectsStore.GetRecentAndDiscoveredProjects())
        {
            RecentProjects.Add(new RecentProjectMenuItem(entry.Name, entry.Path, OpenRecentProjectCommand));
        }

        OnPropertyChanged(nameof(HasRecentProjects));
    }

    /* ── Project Management Commands ────────────────────────────────────── */

    public async Task<bool> ConfirmSaveIfDirtyAsync()
    {
        if (!IsProjectDirty || !HasActiveProject || _engineService is null)
        {
            return true;
        }

        if (RequestConfirmSaveAsync is null)
        {
            return true;
        }

        var choice = await RequestConfirmSaveAsync(_engineService.CurrentProject.Name);
        if (choice is null)
        {
            return false; // Cancelled
        }

        if (choice.Value)
        {
            return await _engineService.SaveProjectAsync();
        }

        return true; // Discard changes
    }

    [RelayCommand]
    private async Task NewProjectAsync()
    {
        if (_engineService is null || RequestPickFolderAsync is null) return;
        if (!await ConfirmSaveIfDirtyAsync()) return;

        var defaultDir = GetDefaultProjectsDirectory();
        var folder = await RequestPickFolderAsync(defaultDir);
        if (string.IsNullOrWhiteSpace(folder)) return;

        var name = Path.GetFileName(Path.TrimEndingDirectorySeparator(folder));
        if (await _engineService.CreateProjectAsync(folder, name))
        {
            _recentProjectsStore?.RecordOpenedProject(_engineService.CurrentProject.Name, _engineService.CurrentProject.RootPath);
            RefreshRecentProjectsMenu();
            await RefreshAllPanelsAsync();
        }
    }

    [RelayCommand]
    private async Task OpenProjectAsync()
    {
        if (_engineService is null || RequestPickFolderAsync is null) return;
        if (!await ConfirmSaveIfDirtyAsync()) return;

        var defaultDir = GetDefaultProjectsDirectory();
        var folder = await RequestPickFolderAsync(defaultDir);
        if (string.IsNullOrWhiteSpace(folder)) return;

        await OpenProjectPathAsync(folder);
    }

    [RelayCommand]
    private async Task OpenRecentProjectAsync(string? path)
    {
        if (string.IsNullOrWhiteSpace(path)) return;
        if (!await ConfirmSaveIfDirtyAsync()) return;
        await OpenProjectPathAsync(path);
    }

    private async Task OpenProjectPathAsync(string folderPath)
    {
        if (_engineService is null) return;

        if (await _engineService.LoadProjectAsync(folderPath))
        {
            _recentProjectsStore?.RecordOpenedProject(_engineService.CurrentProject.Name, _engineService.CurrentProject.RootPath);
            RefreshRecentProjectsMenu();
            await RefreshAllPanelsAsync();
        }
    }

    [RelayCommand]
    private async Task SaveProjectAsync()
    {
        if (_engineService is null || !HasActiveProject) return;
        await _engineService.SaveProjectAsync();
    }

    [RelayCommand]
    private async Task CloseProjectAsync()
    {
        if (_engineService is null || !HasActiveProject) return;
        if (!await ConfirmSaveIfDirtyAsync()) return;

        if (await _engineService.CloseProjectAsync())
        {
            _recentProjectsStore?.ClearLastOpenedProject();
            await RefreshAllPanelsAsync();
        }
    }

    /* ── Scene Commands ─────────────────────────────────────────────────── */

    [RelayCommand]
    private async Task NewSceneAsync()
    {
        if (_engineService is null || !HasActiveProject) return;
        var nextNum = Scenes.Count + 1;
        await _engineService.CreateSceneAsync($"Scene {nextNum}", activate: true);
        await RefreshAllPanelsAsync();
    }

    [RelayCommand]
    private async Task DeleteActiveSceneAsync()
    {
        if (_engineService is null || !CanDeleteActiveScene || SelectedScene is null) return;
        await _engineService.DeleteSceneAsync(SelectedScene.Index);
        await RefreshAllPanelsAsync();
    }

    private async Task SwitchSceneAsync(uint sceneIndex)
    {
        if (_engineService is null) return;
        if (await _engineService.SetActiveSceneAsync(sceneIndex))
        {
            await RefreshAllPanelsAsync();
        }
    }

    /* ── Asset Import & Spawn Helpers ───────────────────────────────────── */

    [RelayCommand]
    private async Task ImportModelDialogAsync()
    {
        if (_engineService is null || !HasActiveProject || RequestPickFileAsync is null) return;
        var file = await RequestPickFileAsync(
            "Import 3D Model into Project",
            ["*.glb", "*.gltf", "*.obj", "*.fbx", "*.stl", "*.dae", "*.ply"],
            null);
        if (string.IsNullOrWhiteSpace(file)) return;

        await ImportModelPathAsync(file);
    }

    private async Task ImportModelPathAsync(string sourcePath)
    {
        if (_engineService is null || !HasActiveProject) return;
        var manifest = await _engineService.ImportModelAsync(sourcePath);
        if (!string.IsNullOrWhiteSpace(manifest))
        {
            Assets.Refresh();
        }
    }

    private async Task ReimportModelAsync(string manifestPath)
    {
        if (_engineService is null) return;
        if (await _engineService.ReimportModelAsync(manifestPath))
        {
            Assets.Refresh();
            await Inspector.ReloadSelectedEntityAsync();
        }
    }

    private async Task SpawnModelFromAssetsAsync(string manifestPath)
    {
        if (_engineService is null) return;
        var id = await _engineService.CreateModelEntityAsync(manifestPath);
        if (id.HasValue)
        {
            await SceneHierarchy.RefreshFromEngineAsync(id.Value);
        }
    }

    private async Task InspectMaterialAssetAsync(string manifestPath)
    {
        await Inspector.InspectMaterialAssetAsync(manifestPath);
    }

    private Task<string?> PickModelManifestAsync()
    {
        if (RequestPickFileAsync is null) return Task.FromResult<string?>(null);
        var startDir = HasActiveProject ? _engineService?.CurrentProject.AssetsPath : null;
        return RequestPickFileAsync("Select Model Manifest (.model.yaml)", ["*.model.yaml"], startDir);
    }

    private Task<string?> PickMaterialManifestAsync()
    {
        if (RequestPickFileAsync is null) return Task.FromResult<string?>(null);
        var startDir = HasActiveProject ? _engineService?.CurrentProject.AssetsPath : null;
        return RequestPickFileAsync("Select Material Manifest", ["*.material.yaml", "*.instance.yaml"], startDir);
    }

    private Task<string?> PickTextureFileAsync()
    {
        if (RequestPickFileAsync is null) return Task.FromResult<string?>(null);
        var startDir = HasActiveProject ? _engineService?.CurrentProject.AssetsPath : null;
        return RequestPickFileAsync("Select Texture Image", ["*.png", "*.jpg", "*.jpeg", "*.tga", "*.bmp", "*.hdr"], startDir);
    }

    private static string? GetDefaultProjectsDirectory()
    {
        var docs = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        if (string.IsNullOrWhiteSpace(docs)) return null;
        var snowDir = Path.Combine(docs, "SnowProjects");
        return Directory.Exists(snowDir) ? snowDir : docs;
    }

    /* ── General Editor Commands ────────────────────────────────────────── */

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
    private void ToggleStatsOverlay() => ViewportDocument.ShowStatsOverlay = !ViewportDocument.ShowStatsOverlay;

    [RelayCommand]
    private void ToggleViewportGrid() => ViewportDocument.ShowGrid = !ViewportDocument.ShowGrid;

    [RelayCommand]
    private void ResetLayout() => BuildLayout();

    [RelayCommand]
    private void RefreshAssets() => Assets.Refresh();

    [RelayCommand]
    private void Exit()
    {
        if (Application.Current?.ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            desktop.MainWindow?.Close();
        }
    }

    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;

        _perfTimer?.Stop();
        SceneHierarchy.PropertyChanged -= OnSceneHierarchyPropertyChanged;

        if (_engineService is not null)
        {
            _engineService.EditorLog -= OnEngineLogMessage;
            _engineService.ProjectChanged -= OnProjectChanged;
            _engineService.ScenesChanged -= OnScenesChanged;
            _engineService.EntitiesChanged -= OnEntitiesChanged;
            _engineService.DirtyChanged -= OnDirtyChanged;
            _engineService.RenderSettingsChanged -= OnRenderSettingsChanged;
        }

        if (_engineHost is not null)
        {
            _engineHost.StateChanged -= OnEngineStateChanged;
            _engineHost.LogMessage -= OnEngineLogMessage;
            _engineHost.Dispose();
        }
    }
}
