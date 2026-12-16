using System.Collections.ObjectModel;
using System.Diagnostics;
using Avalonia.Controls;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;

namespace SnowEditor.ViewModels;

public enum AssetFileKind
{
    Folder,
    ModelManifest,
    MaterialManifest,
    MaterialInstance,
    Texture,
    SourceModel,
    Shader,
    Other
}

public sealed class AssetDirectoryItem
{
    public AssetDirectoryItem(string name, string fullPath, int itemCount, int depth)
    {
        Name = name;
        FullPath = fullPath;
        ItemCount = itemCount;
        Depth = depth;
    }

    public string Name { get; }
    public string FullPath { get; }
    public int ItemCount { get; }
    public int Depth { get; }
    public string CountLabel => $"({ItemCount})";
    public Avalonia.Thickness IndentMargin => new(Depth * 10, 0, 0, 0);
}

public sealed class AssetEntryItem
{
    private static readonly HashSet<string> ShaderExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".vert", ".frag", ".comp", ".mesh", ".task", ".geom", ".glsl", ".hlsl", ".spv"
    };

    private static readonly HashSet<string> TextureExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".ktx", ".ktx2"
    };

    private static readonly HashSet<string> SourceModelExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".glb", ".gltf", ".obj", ".fbx", ".stl", ".dae", ".ply"
    };

    public AssetEntryItem(string name, string fullPath, bool isDirectory)
    {
        Name = name;
        FullPath = fullPath;
        IsDirectory = isDirectory;
        Extension = isDirectory ? string.Empty : Path.GetExtension(name);
        Kind = Classify(name, isDirectory, Extension);
    }

    public string Name { get; }
    public string FullPath { get; }
    public bool IsDirectory { get; }
    public string Extension { get; }
    public AssetFileKind Kind { get; }

    public bool IsModelManifest => Kind == AssetFileKind.ModelManifest;
    public bool IsMaterial => Kind is AssetFileKind.MaterialManifest or AssetFileKind.MaterialInstance;
    public bool IsTexture => Kind == AssetFileKind.Texture;
    public bool IsSourceModel => Kind == AssetFileKind.SourceModel;
    public bool IsShader => Kind == AssetFileKind.Shader;
    public bool IsOtherFile => !IsDirectory && !IsModelManifest && !IsMaterial && !IsTexture && !IsShader;

    private static AssetFileKind Classify(string name, bool isDirectory, string ext)
    {
        if (isDirectory) return AssetFileKind.Folder;
        if (name.EndsWith(".model.yaml", StringComparison.OrdinalIgnoreCase)) return AssetFileKind.ModelManifest;
        if (name.EndsWith(".material.yaml", StringComparison.OrdinalIgnoreCase)) return AssetFileKind.MaterialManifest;
        if (name.EndsWith(".instance.yaml", StringComparison.OrdinalIgnoreCase)) return AssetFileKind.MaterialInstance;
        if (TextureExtensions.Contains(ext)) return AssetFileKind.Texture;
        if (SourceModelExtensions.Contains(ext)) return AssetFileKind.SourceModel;
        if (ShaderExtensions.Contains(ext)) return AssetFileKind.Shader;
        return AssetFileKind.Other;
    }
}

public sealed partial class AssetsViewModel : Tool
{
    private readonly List<AssetEntryItem> _currentDirectoryEntries = [];
    private string _engineAssetsRoot = string.Empty;
    private string _projectAssetsRoot = string.Empty;

    [ObservableProperty]
    private bool _showingEngineAssets;

    [ObservableProperty]
    private bool _hasProjectAssets;

    [ObservableProperty]
    private string _assetsRootPath = string.Empty;

    [ObservableProperty]
    private string _currentDirectoryPath = string.Empty;

    [ObservableProperty]
    private string _breadcrumbText = "Assets";

    [ObservableProperty]
    private string _searchQuery = string.Empty;

    [ObservableProperty]
    private AssetDirectoryItem? _selectedFolder;

    [ObservableProperty]
    private AssetEntryItem? _selectedEntry;

    public AssetsViewModel()
        : this(string.Empty)
    {
    }

    public AssetsViewModel(string engineAssetsRoot)
    {
        Id = "Assets";
        Title = "Asset Browser";
        CanClose = false;
        CanFloat = true;

        _engineAssetsRoot = string.IsNullOrEmpty(engineAssetsRoot) && Design.IsDesignMode
            ? "SnowEngine/assets"
            : engineAssetsRoot;

        ShowingEngineAssets = true;
        AssetsRootPath = _engineAssetsRoot;
        Refresh();
    }

    public ObservableCollection<AssetDirectoryItem> Folders { get; } = [];
    public ObservableCollection<AssetEntryItem> Entries { get; } = [];

    public string ScopeToggleText => ShowingEngineAssets ? "Engine" : "Project";

    public bool CanNavigateUp =>
        !string.IsNullOrWhiteSpace(AssetsRootPath) &&
        !string.IsNullOrWhiteSpace(CurrentDirectoryPath) &&
        !string.Equals(
            Path.TrimEndingDirectorySeparator(CurrentDirectoryPath),
            Path.TrimEndingDirectorySeparator(AssetsRootPath),
            StringComparison.OrdinalIgnoreCase);

    public event Action<string>? SpawnModelRequested;
    public event Action<string>? ReimportModelRequested;
    public event Action<string>? ImportSourceModelRequested;
    public event Action<string>? InspectMaterialRequested;
    public event Action? ImportNewModelDialogRequested;

    public void SetProjectAssetsRoot(string? projectAssetsPath)
    {
        _projectAssetsRoot = projectAssetsPath ?? string.Empty;
        HasProjectAssets = !string.IsNullOrWhiteSpace(_projectAssetsRoot) && Directory.Exists(_projectAssetsRoot);

        if (HasProjectAssets)
        {
            ShowingEngineAssets = false;
            AssetsRootPath = _projectAssetsRoot;
        }
        else
        {
            ShowingEngineAssets = true;
            AssetsRootPath = _engineAssetsRoot;
        }

        CurrentDirectoryPath = AssetsRootPath;
        OnPropertyChanged(nameof(ScopeToggleText));
        Refresh();
    }

    [RelayCommand]
    private void ToggleAssetScope()
    {
        if (!HasProjectAssets)
        {
            return;
        }

        ShowingEngineAssets = !ShowingEngineAssets;
        AssetsRootPath = ShowingEngineAssets ? _engineAssetsRoot : _projectAssetsRoot;
        CurrentDirectoryPath = AssetsRootPath;
        OnPropertyChanged(nameof(ScopeToggleText));
        Refresh();
    }

    [RelayCommand]
    private void ImportModel()
    {
        ImportNewModelDialogRequested?.Invoke();
    }

    [RelayCommand]
    private void AddSelectedToScene()
    {
        if (SelectedEntry is { IsModelManifest: true })
        {
            SpawnModelRequested?.Invoke(SelectedEntry.FullPath);
        }
    }

    [RelayCommand]
    private void ReimportSelectedModel()
    {
        if (SelectedEntry is { IsModelManifest: true })
        {
            ReimportModelRequested?.Invoke(SelectedEntry.FullPath);
        }
    }

    [RelayCommand]
    private void ImportSelectedSourceModel()
    {
        if (SelectedEntry is { IsSourceModel: true })
        {
            ImportSourceModelRequested?.Invoke(SelectedEntry.FullPath);
        }
    }

    [RelayCommand]
    private void InspectSelectedMaterial()
    {
        if (SelectedEntry is { IsMaterial: true })
        {
            InspectMaterialRequested?.Invoke(SelectedEntry.FullPath);
        }
    }

    [RelayCommand]
    private void RevealSelectedInExplorer()
    {
        var target = SelectedEntry?.FullPath ?? CurrentDirectoryPath;
        if (string.IsNullOrWhiteSpace(target))
        {
            return;
        }

        try
        {
            if (OperatingSystem.IsWindows())
            {
                if (File.Exists(target))
                {
                    Process.Start("explorer.exe", $"/select,\"{target}\"");
                }
                else if (Directory.Exists(target))
                {
                    Process.Start("explorer.exe", $"\"{target}\"");
                }
            }
        }
        catch
        {
            // Ignore shell launch errors.
        }
    }

    partial void OnSearchQueryChanged(string value) => ApplyFilter();

    partial void OnSelectedFolderChanged(AssetDirectoryItem? value)
    {
        if (value is not null && !string.Equals(value.FullPath, CurrentDirectoryPath, StringComparison.OrdinalIgnoreCase))
        {
            NavigateTo(value.FullPath);
        }
    }

    [RelayCommand]
    public void Refresh()
    {
        Folders.Clear();
        _currentDirectoryEntries.Clear();
        Entries.Clear();

        if (Design.IsDesignMode || string.IsNullOrWhiteSpace(AssetsRootPath) || !Directory.Exists(AssetsRootPath))
        {
            PopulateFallbackPreview();
            return;
        }

        string rootFull = Path.GetFullPath(AssetsRootPath);
        BuildFolderTree(rootFull, depth: 0);

        string targetDir = !string.IsNullOrWhiteSpace(CurrentDirectoryPath) &&
                           Directory.Exists(CurrentDirectoryPath) &&
                           Path.GetFullPath(CurrentDirectoryPath).StartsWith(rootFull, StringComparison.OrdinalIgnoreCase)
            ? CurrentDirectoryPath
            : rootFull;

        NavigateTo(targetDir);
    }

    [RelayCommand]
    private void NavigateUp()
    {
        if (!CanNavigateUp)
        {
            return;
        }

        var parent = Directory.GetParent(CurrentDirectoryPath);
        if (parent is not null)
        {
            NavigateTo(parent.FullName);
        }
    }

    public void OpenEntry(AssetEntryItem? entry)
    {
        if (entry is null)
        {
            return;
        }

        if (entry.IsDirectory)
        {
            if (Directory.Exists(entry.FullPath))
            {
                NavigateTo(entry.FullPath);
            }

            return;
        }

        if (entry.IsModelManifest)
        {
            SpawnModelRequested?.Invoke(entry.FullPath);
        }
        else if (entry.IsMaterial)
        {
            InspectMaterialRequested?.Invoke(entry.FullPath);
        }
    }

    private void NavigateTo(string directoryPath)
    {
        CurrentDirectoryPath = directoryPath;
        OnPropertyChanged(nameof(CanNavigateUp));
        UpdateBreadcrumb(directoryPath);

        _currentDirectoryEntries.Clear();

        try
        {
            foreach (var dir in Directory.GetDirectories(directoryPath).OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase))
            {
                _currentDirectoryEntries.Add(new AssetEntryItem(Path.GetFileName(dir), dir, isDirectory: true));
            }

            foreach (var file in Directory.GetFiles(directoryPath).OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase))
            {
                _currentDirectoryEntries.Add(new AssetEntryItem(Path.GetFileName(file), file, isDirectory: false));
            }
        }
        catch
        {
            // Keep UI responsive if a directory cannot be enumerated.
        }

        SelectedFolder = Folders.FirstOrDefault(f =>
            string.Equals(f.FullPath, directoryPath, StringComparison.OrdinalIgnoreCase));

        ApplyFilter();
    }

    private void BuildFolderTree(string path, int depth)
    {
        int count = 0;
        string[] subdirs = [];

        try
        {
            subdirs = Directory.GetDirectories(path)
                .OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase)
                .ToArray();
            count = subdirs.Length + Directory.GetFiles(path).Length;
        }
        catch
        {
            // Ignore unreadable subdirectories.
        }

        string displayName = depth == 0 ? (ShowingEngineAssets ? "engine/assets" : "Assets") : Path.GetFileName(path);
        Folders.Add(new AssetDirectoryItem(displayName, path, count, depth));

        if (depth >= 4)
        {
            return;
        }

        foreach (var sub in subdirs)
        {
            BuildFolderTree(sub, depth + 1);
        }
    }

    private void UpdateBreadcrumb(string directoryPath)
    {
        var rootLabel = ShowingEngineAssets ? "engine/assets" : "Assets";
        if (string.IsNullOrWhiteSpace(AssetsRootPath))
        {
            BreadcrumbText = rootLabel;
            return;
        }

        string rootFull = Path.GetFullPath(AssetsRootPath);
        string relative = Path.GetRelativePath(rootFull, directoryPath);
        if (relative == "." || string.IsNullOrWhiteSpace(relative))
        {
            BreadcrumbText = rootLabel;
            return;
        }

        var segments = relative.Split([Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar], StringSplitOptions.RemoveEmptyEntries);
        BreadcrumbText = rootLabel + "  >  " + string.Join("  >  ", segments);
    }

    private void ApplyFilter()
    {
        var query = SearchQuery.Trim();
        Entries.Clear();

        foreach (var entry in _currentDirectoryEntries)
        {
            if (string.IsNullOrEmpty(query) ||
                entry.Name.Contains(query, StringComparison.OrdinalIgnoreCase))
            {
                Entries.Add(entry);
            }
        }
    }

    private void PopulateFallbackPreview()
    {
        BreadcrumbText = string.IsNullOrWhiteSpace(AssetsRootPath) ? "Assets" : AssetsRootPath;
        Folders.Add(new AssetDirectoryItem("Assets", "Assets", 0, 0));
        ApplyFilter();
    }
}
