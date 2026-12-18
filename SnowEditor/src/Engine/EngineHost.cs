using System.Collections.Concurrent;
using System.Diagnostics;
using System.Numerics;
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
    private const double TargetFrameIntervalMs = 1000.0 / 120.0;

    private readonly record struct QueuedCommand(Action<IntPtr> Action, bool RequestRedrawIfPaused);

    private readonly EditorPaths _paths;
    private readonly bool _enableValidation;

    private readonly object _stateLock = new();
    private readonly object _resizeLock = new();
    private readonly object _leaseLock = new();
    private readonly object _commandLock = new();
    private readonly ManualResetEventSlim _noActiveLeasesEvent = new(initialState: true);
    private readonly CancellationTokenSource _cts = new();

    private readonly ConcurrentQueue<QueuedCommand> _commandQueue = new();
    private readonly AutoResetEvent _commandSignal = new(initialState: false);

    private SnowEngineNativeLogCallback? _nativeLogCallback;
    private Thread? _renderThread;
    private IntPtr _engineHandle;
    private bool _acceptingLeases;
    private bool _acceptingCommands = true;
    private int _activeLeases;
    private int _renderDocCaptureRequested;
    private volatile bool _disposed;

    private uint _requestedWidth = DefaultInitialWidth;
    private uint _requestedHeight = DefaultInitialHeight;
    private bool _hasPendingResize;

    private volatile bool _isPaused;
    private EngineState _state = EngineState.Stopped;
    private string _statusMessage = "Not started";
    private EngineMetrics _metrics = EngineMetrics.Empty;
    private volatile CameraMatricesDto? _latestCameraMatrices;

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
    public bool IsRenderDocAvailable => RenderDocCapture.IsAvailable;
    public CameraMatricesDto? LatestCameraMatrices => _latestCameraMatrices;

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
        EmitLog($"[Editor] Starting SnowEngine from assets root: {_paths.EngineAssetsRoot}");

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

        _commandSignal.Set();
    }

    public void SetPaused(bool paused)
    {
        if (_isPaused == paused)
        {
            return;
        }

        _isPaused = paused;
        if (!paused)
        {
            _commandSignal.Set();
        }

        if (State is EngineState.Running or EngineState.Paused)
        {
            UpdateState(
                paused ? EngineState.Paused : EngineState.Running,
                paused ? "Rendering paused" : "Running");
            EmitLog(paused ? "[Editor] Engine rendering paused." : "[Editor] Engine rendering resumed.");
        }
    }

    public void RequestRenderDocCapture()
    {
        if (!RenderDocCapture.IsAvailable)
        {
            return;
        }

        Interlocked.Exchange(ref _renderDocCaptureRequested, 1);
        _commandSignal.Set();
    }

    public void PostCommand(Action<IntPtr> action, bool requestRedrawIfPaused = true)
    {
        lock (_commandLock)
        {
            if (!_acceptingCommands || _disposed || _cts.IsCancellationRequested)
            {
                return;
            }

            _commandQueue.Enqueue(new QueuedCommand(action, requestRedrawIfPaused));
            _commandSignal.Set();
        }
    }

    public Task<T> InvokeAsync<T>(Func<IntPtr, T> func, bool requestRedrawIfPaused = false)
    {
        var tcs = new TaskCompletionSource<T>(TaskCreationOptions.RunContinuationsAsynchronously);
        lock (_commandLock)
        {
            if (!_acceptingCommands || _disposed || _cts.IsCancellationRequested)
            {
                return Task.FromCanceled<T>(new CancellationToken(canceled: true));
            }

            _commandQueue.Enqueue(new QueuedCommand(handle =>
            {
                if (handle == IntPtr.Zero)
                {
                    tcs.TrySetException(new InvalidOperationException("SnowEngine is not initialized."));
                    return;
                }

                try
                {
                    tcs.TrySetResult(func(handle));
                }
                catch (Exception ex)
                {
                    tcs.TrySetException(ex);
                }
            }, requestRedrawIfPaused));
            _commandSignal.Set();
        }

        return tcs.Task;
    }

    public Task InvokeAsync(Action<IntPtr> action, bool requestRedrawIfPaused = true)
    {
        return InvokeAsync(handle =>
        {
            action(handle);
            return true;
        }, requestRedrawIfPaused);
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
            EmitLog($"[Editor] Failed to acquire frame: {ex.Message}");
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
                SnowEngineApi.ReleaseFrame(handle, view.LeaseId);
            }
        }
        catch (Exception ex)
        {
            EmitLog($"[Editor] Failed to release frame {view.FrameId}: {ex.Message}");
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

        try
        {
            assetsRootPtr = Marshal.StringToCoTaskMemUTF8(_paths.EngineAssetsRoot);

            var config = new SnowEngineConfig
            {
                ApiVersion = SnowEngineApi.ApiVersion,
                EngineAssetsRoot = (sbyte*)assetsRootPtr,
                Backend = (uint)SnowEngineBackend.Vulkan,
                FramesInFlight = DefaultFramesInFlight,
                InitialWidth = currentWidth,
                InitialHeight = currentHeight,
                Flags = _enableValidation ? (uint)SnowEngineEngineFlags.Validation : 0u
            };

            var createResult = SnowEngineApi.EngineCreate(in config, out engineHandle);
            if (createResult != SnowEngineResult.Ok || engineHandle == IntPtr.Zero)
            {
                UpdateState(EngineState.Faulted, $"SnowEngine_EngineCreate failed ({createResult}).");
                EmitLog($"[Editor] Engine initialization failed with result: {createResult}");
                DrainPendingCommandsAsFailed();
                return;
            }
        }
        catch (DllNotFoundException ex)
        {
            UpdateState(EngineState.Faulted, $"Native library SnowEngine was not found: {ex.Message}");
            EmitLog($"[Editor] DLL load error: {ex.Message}");
            DrainPendingCommandsAsFailed();
            return;
        }
        catch (EntryPointNotFoundException ex)
        {
            UpdateState(EngineState.Faulted, $"SnowEngine entry point mismatch: {ex.Message}");
            EmitLog($"[Editor] Entry point error: {ex.Message}");
            DrainPendingCommandsAsFailed();
            return;
        }
        catch (Exception ex)
        {
            UpdateState(EngineState.Faulted, $"Engine initialization threw {ex.GetType().Name}: {ex.Message}");
            EmitLog($"[Editor] Engine init exception: {ex}");
            DrainPendingCommandsAsFailed();
            return;
        }
        finally
        {
            if (assetsRootPtr != IntPtr.Zero)
            {
                Marshal.FreeCoTaskMem(assetsRootPtr);
            }
        }

        // Hook native C++ Logger into the editor Output Log
        _nativeLogCallback = OnNativeLog;
        var callbackPtr = Marshal.GetFunctionPointerForDelegate(_nativeLogCallback);
        SnowEngineApi.SetLogCallback(engineHandle, callbackPtr, IntPtr.Zero);

        lock (_leaseLock)
        {
            _engineHandle = engineHandle;
            _acceptingLeases = true;
        }

        RefreshCameraMatricesCache(engineHandle);
        UpdateMetrics(new EngineMetrics(0.0, 0.0, 0, currentWidth, currentHeight, "Vulkan"));
        UpdateState(
            _isPaused ? EngineState.Paused : EngineState.Running,
            _isPaused ? "Rendering paused" : "Running");
        EmitLog($"[Editor] SnowEngine initialized ({currentWidth}x{currentHeight}, validation={_enableValidation}).");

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
                bool commandRequestedRedraw = DrainCommands(engineHandle);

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
                        commandRequestedRedraw = true;
                        EmitLog($"[Editor] Viewport resized to {currentWidth}x{currentHeight}.");
                    }
                    else
                    {
                        EmitLog($"[Editor] SnowEngine_SetViewport({targetWidth}x{targetHeight}) failed: {resizeResult}");
                    }
                }

                bool captureRequested = Interlocked.Exchange(ref _renderDocCaptureRequested, 0) != 0;

                if (_isPaused && !commandRequestedRedraw && !captureRequested)
                {
                    frameTimer.Restart();
                    _commandSignal.WaitOne(16);
                    continue;
                }

                var dtSeconds = _isPaused
                    ? 0.0f
                    : (float)Math.Clamp(frameTimer.Elapsed.TotalSeconds, 0.0001, 0.1);
                frameTimer.Restart();

                RefreshCameraMatricesCache(engineHandle);

                var stepStart = Stopwatch.GetTimestamp();
                var captureStarted = captureRequested && RenderDocCapture.BeginCapture();
                SnowEngineResult stepResult;
                if (captureStarted)
                {
                    try
                    {
                        stepResult = SnowEngineApi.Step(engineHandle, dtSeconds);
                    }
                    finally
                    {
                        var captureEnded = RenderDocCapture.EndCapture();
                        EmitLog(captureEnded
                            ? "[Editor] RenderDoc frame capture saved."
                            : "[Editor] RenderDoc frame capture failed.");
                    }
                }
                else
                {
                    stepResult = SnowEngineApi.Step(engineHandle, dtSeconds);
                }
                var stepMs = Stopwatch.GetElapsedTime(stepStart).TotalMilliseconds;

                if (stepResult != SnowEngineResult.Ok)
                {
                    UpdateState(EngineState.Faulted, $"SnowEngine_Step failed ({stepResult}).");
                    EmitLog($"[Editor] Engine step failed with result: {stepResult}");
                    break;
                }

                frameCounter++;
                framesInWindow++;
                smoothedFrameMs = smoothedFrameMs == 0.0
                    ? stepMs
                    : (smoothedFrameMs * 0.85) + (stepMs * 0.15);

                if (statsTimer.ElapsedMilliseconds >= 250 || commandRequestedRedraw)
                {
                    var elapsedSec = statsTimer.Elapsed.TotalSeconds;
                    if (statsTimer.ElapsedMilliseconds >= 250)
                    {
                        smoothedFps = elapsedSec > 0.0 ? framesInWindow / elapsedSec : 0.0;
                        framesInWindow = 0;
                        statsTimer.Restart();
                    }

                    UpdateMetrics(new EngineMetrics(
                        smoothedFps,
                        smoothedFrameMs,
                        frameCounter,
                        currentWidth,
                        currentHeight,
                        "Vulkan"));
                }

                FrameReady?.Invoke();

                var remainingMs = TargetFrameIntervalMs - stepMs;
                if (remainingMs >= 1.0 && !_cts.IsCancellationRequested && _commandQueue.IsEmpty)
                {
                    _commandSignal.WaitOne((int)remainingMs);
                }
            }
        }
        catch (Exception ex)
        {
            UpdateState(EngineState.Faulted, $"Render loop exception: {ex.Message}");
            EmitLog($"[Editor] Render loop exception: {ex}");
        }
        finally
        {
            lock (_commandLock)
            {
                _acceptingCommands = false;
            }
            DrainPendingCommandsAsFailed();

            lock (_leaseLock)
            {
                _acceptingLeases = false;
            }

            _noActiveLeasesEvent.Wait(TimeSpan.FromSeconds(2));

            try
            {
                if (engineHandle != IntPtr.Zero)
                {
                    SnowEngineApi.SetLogCallback(engineHandle, IntPtr.Zero, IntPtr.Zero);
                    var destroyResult = SnowEngineApi.EngineDestroy(engineHandle);
                    if (destroyResult != SnowEngineResult.Ok)
                    {
                        EmitLog($"[Editor] SnowEngine_EngineDestroy returned {destroyResult}.");
                    }
                    else
                    {
                        EmitLog("[Editor] SnowEngine destroyed cleanly.");
                    }
                }
            }
            catch (Exception ex)
            {
                EmitLog($"[Editor] Error during SnowEngine_EngineDestroy: {ex.Message}");
            }

            _nativeLogCallback = null;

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

    private bool DrainCommands(IntPtr engineHandle)
    {
        bool requestedRedraw = false;
        while (_commandQueue.TryDequeue(out var cmd))
        {
            try
            {
                cmd.Action(engineHandle);
            }
            catch (Exception ex)
            {
                EmitLog($"[Editor] Engine command error: {ex.Message}");
            }

            if (cmd.RequestRedrawIfPaused)
            {
                requestedRedraw = true;
            }
        }

        if (requestedRedraw)
        {
            RefreshCameraMatricesCache(engineHandle);
        }

        return requestedRedraw;
    }

    private void DrainPendingCommandsAsFailed()
    {
        while (_commandQueue.TryDequeue(out var cmd))
        {
            try
            {
                cmd.Action(IntPtr.Zero);
            }
            catch
            {
                // Ignore errors while unwinding on shutdown.
            }
        }
    }

    private void RefreshCameraMatricesCache(IntPtr engineHandle)
    {
        if (SnowEngineApi.CameraGetMatrices(engineHandle, out var raw) != SnowEngineResult.Ok)
        {
            return;
        }

        var view = FromColumnMajor(raw.View);
        var proj = FromColumnMajor(raw.Projection);
        var pos = new Vector3(raw.Position.X, raw.Position.Y, raw.Position.Z);
        _latestCameraMatrices = new CameraMatricesDto(view, proj, pos);
    }

    private static Matrix4x4 FromColumnMajor(ReadOnlySpan<float> m)
    {
        // GLM stores column-major (col0 = m[0..3], col1 = m[4..7], col2 = m[8..11], col3 = m[12..15]).
        // System.Numerics.Matrix4x4 uses row-vector multiplication (v * M), so GLM's column-major
        // layout maps directly onto System.Numerics.Matrix4x4's row-major memory layout!
        return new Matrix4x4(
            m[0], m[1], m[2], m[3],
            m[4], m[5], m[6], m[7],
            m[8], m[9], m[10], m[11],
            m[12], m[13], m[14], m[15]);
    }

    private void OnNativeLog(uint level, IntPtr messagePtr, IntPtr userData)
    {
        if (messagePtr == IntPtr.Zero)
        {
            return;
        }

        var message = Marshal.PtrToStringUTF8(messagePtr);
        if (string.IsNullOrEmpty(message))
        {
            return;
        }

        var prefix = (SnowEngineLogLevel)level switch
        {
            SnowEngineLogLevel.Error => "[Engine][Error] ",
            SnowEngineLogLevel.Warning => "[Engine][Warning] ",
            SnowEngineLogLevel.Trace => "[Engine][Trace] ",
            _ => "[Engine] "
        };

        LogMessage?.Invoke(prefix + message);
    }

    public void Dispose()
    {
        lock (_commandLock)
        {
            if (_disposed)
            {
                return;
            }

            _disposed = true;
            _acceptingCommands = false;
            _cts.Cancel();
            _commandSignal.Set();
        }

        var thread = _renderThread;
        bool joined = true;
        if (thread is not null && thread.IsAlive && Thread.CurrentThread != thread)
        {
            joined = thread.Join(TimeSpan.FromSeconds(5));
        }

        _renderThread = null;
        if (joined)
        {
            _cts.Dispose();
            _commandSignal.Dispose();
            _noActiveLeasesEvent.Dispose();
        }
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
