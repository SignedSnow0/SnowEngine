#pragma once

#include <SnowEngine.h>
#include <glfw/glfw3.h>

namespace SnowEditor {
struct EditorCamera {
    glm::vec3 Target = glm::vec3(0.0f);
    float Distance = 5.0f;
    float Yaw = 90.0f;
    float Pitch = 45.0f;

    float OrbitSensitivity = 0.3f;
    float PanSensitivity = 0.005f;
    float ZoomSensitivity = 0.1f;

    float Fov = 45.0f;
    float Width = 800.0f;
    float Height = 600.0f;

    glm::vec3 Position() const {
        glm::vec3 pos;
        float radYaw = glm::radians(Yaw);
        float radPitch = glm::radians(Pitch);

        pos.x = Target.x + Distance * cos(radPitch) * cos(radYaw);
        pos.y = Target.y + Distance * sin(radPitch);
        pos.z = Target.z + Distance * cos(radPitch) * sin(radYaw);

        return pos;
    }

    glm::mat4 ViewMatrix() const {
        return glm::lookAt(Position(), Target, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    glm::mat4 ProjectionMatrix() const {
        glm::mat4 proj =
            glm::perspective(glm::radians(Fov), Width / Height, 0.1f, 100.0f);
        proj[1][1] *= -1;

        return proj;
    }

    void Update() {
        std::shared_ptr<SnowEngine::Window> window =
            SnowEngine::Application::Get()->GetWindow();

        if (window->IsKeyPressed(GLFW_KEY_LEFT_CONTROL) &&
            window->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)) {
            float deltaY = window->GetMouseDelta().y;
            Distance += deltaY * ZoomSensitivity;
            if (Distance < 0.1f)
                Distance = 0.1f;
        } else if (window->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_MIDDLE)) {
            float deltaX = window->GetMouseDelta().x;
            float deltaY = window->GetMouseDelta().y;

            if (window->IsKeyPressed(GLFW_KEY_LEFT_SHIFT) ||
                window->IsKeyPressed(GLFW_KEY_RIGHT_SHIFT)) {
                glm::vec3 right = glm::normalize(
                    glm::cross(glm::normalize(Target - Position()),
                               glm::vec3(0.0f, 1.0f, 0.0f)));
                glm::vec3 up =
                    glm::normalize(glm::cross(right, Target - Position()));

                Target -= right * deltaX * PanSensitivity * Distance;
                Target -= up * deltaY * PanSensitivity * Distance;
            } else {
                Yaw += deltaX * OrbitSensitivity;
                Pitch += deltaY * OrbitSensitivity;

                if (Pitch > 89.0f)
                    Pitch = 89.0f;
                if (Pitch < -89.0f)
                    Pitch = -89.0f;
            }
        }

        if (window->GetMouseScroll().y != 0.0f) {
            Distance -= window->GetMouseScroll().y * ZoomSensitivity;
            if (Distance < 0.1f)
                Distance = 0.1f;
        }
    }
};
} // namespace SnowEditor