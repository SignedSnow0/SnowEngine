#pragma once

#include <string>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Lights.h"

namespace SnowEngine {
class Model;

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
    DirectionalLightComponent() : Index(static_cast<u32>(-1)) {}

    DirectionalLight Light;
    b8 Modified{false};

private:
    DirectionalLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class LightManager;
};

struct PointLightComponent {
    PointLightComponent() : Index(static_cast<u32>(-1)) {}

    PointLight Light;
    b8 Modified{false};

private:
    PointLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class LightManager;
};

struct SpotLightComponent {
    SpotLightComponent() : Index(static_cast<u32>(-1)) {}

    SpotLight Light;
    b8 Modified{false};

private:
    SpotLightComponent(u32 index) : Index(index) {}

    u32 Index;

    friend class LightManager;
};
} // namespace SnowEngine