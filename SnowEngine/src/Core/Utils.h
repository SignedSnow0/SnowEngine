#pragma once

#include <string>

namespace SnowEngine {
bool OpenFileDialog(std::string &outPath, const char *filter = nullptr,
                    const char *defaultPath = nullptr);
bool OpenFolderDialog(std::string &outPath, const char *filter = nullptr,
                      const char *defaultPath = nullptr);
bool OpenSaveDialog(std::string &outPath, const char *filter = nullptr,
                    const char *defaultPath = nullptr);
} // namespace SnowEngine