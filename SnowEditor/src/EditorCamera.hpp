#pragma once

#include <SnowEngine.h>
#include <glfw/glfw3.h>

namespace SnowEditor {
struct EditorCamera : public SnowEngine::ICamera {
    vec3 Target = vec3(0.0f);
    f32 Distance = 5.0f;
    f32 Yaw = 90.0f;
    f32 Pitch = 45.0f;

    f32 OrbitSensitivity = 0.3f;
    f32 PanSensitivity = 0.005f;
    f32 ZoomSensitivity = 0.1f;

    f32 Fov = 45.0f;
    f32 Width = 800.0f;
    f32 Height = 600.0f;

    glm::mat4 GetViewMatrix() const override {
        return glm::lookAt(GetPosition(), Target, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    glm::mat4 GetProjectionMatrix() const override {
        return glm::perspective(glm::radians(Fov), Width / Height,
                                GetNearPlane(), GetFarPlane());
    }

    f32 GetNearPlane() const override { return 0.1f; }
    f32 GetFarPlane() const override { return 1000.0f; }
    f32 GetFov() const override { return Fov; }
    f32 GetAspectRatio() const override { return Width / Height; }

    vec3 GetPosition() const override {
        glm::vec3 pos;
        float radYaw = glm::radians(Yaw);
        float radPitch = glm::radians(Pitch);

        pos.x = Target.x + Distance * cos(radPitch) * cos(radYaw);
        pos.y = Target.y + Distance * sin(radPitch);
        pos.z = Target.z + Distance * cos(radPitch) * sin(radYaw);

        return pos;
    }

    vec3 GetDirection() const override {
        return glm::normalize(Target - GetPosition());
    }

    void Update(f32 dt) {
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
                    glm::cross(glm::normalize(Target - GetPosition()),
                               glm::vec3(0.0f, 1.0f, 0.0f)));
                glm::vec3 up =
                    glm::normalize(glm::cross(right, Target - GetPosition()));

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

struct FirstPersonCamera : public SnowEngine::ICamera {
    vec3 Position = vec3(0.0f);
    f32 Yaw = -90.0f;
    f32 Pitch = 0.0f;

    f32 Width = 800.0f;
    f32 Height = 600.0f;

    f32 Speed = 5.0f;
    f32 Sensitivity = 0.1f;

    mat4 GetViewMatrix() const override {
        return glm::lookAt(Position, Position + GetDirection(),
                           glm::vec3(0.0f, 1.0f, 0.0f));
    }

    mat4 GetProjectionMatrix() const override {
        return glm::perspective(glm::radians(GetFov()), GetAspectRatio(),
                                GetNearPlane(), GetFarPlane());
    }

    f32 GetNearPlane() const override { return 0.1f; }
    f32 GetFarPlane() const override { return 100.0f; }
    f32 GetFov() const override { return 45.0f; }
    f32 GetAspectRatio() const override { return Width / Height; }

    vec3 GetPosition() const override { return Position; }

    vec3 GetDirection() const override {
        glm::vec3 direction;
        direction.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        direction.y = sin(glm::radians(Pitch));
        direction.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        return glm::normalize(direction);
    }

    void Update(f32 dt) override {
        std::shared_ptr<SnowEngine::Window> window =
            SnowEngine::Application::Get()->GetWindow();

        if (window->IsKeyPressed(GLFW_KEY_W)) {
            Position += GetDirection() * dt * Speed;
        }
        if (window->IsKeyPressed(GLFW_KEY_S)) {
            Position -= GetDirection() * dt * Speed;
        }
        if (window->IsKeyPressed(GLFW_KEY_A)) {
            Position -= glm::normalize(glm::cross(
                            GetDirection(), glm::vec3(0.0f, 1.0f, 0.0f))) *
                        dt * Speed;
        }
        if (window->IsKeyPressed(GLFW_KEY_D)) {
            Position += glm::normalize(glm::cross(
                            GetDirection(), glm::vec3(0.0f, 1.0f, 0.0f))) *
                        dt * Speed;
        }

        vec2 mouseDelta = window->GetMouseDelta();
        Yaw += mouseDelta.x * Sensitivity;
        Pitch -= mouseDelta.y * Sensitivity;

        if (Pitch > 89.0f)
            Pitch = 89.0f;
        if (Pitch < -89.0f)
            Pitch = -89.0f;
    }
};
} // namespace SnowEditor