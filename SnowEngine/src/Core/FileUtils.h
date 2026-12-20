#pragma once

#include <filesystem>
#include <string>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Writes data through a temporary file and renames it in place, so
 * readers never observe a partially written manifest.
 *
 * @param path The destination file path.
 * @param data Pointer to the bytes to write.
 * @param byteSize The number of bytes to write.
 * @return b8 True if the file was written successfully.
 */
b8 WriteFileAtomic(const std::filesystem::path &path, const void *data,
                   size_t byteSize);

/**
 * @brief Atomically writes a text file through a temporary file.
 *
 * @param path The destination file path.
 * @param text The text content to write.
 * @return b8 True if the file was written successfully.
 */
b8 WriteTextFileAtomic(const std::filesystem::path &path,
                       const std::string &text);

/**
 * @brief Computes the FNV-1a hash of a file's contents.
 *
 * @param path The file path to hash.
 * @return u64 The content hash, or 0 if the file cannot be read.
 */
u64 HashFile(const std::filesystem::path &path);
} // namespace SnowEngine
