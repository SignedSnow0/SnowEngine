#include "Core/EnginePaths.h"

#include <mutex>

namespace SnowEngine {
namespace {
struct EnginePathState {
    std::mutex Mutex;
    std::filesystem::path EngineAssetsRoot;
    std::filesystem::path CacheRoot;
    std::filesystem::path ProjectRoot;
};

EnginePathState &State() {
    static EnginePathState s;
    return s;
}

std::filesystem::path NormalizeDirectory(const std::filesystem::path &path) {
    if (path.empty()) {
        return {};
    }
    std::filesystem::path normalized = path.lexically_normal();
    if (!normalized.has_filename()) {
        normalized = normalized.parent_path();
    }
    return normalized;
}

bool StartsWithCaseSensitive(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() &&
           text.substr(0, prefix.size()) == prefix;
}
} // namespace

void EnginePaths::SetEngineAssetsRoot(const std::filesystem::path &assetsRoot) {
    std::lock_guard<std::mutex> lock(State().Mutex);
    State().EngineAssetsRoot = NormalizeDirectory(assetsRoot);

    if (State().CacheRoot.empty() && !State().EngineAssetsRoot.empty()) {
        // Default cache lives alongside the engine/repo root (`.snow/cache`),
        // matching the historical layout without relying on process CWD.
        const std::filesystem::path engineDir =
            State().EngineAssetsRoot.parent_path();
        const std::filesystem::path repoRoot = engineDir.parent_path();
        if (!repoRoot.empty()) {
            State().CacheRoot = repoRoot / ".snow" / "cache";
        } else {
            State().CacheRoot = engineDir / ".snow" / "cache";
        }
    }
}

void EnginePaths::SetCacheRoot(const std::filesystem::path &cacheRoot) {
    std::lock_guard<std::mutex> lock(State().Mutex);
    State().CacheRoot = NormalizeDirectory(cacheRoot);
}

void EnginePaths::SetProjectRoot(const std::filesystem::path &projectRoot) {
    std::lock_guard<std::mutex> lock(State().Mutex);
    State().ProjectRoot = NormalizeDirectory(projectRoot);
}

std::filesystem::path EnginePaths::GetEngineAssetsRoot() {
    std::lock_guard<std::mutex> lock(State().Mutex);
    return State().EngineAssetsRoot;
}

std::filesystem::path EnginePaths::GetCacheRoot() {
    std::lock_guard<std::mutex> lock(State().Mutex);
    return State().CacheRoot;
}

std::filesystem::path EnginePaths::GetProjectRoot() {
    std::lock_guard<std::mutex> lock(State().Mutex);
    return State().ProjectRoot;
}

std::filesystem::path
EnginePaths::Resolve(std::string_view virtualOrNativePath) {
    if (virtualOrNativePath.empty()) {
        return {};
    }

    std::filesystem::path engineRoot;
    std::filesystem::path cacheRoot;
    std::filesystem::path projectRoot;
    {
        std::lock_guard<std::mutex> lock(State().Mutex);
        engineRoot = State().EngineAssetsRoot;
        cacheRoot = State().CacheRoot;
        projectRoot = State().ProjectRoot;
    }

    if (StartsWithCaseSensitive(virtualOrNativePath, "engine://")) {
        const std::string_view rel = virtualOrNativePath.substr(9);
        if (!engineRoot.empty()) {
            return (engineRoot / std::filesystem::path(rel)).lexically_normal();
        }
        return (std::filesystem::path("SnowEngine/assets") /
                std::filesystem::path(rel))
            .lexically_normal();
    }

    if (StartsWithCaseSensitive(virtualOrNativePath, "project://")) {
        const std::string_view rel = virtualOrNativePath.substr(10);
        if (!projectRoot.empty()) {
            return (projectRoot / std::filesystem::path(rel))
                .lexically_normal();
        }
        return std::filesystem::path(rel).lexically_normal();
    }

    if (StartsWithCaseSensitive(virtualOrNativePath, "cache://")) {
        const std::string_view rel = virtualOrNativePath.substr(8);
        if (!cacheRoot.empty()) {
            return (cacheRoot / std::filesystem::path(rel)).lexically_normal();
        }
        return (std::filesystem::path(".snow/cache") /
                std::filesystem::path(rel))
            .lexically_normal();
    }

    // Legacy compatibility for built-in paths like
    // "SnowEngine/assets/shaders/...".
    constexpr std::string_view kLegacyPrefix = "SnowEngine/assets/";
    constexpr std::string_view kLegacyPrefixBackslash = "SnowEngine\\assets\\";
    if (!engineRoot.empty()) {
        if (StartsWithCaseSensitive(virtualOrNativePath, kLegacyPrefix)) {
            return (engineRoot /
                    std::filesystem::path(
                        virtualOrNativePath.substr(kLegacyPrefix.size())))
                .lexically_normal();
        }
        if (StartsWithCaseSensitive(virtualOrNativePath,
                                    kLegacyPrefixBackslash)) {
            return (engineRoot /
                    std::filesystem::path(virtualOrNativePath.substr(
                        kLegacyPrefixBackslash.size())))
                .lexically_normal();
        }
    }

    return std::filesystem::path(virtualOrNativePath);
}

std::filesystem::path
EnginePaths::ResolvePath(const std::filesystem::path &path) {
    if (path.empty()) {
        return {};
    }
    const std::string generic = path.generic_string();
    return Resolve(std::string_view(generic));
}

void EnginePaths::Reset() {
    std::lock_guard<std::mutex> lock(State().Mutex);
    State().EngineAssetsRoot.clear();
    State().CacheRoot.clear();
    State().ProjectRoot.clear();
}
} // namespace SnowEngine
