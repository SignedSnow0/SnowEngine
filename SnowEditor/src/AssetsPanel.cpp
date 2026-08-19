#include "AssetsPanel.h"

#include <Controls.h>
#include <Icons.h>

std::vector<std::filesystem::path>
DirectoriesBetween(const std::filesystem::path &root,
                   const std::filesystem::path &current) {
    std::vector<std::filesystem::path> directories;
    for (std::filesystem::path p = current; !p.empty(); p = p.parent_path()) {
        if (!p.filename().empty()) {
            directories.push_back(p);
        }

        if (p == root) {
            break;
        }
    }

    std::reverse(directories.begin(), directories.end());
    return directories;
}

namespace SnowEditor {
void AssetsPanel::Render() {
    if (ImGui::Begin("Assets")) {
        if (!mRootDirectory.has_value()) {
            ImGui::End();
            return;
        }

        for (const auto &directory :
             DirectoriesBetween(mRootDirectory.value(), mCurrentDirectory)) {
            if (ImGui::Button(directory.filename().string().c_str())) {
                mCurrentDirectory = directory;
            }
            if (directory != mCurrentDirectory) {
                ImGui::SameLine();
                ImGui::Text(ICON_CI_CHEVRON_RIGHT);
                ImGui::SameLine();
            }
        }

        ImGui::Separator();

        uint32_t itemsPerRow = (ImGui::GetContentRegionAvail().x +
                                ImGui::GetStyle().ItemSpacing.x) /
                               128.0f;
        uint32_t itemIndex = 0;
        for (const auto &entry :
             std::filesystem::directory_iterator(mCurrentDirectory)) {
            if (entry.is_directory()) {
                if (Controls::VerticalIconButton(
                        entry.path().filename().string().c_str(),
                        ICON_CI_FOLDER, ImVec2(128, 128), ImVec2(64, 64))) {
                    mCurrentDirectory = entry.path();
                }

                itemIndex++;
                if (itemIndex % itemsPerRow == 0) {
                    ImGui::NewLine();
                } else {
                    ImGui::SameLine();
                }
            } else {
                if (Controls::VerticalIconButton(
                        entry.path().filename().string().c_str(), ICON_CI_FILE,
                        ImVec2(128, 128), ImVec2(64, 64))) {
                }

                itemIndex++;
                if (itemIndex % itemsPerRow == 0) {
                    ImGui::NewLine();
                } else {
                    ImGui::SameLine();
                }
            }
        }
    }
    ImGui::End();
}
} // namespace SnowEditor