using System.Text.Json;

namespace SnowEditor.Engine;

public sealed record RecentProjectEntry(string Name, string Path, DateTime LastOpenedUtc);

internal sealed class RecentProjectsStore
{
    private const int MaxRecent = 12;

    private sealed class EditorStateFile
    {
        public string? LastOpenedProjectPath { get; set; }
        public List<RecentProjectEntry> RecentProjects { get; set; } = [];
    }

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true
    };

    private readonly string _stateFilePath;
    private EditorStateFile _state = new();

    public RecentProjectsStore()
    {
        var appData = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData);
        var dir = Path.Combine(appData, "SnowEditor");
        Directory.CreateDirectory(dir);
        _stateFilePath = Path.Combine(dir, "editor_state.json");
        Load();
    }

    public string? LastOpenedProjectPath =>
        IsValidProjectDirectory(_state.LastOpenedProjectPath)
            ? _state.LastOpenedProjectPath
            : null;

    public IReadOnlyList<RecentProjectEntry> GetRecentAndDiscoveredProjects()
    {
        var results = new List<RecentProjectEntry>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

        foreach (var entry in _state.RecentProjects)
        {
            if (IsValidProjectDirectory(entry.Path) && seen.Add(NormalizePath(entry.Path)))
            {
                results.Add(entry);
            }
        }

        foreach (var discovered in DiscoverSnowProjects())
        {
            if (seen.Add(NormalizePath(discovered.Path)))
            {
                results.Add(discovered);
            }
        }

        return results;
    }

    public void RecordOpenedProject(string name, string projectRootPath)
    {
        if (string.IsNullOrWhiteSpace(projectRootPath))
        {
            return;
        }

        var normalized = NormalizePath(projectRootPath);
        _state.LastOpenedProjectPath = normalized;
        _state.RecentProjects.RemoveAll(e =>
            string.Equals(NormalizePath(e.Path), normalized, StringComparison.OrdinalIgnoreCase));
        _state.RecentProjects.Insert(0, new RecentProjectEntry(
            string.IsNullOrWhiteSpace(name) ? Path.GetFileName(normalized) : name,
            normalized,
            DateTime.UtcNow));

        if (_state.RecentProjects.Count > MaxRecent)
        {
            _state.RecentProjects.RemoveRange(MaxRecent, _state.RecentProjects.Count - MaxRecent);
        }

        Save();
    }

    public void ClearLastOpenedProject()
    {
        _state.LastOpenedProjectPath = null;
        Save();
    }

    public static bool IsValidProjectDirectory(string? directoryPath)
    {
        if (string.IsNullOrWhiteSpace(directoryPath))
        {
            return false;
        }

        try
        {
            return File.Exists(Path.Combine(directoryPath, ".snow", "project.yaml"));
        }
        catch
        {
            return false;
        }
    }

    public static IReadOnlyList<RecentProjectEntry> DiscoverSnowProjects()
    {
        var discovered = new List<RecentProjectEntry>();
        var documents = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        if (string.IsNullOrWhiteSpace(documents))
        {
            return discovered;
        }

        var snowProjectsDir = Path.Combine(documents, "SnowProjects");
        if (!Directory.Exists(snowProjectsDir))
        {
            return discovered;
        }

        try
        {
            foreach (var dir in Directory.GetDirectories(snowProjectsDir))
            {
                var yamlPath = Path.Combine(dir, ".snow", "project.yaml");
                if (!File.Exists(yamlPath))
                {
                    continue;
                }

                // Prefer manifest-based projects (only show projects that use manifests or have empty scenes)
                var text = File.ReadAllText(yamlPath);
                bool hasLegacyPath = text.Contains("\n          path:", StringComparison.Ordinal) ||
                                     text.Contains("\r\n          path:", StringComparison.Ordinal);
                if (hasLegacyPath && !text.Contains("manifest:", StringComparison.Ordinal))
                {
                    continue;
                }

                discovered.Add(new RecentProjectEntry(
                    Path.GetFileName(dir),
                    NormalizePath(dir),
                    File.GetLastWriteTimeUtc(yamlPath)));
            }
        }
        catch
        {
            // Ignore unreadable directories.
        }

        return discovered.OrderByDescending(d => d.LastOpenedUtc).ToList();
    }

    private void Load()
    {
        if (!File.Exists(_stateFilePath))
        {
            return;
        }

        try
        {
            var json = File.ReadAllText(_stateFilePath);
            var parsed = JsonSerializer.Deserialize<EditorStateFile>(json, JsonOptions);
            if (parsed is not null)
            {
                _state = parsed;
            }
        }
        catch
        {
            _state = new EditorStateFile();
        }
    }

    private void Save()
    {
        try
        {
            var json = JsonSerializer.Serialize(_state, JsonOptions);
            File.WriteAllText(_stateFilePath, json);
        }
        catch
        {
            // Non-fatal if user settings cannot be persisted.
        }
    }

    private static string NormalizePath(string path) =>
        Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));
}
