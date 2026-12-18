#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace SnowEngine {
/**
 * @brief Explicit virtual path mount registry replacing process-wide CWD
 * mutation (`std::filesystem::current_path`).
 *
 * Supported schemes and legacy prefixes:
 * - `engine://...`          -> `<EngineAssetsRoot>/...`
 * - `project://...`         -> `<ProjectRoot>/...`
 * - `cache://...`           -> `<CacheRoot>/...`
 * - `SnowEngine/assets/...` -> `<EngineAssetsRoot>/...` (legacy compatibility)
 */
class EnginePaths {
public:
    /** Sets the engine assets directory (e.g. `<repo>/SnowEngine/assets`).
     *  Automatically derives a default cache directory if none was set yet. */
    static void SetEngineAssetsRoot(const std::filesystem::path &assetsRoot);

    /** Sets the cache root directory (e.g. `<repo>/.snow/cache`). */
    static void SetCacheRoot(const std::filesystem::path &cacheRoot);

    /** Sets the active project root directory (empty when no project is open). */
    static void SetProjectRoot(const std::filesystem::path &projectRoot);

    static std::filesystem::path GetEngineAssetsRoot();
    static std::filesystem::path GetCacheRoot();
    static std::filesystem::path GetProjectRoot();

    /** Resolves virtual schemes (`engine://`, `project://`, `cache://`) and
     *  legacy `SnowEngine/assets/...` paths to a concrete filesystem path.
     *  Already-absolute paths and plain relative paths pass through cleanly. */
    static std::filesystem::path Resolve(std::string_view virtualOrNativePath);
    static std::filesystem::path ResolvePath(const std::filesystem::path &path);

    /** Resets all configured roots (called on application shutdown). */
    static void Reset();
};
} // namespace SnowEngine
