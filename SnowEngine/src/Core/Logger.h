#pragma once

#include <format>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace SnowEngine {
#define LOG_TRACE(...)                                                         \
    ::SnowEngine::Logger::LogTrace(                                            \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

#define LOG_INFO(...)                                                          \
    ::SnowEngine::Logger::LogInfo(                                             \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

#define LOG_WARNING(...)                                                       \
    ::SnowEngine::Logger::LogWarning(                                          \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

#define LOG_ERROR(...)                                                         \
    ::SnowEngine::Logger::LogError(                                            \
        ::std::string("[") + ::std::string(__FILE__) + ":" +                   \
        ::std::to_string(__LINE__) + "] " + ::std::format(__VA_ARGS__))

enum class LogLevel { Trace, Info, Warning, Error };

class Logger {
public:
    using LogCallback = std::function<void(LogLevel, const std::string &)>;

    Logger() = delete;

    static void Init(const std::string &logFilePath);
    static void Shutdown();
    static void SetCallback(LogCallback callback);

    static void LogTrace(const std::string &message);
    static void LogInfo(const std::string &message);
    static void LogWarning(const std::string &message);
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