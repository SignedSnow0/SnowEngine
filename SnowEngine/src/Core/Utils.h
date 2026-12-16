#pragma once

#include <filesystem>

#include "Core/Types.h"

namespace SnowEngine {
/** Opens the OS file browser with the given asset selected. */
b8 RevealInExplorer(const std::filesystem::path &path);
} // namespace SnowEngine
