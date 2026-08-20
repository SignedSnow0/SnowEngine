#pragma once

#include <string>

#include "Core/Types.h"

namespace SnowEngine {
b8 OpenFileDialog(std::string &outPath, const char *filter = nullptr,
                  const char *defaultPath = nullptr);
b8 OpenFolderDialog(std::string &outPath, const char *filter = nullptr,
                    const char *defaultPath = nullptr);
b8 OpenSaveDialog(std::string &outPath, const char *filter = nullptr,
                  const char *defaultPath = nullptr);
} // namespace SnowEngine