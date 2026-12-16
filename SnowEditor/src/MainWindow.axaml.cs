using System;
using System.Diagnostics;
using Avalonia.Controls;
using SnowEditor.Engine;

namespace SnowEditor;

public partial class MainWindow : Window
{
    private EngineHost? _engineHost;

    public MainWindow()
    {
        InitializeComponent();

        if (Design.IsDesignMode)
        {
            return;
        }

        var roots = EditorPaths.Resolve();
        _engineHost = new EngineHost(roots.EngineAssetsRoot, roots.CacheRoot);

        // Give the worker a bounded window to create the native engine so a
        // missing DLL or device failure is reported instead of a silent black
        // viewport.
        _engineHost.WaitForStartup(TimeSpan.FromSeconds(5));
        if (_engineHost.StartupError is { } startupError)
        {
            Debug.WriteLine("Engine startup error: " + startupError);
            Title = "SnowEditor – Engine Error";
        }

        Viewport.FrameSource = _engineHost;
        Closed += OnWindowClosed;
    }

    private void OnWindowClosed(object? sender, EventArgs e)
    {
        Viewport.FrameSource = null;
        _engineHost?.Dispose();
        _engineHost = null;
    }
}
