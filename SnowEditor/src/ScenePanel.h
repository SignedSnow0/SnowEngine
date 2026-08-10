#pragma once

#include <optional>

#include <SnowEngine.h>

#include "ComponentPanel.hpp"

namespace SnowEditor {
class ScenePanel {
public:
    ScenePanel() : mComponentPanel(&mSelectedEntity) {}

    void SetScene(std::shared_ptr<SnowEngine::Scene> scene) { mScene = scene; }

    void Render();

private:
    std::shared_ptr<SnowEngine::Scene> mScene{nullptr};
    std::optional<SnowEngine::Entity> mSelectedEntity;
    ComponentPanel mComponentPanel;
};
} // namespace SnowEditor