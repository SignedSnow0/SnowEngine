#pragma once

#include <memory>
#include <string>

#include <glm/glm.hpp>

#include "Core/Types.h"
#include "Graphics/Lights.h"
#include "Graphics/Model.h"

namespace SnowEngine {
struct TagComponent {
    std::string Tag;
};

struct TransformComponent {
    vec3 Position{0.0f, 0.0f, 0.0f};
    vec3 Rotation{0.0f, 0.0f, 0.0f};
    vec3 Scale{1.0f, 1.0f, 1.0f};

    mat4 Model() const;
    vec3 Direction() const;
};

struct ModelComponent {
    ModelComponent(Asset<Model> model, const std::string &path)
        : Model(model), Path(path) {};

    Asset<Model> Model;
    std::string Path;
};

struct DirectionalLightComponent {
    DirectionalLight Light;
    b8 Modified{false};

private:
    DirectionalLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class Graphics;
};

struct PointLightComponent {
    PointLight Light;
    b8 Modified{false};

private:
    PointLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class Graphics;
};

struct SpotLightComponent {
    SpotLight Light;
    b8 Modified{false};

private:
    SpotLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class Graphics;
};
} // namespace SnowEngine