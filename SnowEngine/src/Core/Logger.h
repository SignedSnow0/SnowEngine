#pragma once

#include <format>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace SnowEngine {
/// Logs a trace message, prefixed with the source file and line.
#define LOG_TRACE(...)                                                         \
    ::SnowEngine::Logger::LogTrace(                                            \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

/// Logs an informational message, prefixed with the source file and line.
#define LOG_INFO(...)                                                          \
    ::SnowEngine::Logger::LogInfo(                                             \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

/// Logs a warning message, prefixed with the source file and line.
#define LOG_WARNING(...)                                                       \
    ::SnowEngine::Logger::LogWarning(                                          \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

/// Logs an error message, prefixed with the source file and line.
#define LOG_ERROR(...)                                                         \
    ::SnowEngine::Logger::LogError(                                            \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

/// Severity level of a log message.
enum class LogLevel { Trace, Info, Warning, Error };

/**
 * @brief Global logging facility that writes formatted messages to a log file
 * and forwards them to an optional callback.
 */
class Logger {
public:
    /// Callback type invoked for every logged message with its level.
    using LogCallback = std::function<void(LogLevel, const std::string &)>;

    /** @brief Non-instantiable; use the static logger methods. */
    Logger() = delete;

    /**
     * @brief Initializes the logger and opens the log file.
     *
     * @param logFilePath The path to the log file to write to.
     */
    static void Init(const std::string &logFilePath);
    /**
     * @brief Flushes and closes the log file.
     */
    static void Shutdown();
    /**
     * @brief Sets a callback that receives every logged message.
     *
     * @param callback The callback to invoke, or nullptr to clear it.
     */
    static void SetCallback(LogCallback callback);

    /**
     * @brief Logs a trace-level message.
     *
     * @param message The message to log.
     */
    static void LogTrace(const std::string &message);
    /**
     * @brief Logs an info-level message.
     *
     * @param message The message to log.
     */
    static void LogInfo(const std::string &message);
    /**
     * @brief Logs a warning-level message.
     *
     * @param message The message to log.
     */
    static void LogWarning(const std::string &message);
    /**
     * @brief Logs an error-level message.
     *
     * @param message The message to log.
     */
    static void LogError(const std::string &message);

private:
    static void Log(const std::string &message, LogLevel level);

    static std::string GetLogLevelString(LogLevel level);
    static std::string GetTimestamp();

    static std::ofstream sLogFile;
    static std::mutex sMutex;
    static LogCallback sCallback;
};
} // namespace SnowEngine
