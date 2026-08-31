#include "Components.h"

#include <glm/gtc/matrix_transform.hpp>

namespace SnowEngine {
mat4 TransformComponent::Model() const {
    mat4 model = glm::translate(glm::mat4(1.0f), Position);
    model = glm::rotate(model, glm::radians(Rotation.x),
                        glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(Rotation.y),
                        glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(Rotation.z),
                        glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, Scale);

    return model;
}

vec3 TransformComponent::Direction() const {
    static constexpr vec3 forward = vec3(0.0f, 0.0f, -1.0f); // TODO: Global

    vec3 rotationRadians = glm::radians(Rotation);
    quat rotationQuat = quat(rotationRadians);

    return glm::normalize(rotationQuat * forward);
}
} // namespace SnowEngine