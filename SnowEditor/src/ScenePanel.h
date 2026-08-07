#pragma once

#include <optional>

#include <SnowEngine.h>

#include "ComponentPanel.hpp"

namespace SnowEditor {
class ScenePanel {
public:
    ScenePanel() : mComponentPanel(&mSelectedEntity) {}

    void SetScene(SnowEngine::Scene *scene) { mScene = scene; }

    void Render();

private:
    SnowEngine::Scene *mScene{nullptr};
    std::optional<SnowEngine::Entity> mSelectedEntity;
    ComponentPanel mComponentPanel;
};
} // namespace SnowEditor