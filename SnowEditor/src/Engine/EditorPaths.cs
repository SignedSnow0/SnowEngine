using System;
using System.IO;

namespace SnowEditor.Engine;

public sealed record EngineRoots(string EngineAssetsRoot, string CacheRoot);

public static class EditorPaths
{
    public static EngineRoots Resolve()
    {
        var repositoryRoot = FindRepositoryRoot();
        return new EngineRoots(
            Path.Combine(repositoryRoot, "SnowEngine", "assets"),
            Path.Combine(repositoryRoot, ".snow", "cache"));
    }

    private static string FindRepositoryRoot()
    {
        var starts = new[]
        {
            AppContext.BaseDirectory,
            Directory.GetCurrentDirectory(),
        };

        foreach (var start in starts)
        {
            for (var directory = new DirectoryInfo(start);
                 directory is not null;
                 directory = directory.Parent)
            {
                if (Directory.Exists(
                        Path.Combine(directory.FullName, "SnowEngine", "assets")))
                {
                    return directory.FullName;
                }
            }
        }

        return AppContext.BaseDirectory;
    }
}
