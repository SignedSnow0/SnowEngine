#include "Logger.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>

namespace SnowEngine {
std::ofstream Logger::sLogFile;

void Logger::Init(const std::string &logFilePath) {
    sLogFile.open(logFilePath, std::ios_base::out);
}

void Logger::Shutdown() {
    if (sLogFile.is_open()) {
        sLogFile.close();
    }
}

void Logger::LogTrace(const std::string &message) {
    Log(message, LogLevel::Trace);
}

void Logger::LogInfo(const std::string &message) {
    Log(message, LogLevel::Info);
}

void Logger::LogWarning(const std::string &message) {
    Log(message, LogLevel::Warning);
}

void Logger::LogError(const std::string &message) {
    Log(message, LogLevel::Error);
}

void Logger::Log(const std::string &message, LogLevel level) {
    std::string logMessage = "[" + GetTimestamp() + "] [" +
                             GetLogLevelString(level) + "] " + message;

    if (level == LogLevel::Error) {
        std::cerr << logMessage << std::endl;
    } else {
        std::cout << logMessage << std::endl;
    }

    if (sLogFile.is_open()) {
        sLogFile << logMessage << std::endl;
    } else {
        std::cerr << "Failed to write to log file" << std::endl;
    }
}

std::string Logger::GetLogLevelString(LogLevel level) {
    switch (level) {
    case LogLevel::Trace:
        return "Trace";
    case LogLevel::Info:
        return "Info";
    case LogLevel::Warning:
        return "Warning";
    case LogLevel::Error:
        return "Error";
    default:
        return "UNKNOWN";
    }
}

std::string Logger::GetTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm *localTime = std::localtime(&nowTime);

    std::ostringstream oss;
    oss << std::put_time(localTime, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}
} // namespace SnowEngine