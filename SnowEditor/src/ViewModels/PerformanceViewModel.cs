using CommunityToolkit.Mvvm.ComponentModel;
using Dock.Model.Mvvm.Controls;
using SnowEditor.Engine;

namespace SnowEditor.ViewModels;

public sealed partial class PerformanceViewModel : Tool
{
    private readonly EditorEngineService? _engine;

    [ObservableProperty] private string _gpuWaitText = "0.000 ms";
    [ObservableProperty] private string _globalUpdateText = "0.000 ms";
    [ObservableProperty] private string _globalRenderText = "0.000 ms";
    [ObservableProperty] private string _graphicsUpdateText = "0.000 ms";
    [ObservableProperty] private string _graphicsRenderText = "0.000 ms";

    [ObservableProperty] private string _cullingStatusText = "GPU Culling Active";
    [ObservableProperty] private string _mainViewStatsText = "Waiting for GPU stats...";
    [ObservableProperty] private string _prepassStatsText = "Waiting for GPU stats...";
    [ObservableProperty] private string _shadowStatsText = "Waiting for GPU stats...";
    [ObservableProperty] private string _totalsStatsText = "0 verts | 0 inst | 0 meshlets";

    public PerformanceViewModel()
        : this(null)
    {
    }

    internal PerformanceViewModel(EditorEngineService? engine)
    {
        _engine = engine;
        Id = "Performance";
        Title = "Performance";
        CanClose = false;
        CanFloat = true;
    }

    public async Task PollAsync()
    {
        if (_engine is null || _engine.Host.State is not (EngineState.Running or EngineState.Paused))
        {
            return;
        }

        try
        {
            var stats = await _engine.GetPerformanceStatsAsync();
            GpuWaitText = $"{stats.GpuWaitMs:F3} ms";
            GlobalUpdateText = $"{stats.GlobalUpdateMs:F3} ms";
            GlobalRenderText = $"{stats.GlobalRenderMs:F3} ms";
            GraphicsUpdateText = $"{stats.GraphicsUpdateMs:F3} ms";
            GraphicsRenderText = $"{stats.GraphicsRenderMs:F3} ms";

            if (!stats.GpuCullingEnabled)
            {
                CullingStatusText = "GPU Culling Disabled (CPU fallback path)";
                MainViewStatsText = "—";
                PrepassStatsText = "—";
                ShadowStatsText = "—";
                TotalsStatsText = "—";
                return;
            }

            CullingStatusText = stats.OcclusionCullingEnabled
                ? "GPU Culling + HZB Occlusion Active"
                : "GPU Culling Active (HZB Off)";

            MainViewStatsText = FormatPass(stats.MainView);
            PrepassStatsText = stats.Prepass.Valid
                ? FormatPass(stats.Prepass)
                : (stats.OcclusionCullingEnabled ? "Waiting for GPU stats..." : "Disabled (HZB off)");
            ShadowStatsText = stats.Shadows.Valid
                ? $"{FormatPass(stats.Shadows)}  ({stats.Shadows.DrawCalls} cascades)"
                : "Waiting for GPU stats...";
            TotalsStatsText = $"{stats.TotalVerticesDrawn:N0} verts  |  {stats.TotalInstancesDrawn:N0} inst  |  {stats.TotalMeshletsDrawn:N0} meshlets";
        }
        catch
        {
            // Ignore during shutdown.
        }
    }

    private static string FormatPass(PassStatsDto p)
    {
        if (!p.Valid)
        {
            return "Waiting for GPU stats...";
        }

        return $"{p.DrawnVertices:N0} / {p.TotalVertices:N0} verts  |  {p.DrawnInstances:N0} / {p.TotalInstances:N0} inst  |  {p.DrawnMeshlets:N0} / {p.TotalMeshlets:N0} meshlets";
    }
}
