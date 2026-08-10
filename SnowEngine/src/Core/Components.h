#pragma once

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
    ModelComponent(Model *model) : Model(model) {};

    Model *Model;
};

struct MaterialComponent {
    MaterialComponent(Material *material) : Material(material) {};

    Material *Material;
};
} // namespace SnowEngine