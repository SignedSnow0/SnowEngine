using System.Collections.ObjectModel;
using Avalonia.Controls;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;

namespace SnowEditor.ViewModels;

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

    public AssetEntryItem(string name, string fullPath, bool isDirectory)
    {
        Name = name;
        FullPath = fullPath;
        IsDirectory = isDirectory;
        Extension = isDirectory ? string.Empty : Path.GetExtension(name);
    }

    public string Name { get; }
    public string FullPath { get; }
    public bool IsDirectory { get; }
    public string Extension { get; }
    public bool IsShader => !IsDirectory && ShaderExtensions.Contains(Extension);
    public bool IsOtherFile => !IsDirectory && !IsShader;
}

public sealed partial class AssetsViewModel : Tool
{
    private readonly List<AssetEntryItem> _currentDirectoryEntries = [];

    [ObservableProperty]
    private string _assetsRootPath = string.Empty;

    [ObservableProperty]
    private string _currentDirectoryPath = string.Empty;

    [ObservableProperty]
    private string _breadcrumbText = "assets";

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

    public AssetsViewModel(string assetsRootPath)
    {
        Id = "Assets";
        Title = "Asset Browser";
        CanClose = false;
        CanFloat = true;

        AssetsRootPath = string.IsNullOrEmpty(assetsRootPath) && Design.IsDesignMode
            ? "SnowEngine/assets"
            : assetsRootPath;

        Refresh();
    }

    public ObservableCollection<AssetDirectoryItem> Folders { get; } = [];
    public ObservableCollection<AssetEntryItem> Entries { get; } = [];

    public bool CanNavigateUp =>
        !string.IsNullOrWhiteSpace(AssetsRootPath) &&
        !string.IsNullOrWhiteSpace(CurrentDirectoryPath) &&
        !string.Equals(
            Path.TrimEndingDirectorySeparator(CurrentDirectoryPath),
            Path.TrimEndingDirectorySeparator(AssetsRootPath),
            StringComparison.OrdinalIgnoreCase);

    partial void OnSearchQueryChanged(string value)
    {
        ApplyFilter();
    }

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

        string targetDir = !string.IsNullOrWhiteSpace(CurrentDirectoryPath) && Directory.Exists(CurrentDirectoryPath)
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
        if (entry is null || !entry.IsDirectory)
        {
            return;
        }

        if (Directory.Exists(entry.FullPath))
        {
            NavigateTo(entry.FullPath);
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

        string displayName = depth == 0 ? "assets" : Path.GetFileName(path);
        Folders.Add(new AssetDirectoryItem(displayName, path, count, depth));

        if (depth >= 3)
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
        if (string.IsNullOrWhiteSpace(AssetsRootPath))
        {
            BreadcrumbText = "assets";
            return;
        }

        string rootFull = Path.GetFullPath(AssetsRootPath);
        string relative = Path.GetRelativePath(rootFull, directoryPath);
        if (relative == "." || string.IsNullOrWhiteSpace(relative))
        {
            BreadcrumbText = "assets";
            return;
        }

        var segments = relative.Split([Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar], StringSplitOptions.RemoveEmptyEntries);
        BreadcrumbText = "assets  >  " + string.Join("  >  ", segments);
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
        BreadcrumbText = string.IsNullOrWhiteSpace(AssetsRootPath) ? "assets" : AssetsRootPath;
        Folders.Add(new AssetDirectoryItem("assets", "assets", 1, 0));
        Folders.Add(new AssetDirectoryItem("shaders", "assets/shaders", 4, 1));
        _currentDirectoryEntries.Add(new AssetEntryItem("shaders", "assets/shaders", isDirectory: true));
        _currentDirectoryEntries.Add(new AssetEntryItem("pbrDeferred.comp", "assets/shaders/pbrDeferred.comp", isDirectory: false));
        _currentDirectoryEntries.Add(new AssetEntryItem("composite.comp", "assets/shaders/composite.comp", isDirectory: false));
        ApplyFilter();
    }
}
