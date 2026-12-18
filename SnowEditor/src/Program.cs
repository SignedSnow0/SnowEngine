using Avalonia;
using SnowEditor.Engine;

namespace SnowEditor;

internal static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        if (RenderDocCapture.IsInjected)
        {
            RenderDocCapture.Initialize();
        }

        if (args.Length > 0 && string.Equals(args[0], "--self-test", StringComparison.OrdinalIgnoreCase))
        {
            var enableValidation = false;
            var positional = new List<string>();
            for (int i = 1; i < args.Length; i++)
            {
                if (string.Equals(args[i], "--validation", StringComparison.OrdinalIgnoreCase))
                {
                    enableValidation = true;
                }
                else
                {
                    positional.Add(args[i]);
                }
            }

            var projectArg = positional.Count > 0 ? positional[0] : null;
            var modelArg = positional.Count > 1 ? positional[1] : null;
            return EngineSelfTest.Run(projectArg, modelArg, enableValidation);
        }

        return BuildAvaloniaApp().StartWithClassicDesktopLifetime(args);
    }

    public static AppBuilder BuildAvaloniaApp()
    {
        var builder = AppBuilder
            .Configure<App>()
            .UsePlatformDetect();

        // Avalonia's default WinUI composition / ANGLE D3D11 path crashes when
        // launched under RenderDoc's graphics hooks. RenderDoc only needs the
        // engine's Vulkan work, so keep the UI on the software path when injected.
        if (OperatingSystem.IsWindows() && RenderDocCapture.IsInjected)
        {
            builder = builder.With(new Win32PlatformOptions
            {
                RenderingMode = new[] { Win32RenderingMode.Software },
                CompositionMode = new[] { Win32CompositionMode.RedirectionSurface }
            });
        }

        return builder
            .WithInterFont()
            .LogToTrace();
    }
}
