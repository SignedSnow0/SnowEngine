using System.Numerics;
using CommunityToolkit.Mvvm.ComponentModel;
using Dock.Model.Mvvm.Controls;
using SnowEditor.Engine;

namespace SnowEditor.ViewModels;

public sealed partial class RenderSettingsViewModel : Tool
{
    private readonly EditorEngineService? _engine;
    private bool _suppressPush;

    public static IReadOnlyList<string> DebugViewNames { get; } =
    [
        "Final",
        "Motion",
        "Albedo",
        "Normal",
        "Metallic / Roughness / AO",
        "Emissive",
        "Indirect Light"
    ];

    [ObservableProperty]
    private double _sunAzimuth = 90.0;

    [ObservableProperty]
    private double _sunElevation = 78.0;

    [ObservableProperty]
    private double _sunX = 0.0;

    [ObservableProperty]
    private double _sunY = 1.0;

    [ObservableProperty]
    private double _sunZ = 0.2;

    [ObservableProperty]
    private double _sunIntensity = 1.0;

    [ObservableProperty]
    private double _skyTime = 0.0;

    [ObservableProperty]
    private double _bloomThreshold = 1.0;

    [ObservableProperty]
    private double _bloomRadius = 0.005;

    [ObservableProperty]
    private double _bloomIntensity = 1.0;

    [ObservableProperty]
    private double _exposure = 1.0;

    [ObservableProperty]
    private bool _autoExposureEnabled = true;

    [ObservableProperty]
    private double _exposureCompensationEV = 0.0;

    [ObservableProperty]
    private double _autoExposureSpeedUp = 3.0;

    [ObservableProperty]
    private double _autoExposureSpeedDown = 1.5;

    [ObservableProperty]
    private int _debugViewIndex = 0;

    [ObservableProperty]
    private double _motionScale = 20.0;

    [ObservableProperty]
    private bool _showAO = true;

    [ObservableProperty]
    private bool _showMetalness = true;

    [ObservableProperty]
    private bool _showRoughness = true;

    [ObservableProperty]
    private double _shadowSplitLambda = 0.95;

    [ObservableProperty]
    private bool _gpuCullingEnabled = true;

    [ObservableProperty]
    private bool _occlusionCullingEnabled = true;

    public RenderSettingsViewModel()
        : this(null)
    {
    }

    internal RenderSettingsViewModel(EditorEngineService? engine)
    {
        _engine = engine;
        Id = "RenderSettings";
        Title = "Render Settings";
        CanClose = false;
        CanFloat = true;
    }

    public bool IsMotionDebugView => DebugViewIndex == 1;
    public bool IsMraDebugView => DebugViewIndex == 4;
    public bool IsManualExposure => !AutoExposureEnabled;

    public async Task RefreshFromEngineAsync()
    {
        if (_engine is null)
        {
            return;
        }

        try
        {
            var settings = await _engine.GetRenderSettingsAsync();
            ApplyFromDto(settings);
        }
        catch
        {
            // Ignore when engine is shutting down.
        }
    }

    private void ApplyFromDto(RenderSettingsDto dto)
    {
        _suppressPush = true;
        try
        {
            var dir = dto.SunPosition.LengthSquared() > 1e-6f
                ? Vector3.Normalize(dto.SunPosition)
                : Vector3.UnitY;

            SunX = dir.X;
            SunY = dir.Y;
            SunZ = dir.Z;
            SunElevation = Math.Clamp(Math.Asin(Math.Clamp(dir.Y, -1.0, 1.0)) * (180.0 / Math.PI), -90.0, 90.0);
            SunAzimuth = Math.Atan2(dir.Z, dir.X) * (180.0 / Math.PI);
            if (SunAzimuth < 0)
            {
                SunAzimuth += 360.0;
            }

            SunIntensity = dto.SunIntensity;
            SkyTime = dto.SkyTime;
            BloomThreshold = dto.BloomThreshold;
            BloomRadius = dto.BloomRadius;
            BloomIntensity = dto.BloomIntensity;
            Exposure = dto.Exposure;
            AutoExposureEnabled = dto.AutoExposureEnabled;
            ExposureCompensationEV = dto.ExposureCompensationEV;
            AutoExposureSpeedUp = dto.AutoExposureSpeedUp;
            AutoExposureSpeedDown = dto.AutoExposureSpeedDown;
            DebugViewIndex = Math.Clamp(dto.DebugView, 0, DebugViewNames.Count - 1);
            MotionScale = dto.MotionScale;
            ShowAO = dto.ShowAO;
            ShowMetalness = dto.ShowMetalness;
            ShowRoughness = dto.ShowRoughness;
            ShadowSplitLambda = dto.ShadowSplitLambda;
            GpuCullingEnabled = dto.GpuCullingEnabled;
            OcclusionCullingEnabled = dto.OcclusionCullingEnabled;
        }
        finally
        {
            _suppressPush = false;
        }
    }

    partial void OnSunAzimuthChanged(double value) => UpdateSunVectorFromAngles();
    partial void OnSunElevationChanged(double value) => UpdateSunVectorFromAngles();

    private void UpdateSunVectorFromAngles()
    {
        if (_suppressPush)
        {
            return;
        }

        double elevRad = SunElevation * (Math.PI / 180.0);
        double azimRad = SunAzimuth * (Math.PI / 180.0);
        double cosE = Math.Cos(elevRad);

        _suppressPush = true;
        SunX = cosE * Math.Cos(azimRad);
        SunY = Math.Sin(elevRad);
        SunZ = cosE * Math.Sin(azimRad);
        _suppressPush = false;

        PushToEngine();
    }

    partial void OnSunXChanged(double value) => PushToEngine();
    partial void OnSunYChanged(double value) => PushToEngine();
    partial void OnSunZChanged(double value) => PushToEngine();
    partial void OnSunIntensityChanged(double value) => PushToEngine();
    partial void OnSkyTimeChanged(double value) => PushToEngine();
    partial void OnBloomThresholdChanged(double value) => PushToEngine();
    partial void OnBloomRadiusChanged(double value) => PushToEngine();
    partial void OnBloomIntensityChanged(double value) => PushToEngine();
    partial void OnExposureChanged(double value) => PushToEngine();
    partial void OnAutoExposureEnabledChanged(bool value)
    {
        OnPropertyChanged(nameof(IsManualExposure));
        PushToEngine();
    }
    partial void OnExposureCompensationEVChanged(double value) => PushToEngine();
    partial void OnAutoExposureSpeedUpChanged(double value) => PushToEngine();
    partial void OnAutoExposureSpeedDownChanged(double value) => PushToEngine();
    partial void OnMotionScaleChanged(double value) => PushToEngine();
    partial void OnShowAOChanged(bool value) => PushToEngine();
    partial void OnShowMetalnessChanged(bool value) => PushToEngine();
    partial void OnShowRoughnessChanged(bool value) => PushToEngine();
    partial void OnShadowSplitLambdaChanged(double value) => PushToEngine();
    partial void OnGpuCullingEnabledChanged(bool value) => PushToEngine();
    partial void OnOcclusionCullingEnabledChanged(bool value) => PushToEngine();

    partial void OnDebugViewIndexChanged(int value)
    {
        OnPropertyChanged(nameof(IsMotionDebugView));
        OnPropertyChanged(nameof(IsMraDebugView));
        PushToEngine();
    }

    private void PushToEngine()
    {
        if (_suppressPush || _engine is null)
        {
            return;
        }

        var sunPos = new Vector3((float)SunX, (float)SunY, (float)SunZ);
        if (sunPos.LengthSquared() < 1e-6f)
        {
            sunPos = Vector3.UnitY;
        }

        var dto = new RenderSettingsDto(
            Vector3.Normalize(sunPos),
            (float)Math.Max(0.0, SunIntensity),
            (float)Math.Max(0.0, SkyTime),
            (float)Math.Max(0.0, BloomThreshold),
            (float)Math.Max(0.0, BloomRadius),
            (float)Math.Max(0.0, BloomIntensity),
            (float)Math.Max(0.0, Exposure),
            DebugViewIndex,
            (float)Math.Max(0.0, MotionScale),
            ShowAO,
            ShowMetalness,
            ShowRoughness,
            (float)Math.Clamp(ShadowSplitLambda, 0.0, 1.0),
            GpuCullingEnabled,
            OcclusionCullingEnabled,
            AutoExposureEnabled,
            (float)Math.Clamp(ExposureCompensationEV, -8.0, 8.0),
            (float)Math.Clamp(AutoExposureSpeedUp, 0.05, 20.0),
            (float)Math.Clamp(AutoExposureSpeedDown, 0.05, 20.0));

        _engine.SetRenderSettings(dto);
    }
}
