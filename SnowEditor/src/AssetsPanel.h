#pragma once

#include <filesystem>
#include <optional>

#include <SnowEngine.h>

namespace SnowEditor {
class AssetsPanel {
public:
    void SetRootDirectory(const std::filesystem::path &directory) {
        mRootDirectory = directory;
        mCurrentDirectory = directory;
    }

    void Render();

private:
    std::optional<std::filesystem::path> mRootDirectory;
    std::filesystem::path mCurrentDirectory;
};
} // namespace SnowEditor