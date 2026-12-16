#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

#include "Core/Types.h"

namespace SnowEngine {
/** Writes data through a temporary file and renames it in place, so readers
 *  never observe a partially written manifest. */
b8 WriteFileAtomic(const std::filesystem::path &path, const void *data,
                   size_t byteSize);

b8 WriteTextFileAtomic(const std::filesystem::path &path,
                       const std::string &text);

/** FNV-1a hash of the file contents. Returns 0 if the file cannot be read. */
u64 HashFile(const std::filesystem::path &path);
} // namespace SnowEngine
