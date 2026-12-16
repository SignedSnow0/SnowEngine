using System.Collections.ObjectModel;
using Avalonia;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;
using SnowEditor.Engine;
using SnowEditor.Engine.Interop;

namespace SnowEditor.ViewModels;

public sealed partial class SceneEntityItem : ObservableObject
{
    private readonly Action<uint, bool>? _onVisibilityToggled;
    private bool _suppressVisibilityCallback;

    [ObservableProperty]
    private string _name;

    [ObservableProperty]
    private bool _isEntityVisible = true;

    public SceneEntityItem(
        uint entityId,
        string name,
        SnowEngineComponentFlags components,
        bool isVisible,
        int depth,
        bool isRoot = false,
        string? badgeText = null,
        Action<uint, bool>? onVisibilityToggled = null)
    {
        EntityId = entityId;
        _name = name;
        Components = components;
        _suppressVisibilityCallback = true;
        _isEntityVisible = isVisible;
        _suppressVisibilityCallback = false;
        Depth = depth;
        IsRoot = isRoot;
        BadgeText = badgeText;
        _onVisibilityToggled = onVisibilityToggled;
    }

    public uint EntityId { get; }
    public SnowEngineComponentFlags Components { get; }
    public int Depth { get; }
    public bool IsRoot { get; }
    public string? BadgeText { get; }
    public bool HasBadge => !string.IsNullOrEmpty(BadgeText);
    public bool CanToggleVisibility => !IsRoot;
    public Thickness IndentMargin => new(Depth * 14, 0, 0, 0);

    public string EntityType => ResolveEntityType(IsRoot, Components);
    public bool IsSceneRoot => IsRoot;
    public bool IsLight => !IsRoot && (Components.HasFlag(SnowEngineComponentFlags.DirectionalLight) ||
                                       Components.HasFlag(SnowEngineComponentFlags.PointLight) ||
                                       Components.HasFlag(SnowEngineComponentFlags.SpotLight));
    public bool IsModel => !IsRoot && !IsLight && Components.HasFlag(SnowEngineComponentFlags.Model);
    public bool IsGeneric => !IsSceneRoot && !IsLight && !IsModel;

    partial void OnIsEntityVisibleChanged(bool value)
    {
        if (!_suppressVisibilityCallback && !IsRoot)
        {
            _onVisibilityToggled?.Invoke(EntityId, value);
        }
    }

    public void SetVisibleSilently(bool visible)
    {
        _suppressVisibilityCallback = true;
        IsEntityVisible = visible;
        _suppressVisibilityCallback = false;
    }

    private static string ResolveEntityType(bool isRoot, SnowEngineComponentFlags flags)
    {
        if (isRoot) return "Scene";
        if (flags.HasFlag(SnowEngineComponentFlags.DirectionalLight)) return "DirectionalLight";
        if (flags.HasFlag(SnowEngineComponentFlags.PointLight)) return "PointLight";
        if (flags.HasFlag(SnowEngineComponentFlags.SpotLight)) return "SpotLight";
        if (flags.HasFlag(SnowEngineComponentFlags.Model)) return "Model";
        if (flags.HasFlag(SnowEngineComponentFlags.Transform)) return "Entity";
        return "Empty";
    }
}

public sealed partial class SceneHierarchyViewModel : Tool
{
    private readonly EditorEngineService? _engine;
    private readonly List<SceneEntityItem> _allEntities = [];
    private string _activeSceneName = "Default Scene";

    [ObservableProperty]
    private string _searchQuery = string.Empty;

    [ObservableProperty]
    private SceneEntityItem? _selectedEntity;

    public SceneHierarchyViewModel()
        : this(null)
    {
    }

    internal SceneHierarchyViewModel(EditorEngineService? engine)
    {
        _engine = engine;
        Id = "SceneHierarchy";
        Title = "Scene Outliner";
        CanClose = false;
        CanFloat = true;

        FilteredEntities = [];
        RebuildSceneList([], "Default Scene", null);
    }

    public ObservableCollection<SceneEntityItem> FilteredEntities { get; }

    public Func<Task<string?>>? RequestPickModelManifestAsync { get; set; }

    public async Task RefreshFromEngineAsync(uint? preferredEntityId = null)
    {
        if (_engine is null)
        {
            return;
        }

        try
        {
            var scenes = await _engine.GetScenesAsync();
            var activeScene = scenes.FirstOrDefault(s => s.IsActive);
            var sceneName = activeScene?.Name ?? "Default Scene";
            var entities = await _engine.GetEntitiesAsync();

            var targetId = preferredEntityId ?? (SelectedEntity is { IsRoot: false } s ? s.EntityId : null);
            RebuildSceneList(entities, sceneName, targetId);
        }
        catch
        {
            // Ignore during shutdown.
        }
    }

    public void UpdateEntityNameInList(uint entityId, string newName)
    {
        var item = _allEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == entityId);
        if (item is not null)
        {
            item.Name = newName;
        }
    }

    public void UpdateEntityVisibilityInList(uint entityId, bool visible)
    {
        var item = _allEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == entityId);
        item?.SetVisibleSilently(visible);
    }

    private void RebuildSceneList(IReadOnlyList<EntitySnapshot> snapshots, string sceneName, uint? selectEntityId)
    {
        _activeSceneName = sceneName;
        _allEntities.Clear();

        var root = new SceneEntityItem(
            uint.MaxValue,
            _activeSceneName,
            SnowEngineComponentFlags.None,
            isVisible: true,
            depth: 0,
            isRoot: true,
            badgeText: snapshots.Count > 0 ? $"{snapshots.Count}" : "Empty");
        _allEntities.Add(root);

        foreach (var snap in snapshots)
        {
            _allEntities.Add(new SceneEntityItem(
                snap.Id,
                string.IsNullOrWhiteSpace(snap.Tag) ? $"Entity #{snap.Id}" : snap.Tag,
                snap.Components,
                snap.Visible,
                depth: 1,
                isRoot: false,
                badgeText: null,
                onVisibilityToggled: OnEntityVisibilityToggled));
        }

        ApplyFilter();

        if (selectEntityId.HasValue)
        {
            SelectedEntity = _allEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == selectEntityId.Value);
        }
        else if (SelectedEntity is { IsRoot: false } prev)
        {
            SelectedEntity = _allEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == prev.EntityId);
        }
    }

    private void OnEntityVisibilityToggled(uint entityId, bool visible)
    {
        _engine?.SetEntityVisible(entityId, visible);
        EntityVisibilityChanged?.Invoke(entityId, visible);
    }

    public event Action<uint, bool>? EntityVisibilityChanged;

    partial void OnSearchQueryChanged(string value) => ApplyFilter();

    private void ApplyFilter()
    {
        var query = SearchQuery.Trim();
        FilteredEntities.Clear();

        foreach (var entity in _allEntities)
        {
            if (entity.IsRoot ||
                string.IsNullOrEmpty(query) ||
                entity.Name.Contains(query, StringComparison.OrdinalIgnoreCase) ||
                entity.EntityType.Contains(query, StringComparison.OrdinalIgnoreCase))
            {
                FilteredEntities.Add(entity);
            }
        }
    }

    [RelayCommand]
    public async Task CreateEmptyEntityAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("New Entity");
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreateDirectionalLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Directional Light", SnowEngineComponentType.DirectionalLight);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreatePointLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Point Light", SnowEngineComponentType.PointLight);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreateSpotLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Spot Light", SnowEngineComponentType.SpotLight);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreateModelEntityAsync()
    {
        if (_engine is null || RequestPickModelManifestAsync is null) return;
        var manifest = await RequestPickModelManifestAsync();
        if (string.IsNullOrWhiteSpace(manifest)) return;

        var id = await _engine.CreateModelEntityAsync(manifest);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task DuplicateSelectedEntityAsync()
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var newId = await _engine.DuplicateEntityAsync(SelectedEntity.EntityId);
        if (newId.HasValue)
        {
            await RefreshFromEngineAsync(newId.Value);
        }
    }

    [RelayCommand]
    public async Task DeleteSelectedEntityAsync()
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var targetId = SelectedEntity.EntityId;
        SelectedEntity = null;
        await _engine.DestroyEntityAsync(targetId);
        await RefreshFromEngineAsync();
    }

    [RelayCommand]
    private async Task AddComponentToSelectedAsync(SnowEngineComponentType componentType)
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var id = SelectedEntity.EntityId;

        if (componentType == SnowEngineComponentType.Model)
        {
            if (RequestPickModelManifestAsync is null) return;
            var manifest = await RequestPickModelManifestAsync();
            if (string.IsNullOrWhiteSpace(manifest)) return;
            await _engine.SetEntityModelAsync(id, manifest);
        }
        else
        {
            await _engine.AddComponentAsync(id, componentType);
        }

        await RefreshFromEngineAsync(id);
    }
}
