using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using SnowEditor.Engine.Interop;
using SnowEditor.Engine.Interop.EngineType;
using SnowEditor.Gui.Viewport;

namespace SnowEditor.Engine;

public enum EngineBackend
{
    Auto = 0,
    Vulkan = 1,
    D3D12 = 2,
}

/// <summary>
/// Owns the native engine on a dedicated worker thread and exposes completed
/// frames to the Avalonia viewport through the managed frame-source contract.
/// </summary>
public sealed class EngineHost : IFrameSource, IDisposable
{
    private const int MaxViewportDimension = 16384;
    private const int MaxPooledBuffers = 3;
    private static readonly TimeSpan FrameInterval = TimeSpan.FromMilliseconds(16);

    private readonly object _engineLock = new();
    private readonly object _resizeLock = new();
    private readonly object _bufferLock = new();
    private readonly Stack<byte[]> _freeBuffers = new();
    private readonly ManualResetEventSlim _stopEvent = new(false);
    private readonly ManualResetEventSlim _stoppedEvent = new(false);
    private readonly ManualResetEventSlim _startupEvent = new(false);
    private readonly Thread _worker;
    private readonly string _engineAssetsRoot;
    private readonly string _cacheRoot;
    private readonly int _initialWidth;
    private readonly int _initialHeight;

    private IntPtr _engine = IntPtr.Zero;
    private bool _hasPendingResize;
    private int _pendingWidth;
    private int _pendingHeight;
    private int _lastRequestedWidth;
    private int _lastRequestedHeight;
    private int _disposed;
    private Exception? _startupError;
    private Exception? _lastError;

    public EngineHost(
        string engineAssetsRoot,
        string cacheRoot,
        int initialWidth = 1280,
        int initialHeight = 720,
        uint framesInFlight = 2,
        EngineBackend backend = EngineBackend.Auto)
    {
        if (string.IsNullOrWhiteSpace(engineAssetsRoot))
        {
            throw new ArgumentException(
                "Engine assets root is required.",
                nameof(engineAssetsRoot));
        }
        if (string.IsNullOrWhiteSpace(cacheRoot))
        {
            throw new ArgumentException(
                "Cache root is required.",
                nameof(cacheRoot));
        }
        if (initialWidth is <= 0 or > MaxViewportDimension)
        {
            throw new ArgumentOutOfRangeException(nameof(initialWidth));
        }
        if (initialHeight is <= 0 or > MaxViewportDimension)
        {
            throw new ArgumentOutOfRangeException(nameof(initialHeight));
        }

        _engineAssetsRoot = engineAssetsRoot;
        _cacheRoot = cacheRoot;
        _initialWidth = initialWidth;
        _initialHeight = initialHeight;
        _framesInFlight = framesInFlight;
        _backend = backend == EngineBackend.Auto ? EngineBackend.Vulkan : backend;
        _lastRequestedWidth = initialWidth;
        _lastRequestedHeight = initialHeight;

        _worker = new Thread(WorkerMain)
        {
            IsBackground = true,
            Name = "SnowEngine",
        };
        _worker.Start();
    }

    private readonly uint _framesInFlight;
    private readonly EngineBackend _backend;

    public Exception? StartupError => Volatile.Read(ref _startupError);
    public Exception? LastError => Volatile.Read(ref _lastError);

    /// <summary>
    /// Waits until native engine creation has succeeded or failed. Returns
    /// false when <paramref name="timeout"/> elapses first.
    /// </summary>
    public bool WaitForStartup(TimeSpan timeout) => _startupEvent.Wait(timeout);

    public void RequestViewportSize(int width, int height)
    {
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(width);
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(height);

        width = Math.Clamp(width, 1, MaxViewportDimension);
        height = Math.Clamp(height, 1, MaxViewportDimension);

        if (Volatile.Read(ref _disposed) != 0)
        {
            return;
        }

        lock (_resizeLock)
        {
            if (width == _lastRequestedWidth && height == _lastRequestedHeight)
            {
                return;
            }

            _lastRequestedWidth = width;
            _lastRequestedHeight = height;
            _pendingWidth = width;
            _pendingHeight = height;
            _hasPendingResize = true;
        }
    }

    public FrameLease? TryAcquireFrame()
    {
        if (Volatile.Read(ref _disposed) != 0)
        {
            return null;
        }

        lock (_engineLock)
        {
            if (_engine == IntPtr.Zero)
            {
                return null;
            }

            var result = SnowEngineApi.EngineTryAcquireFrame(_engine, out FrameView view);

            Debug.WriteLine($"EngineTryAcquireFrame result: {result}");
            if (result == Result.NoFrame)
            {
                return null;
            }
            if (result != Result.Ok)
            {
                RecordError($"Frame acquisition failed: {result}");
                return null;
            }

            try
            {
                if (!TryValidateFrame(view, out var byteSize))
                {
                    RecordError("Native engine returned an invalid frame view.");
                    return null;
                }

                var buffer = RentBuffer(byteSize);
                Marshal.Copy(view.Data, buffer, 0, byteSize);
                return new FrameLease(
                    buffer,
                    checked((int)view.Width),
                    checked((int)view.Height),
                    checked((int)view.Stride),
                    () => ReturnBuffer(buffer, byteSize));
            }
            finally
            {
                var releaseResult =
                    SnowEngineApi.EngineReleaseFrame(_engine, ref view);
                if (releaseResult != Result.Ok)
                {
                    RecordError($"Frame release failed: {releaseResult}");
                }
            }
        }
    }

    public void Dispose()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
        {
            return;
        }

        _stopEvent.Set();

        var joined = true;
        if (Thread.CurrentThread != _worker)
        {
            joined = _worker.Join(TimeSpan.FromSeconds(2));
        }

        if (joined)
        {
            lock (_engineLock)
            {
                if (_engine != IntPtr.Zero)
                {
                    SnowEngineApi.EngineDestroy(_engine);
                    _engine = IntPtr.Zero;
                }
            }

            _stopEvent.Dispose();
            _stoppedEvent.Dispose();
            _startupEvent.Dispose();
        }

        lock (_bufferLock)
        {
            _freeBuffers.Clear();
        }

        GC.SuppressFinalize(this);
    }

    private void WorkerMain()
    {
        try
        {
            var engine = CreateNativeEngine();
            if (engine == IntPtr.Zero)
            {
                return;
            }

            lock (_engineLock)
            {
                _engine = engine;
            }

            var clock = Stopwatch.StartNew();
            var lastTimestamp = TimeSpan.Zero;

            while (!_stopEvent.IsSet)
            {
                var resize = TakePendingResize(out var width, out var height);

                var now = clock.Elapsed;
                float dt;
                if (lastTimestamp == TimeSpan.Zero)
                {
                    dt = 1.0f / 60.0f;
                }
                else
                {
                    dt = (float)(now - lastTimestamp).TotalSeconds;
                }
                lastTimestamp = now;

                if (!float.IsFinite(dt) || dt < 0.0f)
                {
                    dt = 1.0f / 60.0f;
                }
                dt = Math.Min(dt, 0.1f);

                lock (_engineLock)
                {
                    if (_engine == IntPtr.Zero)
                    {
                        break;
                    }

                    if (resize)
                    {
                        var resizeResult = SnowEngineApi.EngineSetViewport(
                            _engine,
                            (uint)width,
                            (uint)height);
                        if (resizeResult != Result.Ok)
                        {
                            RecordError(
                                $"Viewport resize failed: {resizeResult}");
                        }
                    }

                    var stepResult = SnowEngineApi.EngineStep(_engine, dt);
                    if (stepResult != Result.Ok)
                    {
                        RecordError($"Engine step failed: {stepResult}");
                        break;
                    }
                }

                _stopEvent.Wait(FrameInterval);
            }
        }
        catch (Exception exception)
        {
            if (Volatile.Read(ref _startupError) is null)
            {
                Interlocked.CompareExchange(
                    ref _startupError,
                    exception,
                    null);
            }
            Debug.WriteLine($"SnowEngine worker failed: {exception}");
        }
        finally
        {
            lock (_engineLock)
            {
                if (_engine != IntPtr.Zero)
                {
                    SnowEngineApi.EngineDestroy(_engine);
                    _engine = IntPtr.Zero;
                }
            }

            _stoppedEvent.Set();
        }
    }

    private IntPtr CreateNativeEngine()
    {
        var config = new EngineConfig
        {

            StructSize = (uint)Marshal.SizeOf<EngineConfig>(),
            ApiVersion = SnowEngineApi.ApiVersion,
            Backend = (uint)_backend,
            FramesInFlight = _framesInFlight,
            InitialWidth = (uint)_initialWidth,
            InitialHeight = (uint)_initialHeight,
            Flags = 0,
            EngineAssetsRoot =
                Marshal.StringToCoTaskMemUTF8(_engineAssetsRoot),
            CacheRoot = Marshal.StringToCoTaskMemUTF8(_cacheRoot)

        };

        try
        {
            var result = SnowEngineApi.EngineCreate(ref config, out var engine);
            if (result != Result.Ok)
            {
                throw new InvalidOperationException(
                    $"Failed to create native engine: {result}");
            }
            return engine;
        }
        catch (Exception exception)
        {
            Interlocked.CompareExchange(
                ref _startupError,
                exception,
                null);
            Debug.WriteLine($"SnowEngine startup failed: {exception}");
            return IntPtr.Zero;
        }
        finally
        {
            Marshal.FreeCoTaskMem(config.EngineAssetsRoot);
            Marshal.FreeCoTaskMem(config.CacheRoot);
            _startupEvent.Set();
        }
    }

    private bool TakePendingResize(out int width, out int height)
    {
        lock (_resizeLock)
        {
            if (!_hasPendingResize)
            {
                width = 0;
                height = 0;
                return false;
            }

            width = _pendingWidth;
            height = _pendingHeight;
            _hasPendingResize = false;
            return true;
        }
    }

    private byte[] RentBuffer(int byteSize)
    {
        lock (_bufferLock)
        {
            while (_freeBuffers.Count > 0)
            {
                var candidate = _freeBuffers.Pop();
                if (candidate.Length == byteSize)
                {
                    return candidate;
                }
            }
        }

        return new byte[byteSize];
    }

    private void ReturnBuffer(byte[] buffer, int byteSize)
    {
        if (buffer.Length != byteSize)
        {
            return;
        }

        lock (_bufferLock)
        {
            if (Volatile.Read(ref _disposed) == 0 &&
                _freeBuffers.Count < MaxPooledBuffers)
            {
                _freeBuffers.Push(buffer);
            }
        }
    }

    private static bool TryValidateFrame(FrameView view, out int byteSize)
    {
        byteSize = 0;

        if (view.Format != (uint)PixelFormat.Rgba8Unorm ||
            view.Width == 0 ||
            view.Height == 0 ||
            view.Width > MaxViewportDimension ||
            view.Height > MaxViewportDimension ||
            view.Data == IntPtr.Zero)
        {
            return false;
        }

        var minimumStride = (ulong)view.Width * 4u;
        if (view.Stride < minimumStride)
        {
            return false;
        }

        var requiredSize = (ulong)view.Stride * view.Height;
        if (view.DataSize < requiredSize || requiredSize > int.MaxValue)
        {
            return false;
        }

        byteSize = (int)requiredSize;
        return true;
    }

    private void RecordError(string message)
    {
        var exception = new InvalidOperationException(message);
        Interlocked.CompareExchange(ref _lastError, exception, null);
        Debug.WriteLine(message);
    }
}
