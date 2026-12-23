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
    private readonly Action<uint, bool>? _onExpandToggled;
    private bool _suppressVisibilityCallback;
    private bool _suppressExpandCallback;

    [ObservableProperty]
    private string _name;

    [ObservableProperty]
    private bool _isEntityVisible = true;

    [ObservableProperty]
    private bool _isExpanded = true;

    [ObservableProperty]
    private bool _isDropTarget;

    public SceneEntityItem(
        uint entityId,
        uint? parentId,
        string name,
        SnowEngineComponent components,
        bool isVisible,
        int depth,
        bool hasChildren = false,
        bool isExpanded = true,
        bool isRoot = false,
        string? badgeText = null,
        Action<uint, bool>? onVisibilityToggled = null,
        Action<uint, bool>? onExpandToggled = null)
    {
        EntityId = entityId;
        ParentId = parentId;
        _name = name;
        Components = components;
        _suppressVisibilityCallback = true;
        _isEntityVisible = isVisible;
        _suppressVisibilityCallback = false;
        _suppressExpandCallback = true;
        _isExpanded = isExpanded;
        _suppressExpandCallback = false;
        Depth = depth;
        HasChildren = hasChildren;
        IsRoot = isRoot;
        BadgeText = badgeText;
        _onVisibilityToggled = onVisibilityToggled;
        _onExpandToggled = onExpandToggled;
    }

    public uint EntityId { get; }
    public uint? ParentId { get; }
    public SnowEngineComponent Components { get; }
    public int Depth { get; }
    public bool HasChildren { get; }
    public bool IsRoot { get; }
    public string? BadgeText { get; }
    public bool HasBadge => !string.IsNullOrEmpty(BadgeText);
    public bool CanToggleVisibility => !IsRoot;
    public bool ShowChevronColumn => !IsRoot;
    public bool ShowExpandChevron => !IsRoot && HasChildren;
    public Thickness IndentMargin => IsRoot ? new Thickness(0) : new Thickness(4 + ((Depth - 1) * 16), 0, 0, 0);

    public string EntityType => ResolveEntityType(IsRoot, Components);
    public bool IsSceneRoot => IsRoot;
    public bool IsLight => !IsRoot && (Components.HasFlag(SnowEngineComponent.DirectionalLight) ||
                                       Components.HasFlag(SnowEngineComponent.PointLight) ||
                                       Components.HasFlag(SnowEngineComponent.SpotLight));
    public bool IsModel => !IsRoot && !IsLight && Components.HasFlag(SnowEngineComponent.Model);
    public bool IsGeneric => !IsSceneRoot && !IsLight && !IsModel;

    partial void OnIsEntityVisibleChanged(bool value)
    {
        if (!_suppressVisibilityCallback && !IsRoot)
        {
            _onVisibilityToggled?.Invoke(EntityId, value);
        }
    }

    partial void OnIsExpandedChanged(bool value)
    {
        if (!_suppressExpandCallback && !IsRoot)
        {
            _onExpandToggled?.Invoke(EntityId, value);
        }
    }

    public void SetVisibleSilently(bool visible)
    {
        _suppressVisibilityCallback = true;
        IsEntityVisible = visible;
        _suppressVisibilityCallback = false;
    }

    public void SetExpandedSilently(bool expanded)
    {
        _suppressExpandCallback = true;
        IsExpanded = expanded;
        _suppressExpandCallback = false;
    }

    private static string ResolveEntityType(bool isRoot, SnowEngineComponent flags)
    {
        if (isRoot) return "Scene";
        if (flags.HasFlag(SnowEngineComponent.DirectionalLight)) return "DirectionalLight";
        if (flags.HasFlag(SnowEngineComponent.PointLight)) return "PointLight";
        if (flags.HasFlag(SnowEngineComponent.SpotLight)) return "SpotLight";
        if (flags.HasFlag(SnowEngineComponent.Model)) return "Model";
        if (flags.HasFlag(SnowEngineComponent.Transform)) return "Entity";
        return "Empty";
    }
}

public sealed partial class SceneHierarchyViewModel : Tool
{
    private readonly EditorEngineService? _engine;
    private readonly List<SceneEntityItem> _allEntities = [];
    private readonly Dictionary<uint, EntitySnapshot> _snapshotById = [];
    private readonly HashSet<uint> _collapsedEntityIds = [];
    private SceneEntityItem? _currentDropTarget;
    private string _activeSceneName = "Default Scene";

    [ObservableProperty]
    private string _searchQuery = string.Empty;

    [ObservableProperty]
    private SceneEntityItem? _selectedEntity;

    [ObservableProperty]
    private bool _isRootDropHighlight;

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

    public bool HasSelectedEntity => SelectedEntity is { IsRoot: false };
    public bool CanUnparentSelected => SelectedEntity is { IsRoot: false, ParentId: not null };

    public Func<Task<string?>>? RequestPickModelManifestAsync { get; set; }

    partial void OnSelectedEntityChanged(SceneEntityItem? value)
    {
        OnPropertyChanged(nameof(HasSelectedEntity));
        OnPropertyChanged(nameof(CanUnparentSelected));
    }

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

    public void SelectEntityById(uint? entityId)
    {
        if (!entityId.HasValue)
        {
            SelectedEntity = null;
            return;
        }

        var targetId = entityId.Value;
        var changedExpansion = false;
        if (_snapshotById.TryGetValue(targetId, out var snap))
        {
            var cursor = snap.ParentId;
            int guard = 0;
            while (cursor.HasValue && guard++ < 4096)
            {
                if (_collapsedEntityIds.Remove(cursor.Value))
                {
                    changedExpansion = true;
                    var ancestorItem = _allEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == cursor.Value);
                    ancestorItem?.SetExpandedSilently(true);
                }

                cursor = _snapshotById.TryGetValue(cursor.Value, out var parentSnap)
                    ? parentSnap.ParentId
                    : null;
            }
        }

        if (changedExpansion)
        {
            ApplyFilter();
        }

        var match = FilteredEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == targetId);
        if (match is null && !string.IsNullOrWhiteSpace(SearchQuery))
        {
            SearchQuery = string.Empty;
            match = FilteredEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == targetId);
        }

        SelectedEntity = match;
    }

    public void SetDropTarget(SceneEntityItem? targetItem, bool rootHighlight = false)
    {
        if (_currentDropTarget is not null && !ReferenceEquals(_currentDropTarget, targetItem))
        {
            _currentDropTarget.IsDropTarget = false;
        }

        _currentDropTarget = targetItem;
        if (_currentDropTarget is not null)
        {
            _currentDropTarget.IsDropTarget = true;
        }

        IsRootDropHighlight = rootHighlight;
    }

    public void ClearDropTarget()
    {
        SetDropTarget(null, false);
    }

    public bool CanReparent(uint childId, uint? newParentId)
    {
        if (!_snapshotById.TryGetValue(childId, out var childSnap))
        {
            return false;
        }

        if (childSnap.ParentId == newParentId)
        {
            return false;
        }

        if (!newParentId.HasValue)
        {
            return true;
        }

        if (newParentId.Value == childId || !_snapshotById.ContainsKey(newParentId.Value))
        {
            return false;
        }

        // Reject cycles: walk up from newParentId to ensure childId is not an ancestor.
        uint? cursor = newParentId;
        int guard = 0;
        while (cursor.HasValue && guard++ < 4096)
        {
            if (cursor.Value == childId)
            {
                return false;
            }

            cursor = _snapshotById.TryGetValue(cursor.Value, out var parentSnap)
                ? parentSnap.ParentId
                : null;
        }

        return true;
    }

    public async Task ReparentEntityAsync(uint childId, uint? newParentId)
    {
        if (_engine is null || !CanReparent(childId, newParentId))
        {
            return;
        }

        if (await _engine.SetEntityParentAsync(childId, newParentId))
        {
            if (newParentId.HasValue)
            {
                ExpandAncestors(newParentId.Value);
            }

            await RefreshFromEngineAsync(childId);
        }
    }

    public async Task CreateModelEntityAtAsync(string manifestPath, uint? parentId)
    {
        if (_engine is null || string.IsNullOrWhiteSpace(manifestPath))
        {
            return;
        }

        var id = await _engine.CreateModelEntityAsync(manifestPath, parentId: parentId);
        if (id.HasValue)
        {
            if (parentId.HasValue)
            {
                ExpandAncestors(parentId.Value);
            }

            await RefreshFromEngineAsync(id.Value);
        }
    }

    private void ExpandAncestors(uint entityId)
    {
        uint? cursor = entityId;
        int guard = 0;
        while (cursor.HasValue && guard++ < 4096)
        {
            _collapsedEntityIds.Remove(cursor.Value);
            cursor = _snapshotById.TryGetValue(cursor.Value, out var snap)
                ? snap.ParentId
                : null;
        }
    }

    private void RebuildSceneList(IReadOnlyList<EntitySnapshot> snapshots, string sceneName, uint? selectEntityId)
    {
        _activeSceneName = sceneName;
        _allEntities.Clear();
        _snapshotById.Clear();
        _currentDropTarget = null;
        IsRootDropHighlight = false;

        foreach (var snap in snapshots)
        {
            _snapshotById[snap.Id] = snap;
        }

        _collapsedEntityIds.RemoveWhere(id => !_snapshotById.ContainsKey(id));

        var root = new SceneEntityItem(
            uint.MaxValue,
            parentId: null,
            _activeSceneName,
            SnowEngineComponent.None,
            isVisible: true,
            depth: 0,
            hasChildren: snapshots.Count > 0,
            isExpanded: true,
            isRoot: true,
            badgeText: snapshots.Count > 0 ? $"{snapshots.Count}" : "Empty");
        _allEntities.Add(root);

        var childrenByParent = new Dictionary<uint, List<EntitySnapshot>>();
        var rootEntities = new List<EntitySnapshot>();

        foreach (var snap in snapshots)
        {
            if (snap.ParentId.HasValue &&
                snap.ParentId.Value != snap.Id &&
                _snapshotById.ContainsKey(snap.ParentId.Value))
            {
                if (!childrenByParent.TryGetValue(snap.ParentId.Value, out var list))
                {
                    list = [];
                    childrenByParent[snap.ParentId.Value] = list;
                }

                list.Add(snap);
            }
            else
            {
                rootEntities.Add(snap);
            }
        }

        rootEntities.Sort((a, b) => a.Id.CompareTo(b.Id));
        foreach (var childList in childrenByParent.Values)
        {
            childList.Sort((a, b) => a.Id.CompareTo(b.Id));
        }

        var visited = new HashSet<uint>();
        void Visit(EntitySnapshot snap, int depth)
        {
            if (!visited.Add(snap.Id))
            {
                return;
            }

            bool hasChildren = childrenByParent.TryGetValue(snap.Id, out var children) && children.Count > 0;
            bool isExpanded = !_collapsedEntityIds.Contains(snap.Id);

            _allEntities.Add(new SceneEntityItem(
                snap.Id,
                snap.ParentId,
                string.IsNullOrWhiteSpace(snap.Tag) ? $"Entity #{snap.Id}" : snap.Tag,
                snap.Components,
                snap.Visible,
                depth: depth,
                hasChildren: hasChildren,
                isExpanded: isExpanded,
                isRoot: false,
                badgeText: null,
                onVisibilityToggled: OnEntityVisibilityToggled,
                onExpandToggled: OnEntityExpandToggled));

            if (hasChildren && children is not null)
            {
                foreach (var child in children)
                {
                    Visit(child, depth + 1);
                }
            }
        }

        foreach (var rootSnap in rootEntities)
        {
            Visit(rootSnap, depth: 1);
        }

        // Defensive fallback in case any cycle prevented entities from being reached from a root.
        foreach (var snap in snapshots)
        {
            if (!visited.Contains(snap.Id))
            {
                Visit(snap, depth: 1);
            }
        }

        ApplyFilter();

        if (selectEntityId.HasValue)
        {
            SelectedEntity = FilteredEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == selectEntityId.Value);
        }
        else if (SelectedEntity is { IsRoot: false } prev)
        {
            SelectedEntity = FilteredEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == prev.EntityId);
        }
    }

    private void OnEntityVisibilityToggled(uint entityId, bool visible)
    {
        _engine?.SetEntityVisible(entityId, visible);
        EntityVisibilityChanged?.Invoke(entityId, visible);
    }

    private void OnEntityExpandToggled(uint entityId, bool isExpanded)
    {
        if (isExpanded)
        {
            _collapsedEntityIds.Remove(entityId);
        }
        else
        {
            _collapsedEntityIds.Add(entityId);
        }

        var previousSelectedId = SelectedEntity is { IsRoot: false } sel ? sel.EntityId : (uint?)null;
        ApplyFilter();

        if (previousSelectedId.HasValue)
        {
            SelectedEntity = FilteredEntities.FirstOrDefault(e => !e.IsRoot && e.EntityId == previousSelectedId.Value);
        }
    }

    public event Action<uint, bool>? EntityVisibilityChanged;

    partial void OnSearchQueryChanged(string value) => ApplyFilter();

    private void ApplyFilter()
    {
        var query = SearchQuery.Trim();
        FilteredEntities.Clear();

        if (string.IsNullOrEmpty(query))
        {
            foreach (var entity in _allEntities)
            {
                if (entity.IsRoot || !IsHiddenByCollapsedAncestor(entity))
                {
                    FilteredEntities.Add(entity);
                }
            }

            return;
        }

        var visibleIds = new HashSet<uint>();
        foreach (var entity in _allEntities)
        {
            if (entity.IsRoot)
            {
                continue;
            }

            if (entity.Name.Contains(query, StringComparison.OrdinalIgnoreCase) ||
                entity.EntityType.Contains(query, StringComparison.OrdinalIgnoreCase))
            {
                visibleIds.Add(entity.EntityId);

                uint? parent = entity.ParentId;
                int guard = 0;
                while (parent.HasValue && guard++ < 4096)
                {
                    visibleIds.Add(parent.Value);
                    parent = _snapshotById.TryGetValue(parent.Value, out var parentSnap)
                        ? parentSnap.ParentId
                        : null;
                }
            }
        }

        foreach (var entity in _allEntities)
        {
            if (entity.IsRoot || visibleIds.Contains(entity.EntityId))
            {
                FilteredEntities.Add(entity);
            }
        }
    }

    private bool IsHiddenByCollapsedAncestor(SceneEntityItem entity)
    {
        uint? parent = entity.ParentId;
        int guard = 0;
        while (parent.HasValue && guard++ < 4096)
        {
            if (_collapsedEntityIds.Contains(parent.Value))
            {
                return true;
            }

            parent = _snapshotById.TryGetValue(parent.Value, out var parentSnap)
                ? parentSnap.ParentId
                : null;
        }

        return false;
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
    public async Task CreateEmptyChildEntityAsync()
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var parentId = SelectedEntity.EntityId;
        var id = await _engine.CreateEntityAsync("New Entity", parentId: parentId);
        if (id.HasValue)
        {
            ExpandAncestors(parentId);
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreateDirectionalLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Directional Light", SnowEngineComponent.DirectionalLight);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreatePointLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Point Light", SnowEngineComponent.PointLight);
        if (id.HasValue)
        {
            await RefreshFromEngineAsync(id.Value);
        }
    }

    [RelayCommand]
    public async Task CreateSpotLightAsync()
    {
        if (_engine is null) return;
        var id = await _engine.CreateEntityAsync("Spot Light", SnowEngineComponent.SpotLight);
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

        await CreateModelEntityAtAsync(manifest, parentId: null);
    }

    [RelayCommand]
    public async Task CreateModelChildEntityAsync()
    {
        if (_engine is null || RequestPickModelManifestAsync is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var parentId = SelectedEntity.EntityId;
        var manifest = await RequestPickModelManifestAsync();
        if (string.IsNullOrWhiteSpace(manifest)) return;

        await CreateModelEntityAtAsync(manifest, parentId: parentId);
    }

    [RelayCommand]
    public async Task UnparentSelectedEntityAsync()
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot || !SelectedEntity.ParentId.HasValue) return;
        await ReparentEntityAsync(SelectedEntity.EntityId, null);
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
    private async Task AddComponentToSelectedAsync(SnowEngineComponent componentType)
    {
        if (_engine is null || SelectedEntity is null || SelectedEntity.IsRoot) return;
        var id = SelectedEntity.EntityId;

        if (componentType == SnowEngineComponent.Model)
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
