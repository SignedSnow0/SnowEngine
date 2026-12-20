using System.Runtime.InteropServices;

namespace SnowEditor.Engine;

/// <summary>
/// Minimal in-application RenderDoc API bridge. SnowEngine renders offscreen
/// without a swapchain/present, so RenderDoc cannot detect frame boundaries on
/// its own; the render thread explicitly brackets frames with the RenderDoc
/// Start/EndFrameCapture calls when the editor was launched under RenderDoc.
/// </summary>
internal static class RenderDocCapture
{
    // eRENDERDOC_API_Version_1_1_2. The capture entry points live in the stable
    // prefix of the API struct, so newer RenderDoc versions remain compatible.
    private const int ApiVersion = 10102;

    private static readonly object InitLock = new();
    private static bool _initialized;
    private static StartCaptureDelegate? _startCapture;
    private static EndCaptureDelegate? _endCapture;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int GetApiDelegate(int version, out IntPtr apiPointers);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void StartCaptureDelegate(IntPtr device, IntPtr window);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate uint EndCaptureDelegate(IntPtr device, IntPtr window);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void SetCaptureKeysDelegate(IntPtr keys, int numKeys);

    [StructLayout(LayoutKind.Sequential)]
    private struct RenderDocApi
    {
        public IntPtr GetAPIVersion;
        public IntPtr SetCaptureOptionU32;
        public IntPtr SetCaptureOptionF32;
        public IntPtr GetCaptureOptionU32;
        public IntPtr GetCaptureOptionF32;
        public IntPtr SetFocusToggleKeys;
        public IntPtr SetCaptureKeys;
        public IntPtr GetOverlayBits;
        public IntPtr MaskOverlayBits;
        public IntPtr RemoveHooks;
        public IntPtr UnloadCrashHandler;
        public IntPtr SetCaptureFilePathTemplate;
        public IntPtr GetCaptureFilePathTemplate;
        public IntPtr GetNumCaptures;
        public IntPtr GetCapture;
        public IntPtr TriggerCapture;
        public IntPtr IsTargetControlConnected;
        public IntPtr LaunchReplayUI;
        public IntPtr SetActiveWindow;
        public IntPtr StartFrameCapture;
        public IntPtr IsFrameCapturing;
        public IntPtr EndFrameCapture;
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr GetModuleHandleW(string lpModuleName);

    /// <summary>
    /// True when RenderDoc's DLL is already loaded in this process. Used early
    /// during startup (before Avalonia initialises) to select a UI rendering
    /// path that is compatible with RenderDoc's graphics API hooks.
    /// </summary>
    public static bool IsInjected
    {
        get
        {
            try
            {
                return GetRenderDocModule() != IntPtr.Zero;
            }
            catch
            {
                return false;
            }
        }
    }

    public static bool IsAvailable
    {
        get
        {
            EnsureInitialized();
            return _startCapture is not null && _endCapture is not null;
        }
    }

    public static void Initialize()
    {
        EnsureInitialized();
    }

    public static bool BeginCapture()
    {
        EnsureInitialized();
        if (_startCapture is null)
        {
            return false;
        }

        try
        {
            // Passing null for device and window matches the single headless
            // Vulkan renderer in this process.
            _startCapture(IntPtr.Zero, IntPtr.Zero);
            return true;
        }
        catch
        {
            return false;
        }
    }

    public static bool EndCapture()
    {
        if (_endCapture is null)
        {
            return false;
        }

        try
        {
            return _endCapture(IntPtr.Zero, IntPtr.Zero) != 0;
        }
        catch
        {
            return false;
        }
    }

    private static void EnsureInitialized()
    {
        if (_initialized)
        {
            return;
        }

        lock (InitLock)
        {
            if (_initialized)
            {
                return;
            }

            _initialized = true;
            try
            {
                var module = GetRenderDocModule();
                if (module == IntPtr.Zero)
                {
                    return;
                }

                if (!NativeLibrary.TryGetExport(module, "RENDERDOC_GetAPI", out var getApiAddress))
                {
                    return;
                }

                var getApi = Marshal.GetDelegateForFunctionPointer<GetApiDelegate>(getApiAddress);
                if (getApi(ApiVersion, out var apiPointer) != 1 || apiPointer == IntPtr.Zero)
                {
                    return;
                }

                var api = Marshal.PtrToStructure<RenderDocApi>(apiPointer);
                if (api.StartFrameCapture == IntPtr.Zero || api.EndFrameCapture == IntPtr.Zero)
                {
                    return;
                }

                _startCapture = Marshal.GetDelegateForFunctionPointer<StartCaptureDelegate>(
                    api.StartFrameCapture);
                _endCapture = Marshal.GetDelegateForFunctionPointer<EndCaptureDelegate>(
                    api.EndFrameCapture);

                // The editor handles F12 itself and brackets the engine frame
                // explicitly. Disable RenderDoc's built-in trigger so it cannot
                // try to capture the same keypress using a missing swapchain
                // frame boundary.
                if (api.SetCaptureKeys != IntPtr.Zero)
                {
                    var setCaptureKeys = Marshal.GetDelegateForFunctionPointer<SetCaptureKeysDelegate>(
                        api.SetCaptureKeys);
                    setCaptureKeys(IntPtr.Zero, 0);
                }
            }
            catch
            {
                _startCapture = null;
                _endCapture = null;
            }
        }
    }

    private static IntPtr GetRenderDocModule()
    {
        if (OperatingSystem.IsWindows())
        {
            return GetModuleHandleW("renderdoc.dll");
        }

        return NativeLibrary.TryLoad("librenderdoc.so", out var handle) ? handle : IntPtr.Zero;
    }
}
