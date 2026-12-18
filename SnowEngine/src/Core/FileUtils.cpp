#include "FileUtils.h"

#include <fstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace SnowEngine {
b8 WriteFileAtomic(const std::filesystem::path &path, const void *data,
                   size_t byteSize) {
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    auto tmpPath = path;
    tmpPath += ".tmp";

    {
        std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            return false;
        }
        file.write(reinterpret_cast<const char *>(data),
                   static_cast<std::streamsize>(byteSize));
        file.flush();
        file.close();
        if (!file.good()) {
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }

#ifdef _WIN32
    if (!MoveFileExW(tmpPath.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    return true;
#else
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    return true;
#endif
}

b8 WriteTextFileAtomic(const std::filesystem::path &path,
                       const std::string &text) {
    return WriteFileAtomic(path, text.data(), text.size());
}

u64 HashFile(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return 0;
    }

    constexpr u64 kOffset = 14695981039346656037ull;
    constexpr u64 kPrime = 1099511628211ull;

    u64 hash = kOffset;
    char buffer[8192];
    while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
        const std::streamsize count = file.gcount();
        for (std::streamsize i = 0; i < count; ++i) {
            hash ^= static_cast<u8>(buffer[i]);
            hash *= kPrime;
        }
    }

    return hash;
}
} // namespace SnowEngine
