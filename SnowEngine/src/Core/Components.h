#pragma once

#include <memory>
#include <string>

#include <glm/glm.hpp>

#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "Graphics/Model.h"

namespace SnowEngine {
struct TagComponent {
    std::string Tag;
};

struct TransformComponent {
    glm::vec3 Position{0.0f, 0.0f, 0.0f};
    glm::vec3 Rotation{0.0f, 0.0f, 0.0f};
    glm::vec3 Scale{1.0f, 1.0f, 1.0f};

    glm::mat4 Model() const;
};

struct ModelComponent {
    ModelComponent(Asset<Model> model, const std::string &path)
        : Model(model), Path(path) {};

    Asset<Model> Model;
    std::string Path;
};
} // namespace SnowEngine