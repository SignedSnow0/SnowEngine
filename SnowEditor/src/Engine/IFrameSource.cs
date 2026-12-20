using SnowEditor.Engine.Interop;

namespace SnowEditor.Engine;

public enum EngineState
{
    Stopped,
    Initializing,
    Running,
    Paused,
    Faulted
}

public readonly record struct EngineMetrics(
    double Fps,
    double FrameTimeMs,
    ulong FrameId,
    uint Width,
    uint Height,
    string BackendName)
{
    public static EngineMetrics Empty { get; } = new(0.0, 0.0, 0, 0, 0, "Vulkan");
}

public sealed class FrameLease : IDisposable
{
    private readonly SnowEngineFrameView _view;
    private Action<SnowEngineFrameView>? _releaseAction;

    internal FrameLease(SnowEngineFrameView view, Action<SnowEngineFrameView> releaseAction)
    {
        _view = view;
        _releaseAction = releaseAction;
    }

    public uint Width => _view.Width;
    public uint Height => _view.Height;
    public uint Stride => _view.Stride;
    public ulong FrameId => _view.FrameId;
    public ulong DataSize => _view.DataSize;
    public bool IsRgba8 => _view.Format == (uint)SnowEnginePixelFormat.Rgba8Unorm;
    public unsafe IntPtr Data => (IntPtr)_view.Data;

    public void Dispose()
    {
        var release = Interlocked.Exchange(ref _releaseAction, null);
        release?.Invoke(_view);
    }
}

public interface IFrameSource
{
    EngineState State { get; }
    string StatusMessage { get; }
    EngineMetrics Metrics { get; }
    bool IsPaused { get; }
    CameraMatricesDto? LatestCameraMatrices { get; }

    bool TryAcquireFrame(out FrameLease? lease);
    void RequestResize(uint width, uint height);
    void SetPaused(bool paused);

    event Action? FrameReady;
    event Action? StateChanged;
    event Action<string>? LogMessage;
}
