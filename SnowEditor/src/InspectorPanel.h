#pragma once

#include <optional>

#include <SnowEngine.h>

namespace SnowEditor {
class InspectorPanel {
public:
    void Render(const std::optional<SnowEngine::Entity> &selectedEntity);

private:
};
} // namespace SnowEditor