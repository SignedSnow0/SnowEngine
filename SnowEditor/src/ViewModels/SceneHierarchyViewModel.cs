using System.Collections.ObjectModel;
using Avalonia;
using CommunityToolkit.Mvvm.ComponentModel;
using Dock.Model.Mvvm.Controls;

namespace SnowEditor.ViewModels;

public sealed partial class SceneEntityItem : ObservableObject
{
    [ObservableProperty]
    private bool _isEntityVisible = true;

    public SceneEntityItem(
        string name,
        string entityType,
        int depth,
        bool isRoot = false,
        string? badgeText = null)
    {
        Name = name;
        EntityType = entityType;
        Depth = depth;
        IsRoot = isRoot;
        BadgeText = badgeText;
        Uuid = Guid.NewGuid().ToString();
    }

    public string Name { get; }
    public string EntityType { get; }
    public string Uuid { get; }
    public int Depth { get; }
    public bool IsRoot { get; }
    public string? BadgeText { get; }
    public bool HasBadge => !string.IsNullOrEmpty(BadgeText);
    public Thickness IndentMargin => new(Depth * 14, 0, 0, 0);

    public bool IsCamera => EntityType.Contains("Camera", StringComparison.OrdinalIgnoreCase);
    public bool IsLight => EntityType.Contains("Light", StringComparison.OrdinalIgnoreCase);
    public bool IsSceneRoot => IsRoot;
    public bool IsGeneric => !IsSceneRoot && !IsCamera && !IsLight;
}

public sealed partial class SceneHierarchyViewModel : Tool
{
    private readonly List<SceneEntityItem> _allEntities;

    [ObservableProperty]
    private string _searchQuery = string.Empty;

    [ObservableProperty]
    private SceneEntityItem? _selectedEntity;

    public SceneHierarchyViewModel()
    {
        Id = "SceneHierarchy";
        Title = "Scene Outliner";
        CanClose = false;
        CanFloat = true;

        _allEntities =
        [
            new SceneEntityItem("Default Scene", "Scene", depth: 0, isRoot: true, badgeText: "Active"),
            new SceneEntityItem("Main Camera", "Camera", depth: 1),
            new SceneEntityItem("Directional Light", "DirectionalLight", depth: 1),
            new SceneEntityItem("Atmosphere", "AtmosphericLight", depth: 1)
        ];

        FilteredEntities = new ObservableCollection<SceneEntityItem>(_allEntities);
        SelectedEntity = _allEntities.Count > 1 ? _allEntities[1] : _allEntities.FirstOrDefault();
    }

    public ObservableCollection<SceneEntityItem> FilteredEntities { get; }

    partial void OnSearchQueryChanged(string value)
    {
        ApplyFilter();
    }

    private void ApplyFilter()
    {
        var query = SearchQuery.Trim();
        FilteredEntities.Clear();

        foreach (var entity in _allEntities)
        {
            if (string.IsNullOrEmpty(query) ||
                entity.Name.Contains(query, StringComparison.OrdinalIgnoreCase) ||
                entity.EntityType.Contains(query, StringComparison.OrdinalIgnoreCase))
            {
                FilteredEntities.Add(entity);
            }
        }
    }
}
