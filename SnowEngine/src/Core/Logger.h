#pragma once
#include <sstream>
#include <string>

namespace SnowEngine {
#define LOG_TRACE(message, ...)                                                \
    SnowEngine::Logger::LogTrace(SnowEngine::Logger::FormatMessage(            \
        std::string("[") + std::string(__FILE__) + ":" +                       \
            std::to_string(__LINE__) + "] " + std::string(message),            \
        ##__VA_ARGS__))

#define LOG_INFO(message, ...)                                                 \
    SnowEngine::Logger::LogInfo(SnowEngine::Logger::FormatMessage(             \
        std::string("[") + std::string(__FILE__) + ":" +                       \
            std::to_string(__LINE__) + "] " + std::string(message),            \
        ##__VA_ARGS__))

#define LOG_WARNING(message, ...)                                              \
    SnowEngine::Logger::LogWarning(SnowEngine::Logger::FormatMessage(          \
        std::string("[") + std::string(__FILE__) + ":" +                       \
            std::to_string(__LINE__) + "] " + std::string(message),            \
        ##__VA_ARGS__))

#define LOG_ERROR(message, ...)                                                \
    SnowEngine::Logger::LogError(SnowEngine::Logger::FormatMessage(            \
        std::string("[") + std::string(__FILE__) + ":" +                       \
            std::to_string(__LINE__) + "] " + std::string(message),            \
        ##__VA_ARGS__))

enum class LogLevel { Trace, Info, Warning, Error };

class Logger {
public:
    Logger() = delete;

    static void Init(const std::string &logFilePath);
    static void Shutdown();

    static void LogTrace(const std::string &message);
    static void LogInfo(const std::string &message);
    static void LogWarning(const std::string &message);
    static void LogError(const std::string &message);

    static std::string FormatMessage(const std::string &message) {
        return message;
    }

    template <typename T>
    static std::string FormatMessage(const std::string &message,
                                     const T &value) {
        std::string formatted = message;
        const std::string placeholder = "{0}";
        const size_t pos = formatted.find(placeholder);
        if (pos != std::string::npos) {
            formatted.replace(pos, placeholder.size(), ToString(value));
        }
        return formatted;
    }

private:
    static void Log(const std::string &message, LogLevel level);
    template <typename T> static std::string ToString(const T &value) {
        std::ostringstream oss;
        oss << value;
        return oss.str();
    }
    static std::string GetLogLevelString(LogLevel level);
    static std::string GetTimestamp();

    static std::ofstream sLogFile;
};
} // namespace SnowEngine