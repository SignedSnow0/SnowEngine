#pragma once

#include <filesystem>
#include <string>

#include "Core/Types.h"

namespace SnowEngine {
b8 OpenFileDialog(std::string &outPath, const char *filter = nullptr,
                  const char *defaultPath = nullptr);
b8 OpenFolderDialog(std::string &outPath, const char *filter = nullptr,
                    const char *defaultPath = nullptr);
b8 OpenSaveDialog(std::string &outPath, const char *filter = nullptr,
                  const char *defaultPath = nullptr);

/** Opens the OS file browser with the given asset selected. */
b8 RevealInExplorer(const std::filesystem::path &path);
} // namespace SnowEngine