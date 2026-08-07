#include "Components.h"

#include <glm/gtc/matrix_transform.hpp>

namespace SnowEngine {
glm::mat4 TransformComponent::Model() const {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), Position);
    model = glm::rotate(model, glm::radians(Rotation.x),
                        glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(Rotation.y),
                        glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(Rotation.z),
                        glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, Scale);

    return model;
}
} // namespace SnowEngine