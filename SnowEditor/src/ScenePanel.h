#pragma once

#include <optional>

#include <SnowEngine.h>

#include "ComponentPanel.hpp"

namespace SnowEditor {
class ScenePanel {
public:
    ScenePanel() : mComponentPanel(&mSelectedEntity) {}

    void Render();

private:
    std::optional<SnowEngine::Entity> mSelectedEntity;
    ComponentPanel mComponentPanel;
};
} // namespace SnowEditor