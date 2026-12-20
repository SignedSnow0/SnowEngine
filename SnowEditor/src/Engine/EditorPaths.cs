namespace SnowEditor.Engine;

internal sealed record EditorPaths(
    string RepoRoot,
    string EngineAssetsRoot,
    string CacheRoot)
{
    public static EditorPaths Resolve()
    {
        var repoRoot = FindRepoRoot(AppContext.BaseDirectory)
            ?? FindRepoRoot(Environment.CurrentDirectory)
            ?? Path.GetFullPath(Environment.CurrentDirectory);

        // SnowEngineApi.cpp derives the repository root via assetsRoot.parent_path().parent_path(),
        // so EngineAssetsRoot must not end with a trailing directory separator.
        var assetsRoot = Path.TrimEndingDirectorySeparator(
            Path.Combine(repoRoot, "SnowEngine", "assets"));

        var cacheRoot = Path.TrimEndingDirectorySeparator(
            Path.Combine(repoRoot, ".snow", "cache"));

        Directory.CreateDirectory(cacheRoot);

        return new EditorPaths(repoRoot, assetsRoot, cacheRoot);
    }

    private static string? FindRepoRoot(string startDirectory)
    {
        if (string.IsNullOrWhiteSpace(startDirectory))
        {
            return null;
        }

        var current = new DirectoryInfo(Path.GetFullPath(startDirectory));
        while (current is not null)
        {
            var candidateAssets = Path.Combine(current.FullName, "SnowEngine", "assets");
            if (Directory.Exists(candidateAssets))
            {
                return Path.TrimEndingDirectorySeparator(current.FullName);
            }

            current = current.Parent;
        }

        return null;
    }
}
