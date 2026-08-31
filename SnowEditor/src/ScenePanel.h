#pragma once

#include <optional>

#include <SnowEngine.h>

namespace SnowEditor {
class ScenePanel {
public:
    void Render();

    const std::optional<SnowEngine::Entity> &GetSelectedEntity() const {
        return mSelectedEntity;
    }

private:
    std::optional<SnowEngine::Entity> mSelectedEntity;
};
} // namespace SnowEditor