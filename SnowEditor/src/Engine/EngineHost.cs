using System.Diagnostics;
using System.Runtime.InteropServices;
using SnowEditor.Engine.Interop;

namespace SnowEditor.Engine;

internal sealed class EngineHost : IFrameSource, IDisposable
{
    private const uint MinViewportDimension = 1u;
    private const uint MaxViewportDimension = 16384u;
    private const uint DefaultInitialWidth = 1280u;
    private const uint DefaultInitialHeight = 720u;
    private const uint DefaultFramesInFlight = 2u;

    private readonly EditorPaths _paths;
    private readonly bool _enableValidation;

    private readonly object _stateLock = new();
    private readonly object _resizeLock = new();
    private readonly object _leaseLock = new();
    private readonly ManualResetEventSlim _noActiveLeasesEvent = new(initialState: true);
    private readonly CancellationTokenSource _cts = new();

    private Thread? _renderThread;
    private IntPtr _engineHandle;
    private bool _acceptingLeases;
    private int _activeLeases;
    private bool _disposed;

    private uint _requestedWidth = DefaultInitialWidth;
    private uint _requestedHeight = DefaultInitialHeight;
    private bool _hasPendingResize;

    private volatile bool _isPaused;
    private EngineState _state = EngineState.Stopped;
    private string _statusMessage = "Not started";
    private EngineMetrics _metrics = EngineMetrics.Empty;

    public EngineHost(EditorPaths paths, bool? enableValidation = null)
    {
        _paths = paths;
#if DEBUG
        _enableValidation = enableValidation ?? true;
#else
        _enableValidation = enableValidation ?? false;
#endif
    }

    public EditorPaths Paths => _paths;

    public EngineState State
    {
        get
        {
            lock (_stateLock)
            {
                return _state;
            }
        }
    }

    public string StatusMessage
    {
        get
        {
            lock (_stateLock)
            {
                return _statusMessage;
            }
        }
    }

    public EngineMetrics Metrics
    {
        get
        {
            lock (_stateLock)
            {
                return _metrics;
            }
        }
    }

    public bool IsPaused => _isPaused;

    public event Action? FrameReady;
    public event Action? StateChanged;
    public event Action<string>? LogMessage;

    public void Start(uint initialWidth = DefaultInitialWidth, uint initialHeight = DefaultInitialHeight)
    {
        ObjectDisposedException.ThrowIf(_disposed, this);

        lock (_resizeLock)
        {
            _requestedWidth = ClampDimension(initialWidth);
            _requestedHeight = ClampDimension(initialHeight);
            _hasPendingResize = false;
        }

        if (_renderThread is not null)
        {
            return;
        }

        UpdateState(EngineState.Initializing, "Initializing SnowEngine (Vulkan)...");
        EmitLog($"Starting SnowEngine from assets root: {_paths.EngineAssetsRoot}");

        _renderThread = new Thread(RenderThreadMain)
        {
            Name = "SnowEngine.RenderThread",
            IsBackground = true
        };
        _renderThread.Start();
    }

    public void RequestResize(uint width, uint height)
    {
        if (width == 0 || height == 0)
        {
            return;
        }

        var clampedWidth = ClampDimension(width);
        var clampedHeight = ClampDimension(height);

        lock (_resizeLock)
        {
            if (_requestedWidth == clampedWidth && _requestedHeight == clampedHeight)
            {
                return;
            }

            _requestedWidth = clampedWidth;
            _requestedHeight = clampedHeight;
            _hasPendingResize = true;
        }
    }

    public void SetPaused(bool paused)
    {
        if (_isPaused == paused)
        {
            return;
        }

        _isPaused = paused;
        if (State is EngineState.Running or EngineState.Paused)
        {
            UpdateState(
                paused ? EngineState.Paused : EngineState.Running,
                paused ? "Rendering paused" : "Running");
            EmitLog(paused ? "Engine rendering paused." : "Engine rendering resumed.");
        }
    }

    public unsafe bool TryAcquireFrame(out FrameLease? lease)
    {
        lease = null;
        IntPtr handle;

        lock (_leaseLock)
        {
            if (!_acceptingLeases || _engineHandle == IntPtr.Zero)
            {
                return false;
            }

            handle = _engineHandle;
            _activeLeases++;
            if (_activeLeases == 1)
            {
                _noActiveLeasesEvent.Reset();
            }
        }

        try
        {
            var result = SnowEngineApi.TryAcquireFrame(handle, out var view);
            if (result == SnowEngineResult.Ok &&
                view.Data != null &&
                view.Width > 0 &&
                view.Height > 0 &&
                view.LeaseId != 0)
            {
                lease = new FrameLease(view, ReleaseLease);
                return true;
            }
        }
        catch (Exception ex)
        {
            EmitLog($"Failed to acquire frame: {ex.Message}");
        }

        DecrementActiveLeaseCount();
        return false;
    }

    private void ReleaseLease(SnowEngineFrameView view)
    {
        var handle = _engineHandle;
        try
        {
            if (handle != IntPtr.Zero)
            {
                SnowEngineApi.ReleaseFrame(handle, in view);
            }
        }
        catch (Exception ex)
        {
            EmitLog($"Failed to release frame {view.FrameId}: {ex.Message}");
        }
        finally
        {
            DecrementActiveLeaseCount();
        }
    }

    private void DecrementActiveLeaseCount()
    {
        lock (_leaseLock)
        {
            if (_activeLeases > 0)
            {
                _activeLeases--;
                if (_activeLeases == 0)
                {
                    _noActiveLeasesEvent.Set();
                }
            }
        }
    }

    private unsafe void RenderThreadMain()
    {
        uint currentWidth;
        uint currentHeight;
        lock (_resizeLock)
        {
            currentWidth = _requestedWidth;
            currentHeight = _requestedHeight;
            _hasPendingResize = false;
        }

        IntPtr engineHandle = IntPtr.Zero;
        IntPtr assetsRootPtr = IntPtr.Zero;
        IntPtr cacheRootPtr = IntPtr.Zero;

        try
        {
            assetsRootPtr = Marshal.StringToCoTaskMemUTF8(_paths.EngineAssetsRoot);
            cacheRootPtr = Marshal.StringToCoTaskMemUTF8(_paths.CacheRoot);

            var config = new SnowEngineConfig
            {
                StructSize = (uint)sizeof(SnowEngineConfig),
                ApiVersion = SnowEngineApi.ApiVersion,
                EngineAssetsRoot = (byte*)assetsRootPtr,
                CacheRoot = (byte*)cacheRootPtr,
                Backend = SnowEngineBackend.Vulkan,
                FramesInFlight = DefaultFramesInFlight,
                InitialWidth = currentWidth,
                InitialHeight = currentHeight,
                Flags = _enableValidation ? SnowEngineFlags.Validation : SnowEngineFlags.None
            };

            var createResult = SnowEngineApi.EngineCreate(in config, out engineHandle);
            if (createResult != SnowEngineResult.Ok || engineHandle == IntPtr.Zero)
            {
                UpdateState(EngineState.Faulted, $"SnowEngine_EngineCreate failed ({createResult}).");
                EmitLog($"Engine initialization failed with result: {createResult}");
                return;
            }
        }
        catch (DllNotFoundException ex)
        {
            UpdateState(EngineState.Faulted, $"Native library SnowEngine was not found: {ex.Message}");
            EmitLog($"DLL load error: {ex.Message}");
            return;
        }
        catch (EntryPointNotFoundException ex)
        {
            UpdateState(EngineState.Faulted, $"SnowEngine entry point mismatch: {ex.Message}");
            EmitLog($"Entry point error: {ex.Message}");
            return;
        }
        catch (Exception ex)
        {
            UpdateState(EngineState.Faulted, $"Engine initialization threw {ex.GetType().Name}: {ex.Message}");
            EmitLog($"Engine init exception: {ex}");
            return;
        }
        finally
        {
            if (assetsRootPtr != IntPtr.Zero)
            {
                Marshal.FreeCoTaskMem(assetsRootPtr);
            }

            if (cacheRootPtr != IntPtr.Zero)
            {
                Marshal.FreeCoTaskMem(cacheRootPtr);
            }
        }

        lock (_leaseLock)
        {
            _engineHandle = engineHandle;
            _acceptingLeases = true;
        }

        UpdateMetrics(new EngineMetrics(0.0, 0.0, 0, currentWidth, currentHeight, "Vulkan"));
        UpdateState(
            _isPaused ? EngineState.Paused : EngineState.Running,
            _isPaused ? "Rendering paused" : "Running");
        EmitLog($"SnowEngine initialized ({currentWidth}x{currentHeight}, validation={_enableValidation}).");

        var frameTimer = Stopwatch.StartNew();
        var statsTimer = Stopwatch.StartNew();
        ulong frameCounter = 0;
        int framesInWindow = 0;
        double smoothedFps = 0.0;
        double smoothedFrameMs = 0.0;

        try
        {
            while (!_cts.IsCancellationRequested)
            {
                bool shouldResize = false;
                uint targetWidth = currentWidth;
                uint targetHeight = currentHeight;

                lock (_resizeLock)
                {
                    if (_hasPendingResize)
                    {
                        targetWidth = _requestedWidth;
                        targetHeight = _requestedHeight;
                        _hasPendingResize = false;
                        shouldResize = targetWidth != currentWidth || targetHeight != currentHeight;
                    }
                }

                if (shouldResize)
                {
                    var resizeResult = SnowEngineApi.SetViewport(engineHandle, targetWidth, targetHeight);
                    if (resizeResult == SnowEngineResult.Ok)
                    {
                        currentWidth = targetWidth;
                        currentHeight = targetHeight;
                        EmitLog($"Viewport resized to {currentWidth}x{currentHeight}.");
                    }
                    else
                    {
                        EmitLog($"SnowEngine_SetViewport({targetWidth}x{targetHeight}) failed: {resizeResult}");
                    }
                }

                if (_isPaused)
                {
                    frameTimer.Restart();
                    Thread.Sleep(16);
                    continue;
                }

                var dtSeconds = (float)Math.Clamp(frameTimer.Elapsed.TotalSeconds, 0.0001, 0.1);
                frameTimer.Restart();

                var stepStart = Stopwatch.GetTimestamp();
                var stepResult = SnowEngineApi.Step(engineHandle, dtSeconds);
                var stepMs = Stopwatch.GetElapsedTime(stepStart).TotalMilliseconds;

                if (stepResult != SnowEngineResult.Ok)
                {
                    UpdateState(EngineState.Faulted, $"SnowEngine_Step failed ({stepResult}).");
                    EmitLog($"Engine step failed with result: {stepResult}");
                    break;
                }

                frameCounter++;
                framesInWindow++;
                smoothedFrameMs = smoothedFrameMs == 0.0
                    ? stepMs
                    : (smoothedFrameMs * 0.85) + (stepMs * 0.15);

                if (statsTimer.ElapsedMilliseconds >= 250)
                {
                    var elapsedSec = statsTimer.Elapsed.TotalSeconds;
                    smoothedFps = elapsedSec > 0.0 ? framesInWindow / elapsedSec : 0.0;
                    framesInWindow = 0;
                    statsTimer.Restart();

                    UpdateMetrics(new EngineMetrics(
                        smoothedFps,
                        smoothedFrameMs,
                        frameCounter,
                        currentWidth,
                        currentHeight,
                        "Vulkan"));
                }

                FrameReady?.Invoke();
            }
        }
        catch (Exception ex)
        {
            UpdateState(EngineState.Faulted, $"Render loop exception: {ex.Message}");
            EmitLog($"Render loop exception: {ex}");
        }
        finally
        {
            // Stop accepting new leases and wait for every leased frame to be returned
            // before destroying the native engine on its owner thread.
            lock (_leaseLock)
            {
                _acceptingLeases = false;
            }

            _noActiveLeasesEvent.Wait();

            try
            {
                SnowEngineApi.EngineDestroy(engineHandle);
                EmitLog("SnowEngine destroyed cleanly.");
            }
            catch (Exception ex)
            {
                EmitLog($"Error during SnowEngine_EngineDestroy: {ex.Message}");
            }

            lock (_leaseLock)
            {
                _engineHandle = IntPtr.Zero;
            }

            if (State != EngineState.Faulted)
            {
                UpdateState(EngineState.Stopped, "Stopped");
            }
        }
    }

    public void Dispose()
    {
        if (_disposed)
        {
            return;
        }

        _disposed = true;
        _cts.Cancel();

        var thread = _renderThread;
        if (thread is not null && thread.IsAlive && Thread.CurrentThread != thread)
        {
            thread.Join(TimeSpan.FromSeconds(5));
        }

        _renderThread = null;
        _cts.Dispose();
        _noActiveLeasesEvent.Dispose();
    }

    private void UpdateState(EngineState state, string message)
    {
        lock (_stateLock)
        {
            _state = state;
            _statusMessage = message;
        }

        StateChanged?.Invoke();
    }

    private void UpdateMetrics(EngineMetrics metrics)
    {
        lock (_stateLock)
        {
            _metrics = metrics;
        }

        StateChanged?.Invoke();
    }

    private void EmitLog(string message)
    {
        var timestamped = $"[{DateTime.Now:HH:mm:ss}] {message}";
        LogMessage?.Invoke(timestamped);
    }

    private static uint ClampDimension(uint value) =>
        Math.Clamp(value, MinViewportDimension, MaxViewportDimension);
}
