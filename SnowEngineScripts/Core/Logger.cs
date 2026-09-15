using System.Text;
using System.Runtime.InteropServices;
using System.Runtime.CompilerServices;

namespace SnowEngine.Core;

public enum LogLevel
{
    Trace,
    Info,
    Warning,
    Error
}

public static unsafe class Logger
{
    public static void Log(string message, LogLevel level, string file, int line)
    {
        string formatted = $"[{file}:{line}] {message}";
        byte[] utf8Bytes = Encoding.UTF8.GetBytes(formatted + "\0");

        fixed (byte* pMessage = utf8Bytes)
        {
            switch (level)
            {
                case LogLevel.Trace:
                    _logTrace(pMessage);
                    break;
                case LogLevel.Info:
                    _logInfo(pMessage);
                    break;
                case LogLevel.Warning:
                    _logWarning(pMessage);
                    break;
                case LogLevel.Error:
                    _logError(pMessage);
                    break;
            }
        }
    }

    public static void LogTrace(string message, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        Log(message, LogLevel.Trace, file, line);
    }

    public static void LogInfo(string message, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        Log(message, LogLevel.Info, file, line);
    }

    public static void LogWarning(string message, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        Log(message, LogLevel.Warning, file, line);
    }

    public static void LogError(string message, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        Log(message, LogLevel.Error, file, line);
    }

    [UnmanagedCallersOnly]
    public static void SetLogTraceFunction(delegate* unmanaged<byte*, void> logTraceFunction)
    {
        _logTrace = logTraceFunction;
    }

    [UnmanagedCallersOnly]
    public static void SetLogInfoFunction(delegate* unmanaged<byte*, void> logInfoFunction)
    {
        _logInfo = logInfoFunction;
    }

    [UnmanagedCallersOnly]
    public static void SetLogWarningFunction(delegate* unmanaged<byte*, void> logWarningFunction)
    {
        _logWarning = logWarningFunction;
    }

    [UnmanagedCallersOnly]
    public static void SetLogErrorFunction(delegate* unmanaged<byte*, void> logErrorFunction)
    {
        _logError = logErrorFunction;
    }

    private static delegate* unmanaged<byte*, void> _logTrace;
    private static delegate* unmanaged<byte*, void> _logInfo;
    private static delegate* unmanaged<byte*, void> _logWarning;
    private static delegate* unmanaged<byte*, void> _logError;
}
