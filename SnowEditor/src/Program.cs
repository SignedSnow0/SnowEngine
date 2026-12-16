using Avalonia;
using SnowEditor.Engine;

namespace SnowEditor;

internal static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        if (args.Length > 0 && string.Equals(args[0], "--self-test", StringComparison.OrdinalIgnoreCase))
        {
            var projectArg = args.Length > 1 ? args[1] : null;
            var modelArg = args.Length > 2 ? args[2] : null;
            return EngineSelfTest.Run(projectArg, modelArg);
        }

        return BuildAvaloniaApp().StartWithClassicDesktopLifetime(args);
    }

    public static AppBuilder BuildAvaloniaApp() => AppBuilder
        .Configure<App>()
        .UsePlatformDetect()
        .WithInterFont()
        .LogToTrace();
}
