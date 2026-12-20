#pragma once

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "Core/ICamera.h"
#include "Core/Project.h"
#include "Core/Types.h"

namespace SnowEngine::Api {
/**
 * @brief Interactive spherical-orbit editor camera driven by the C ABI.
 */
class EditorCamera : public SnowEngine::ICamera {
public:
    /**
     * @brief Sets the viewport extent and updates the camera state dimensions.
     *
     * @param extent The viewport width and height in pixels.
     */
    void SetExtent(uvec2 extent) {
        mExtent = extent;
        mState.Width = static_cast<f32>(std::max(1u, extent.x));
        mState.Height = static_cast<f32>(std::max(1u, extent.y));
    }

    /**
     * @brief Gets the camera state (read-only).
     *
     * @return const SnowEngine::EditorCameraState& The camera state.
     */
    const SnowEngine::EditorCameraState &GetState() const { return mState; }
    /**
     * @brief Gets the camera state (mutable).
     *
     * @return SnowEngine::EditorCameraState& The camera state.
     */
    SnowEngine::EditorCameraState &GetState() { return mState; }

    /**
     * @brief Applies an external camera state with clamped distance, pitch,
     * and field of view.
     *
     * @param state The state to apply.
     */
    void SetState(const SnowEngine::EditorCameraState &state) {
        mState.Target = state.Target;
        mState.Distance = std::clamp(state.Distance, 0.1f, 5000.0f);
        mState.Yaw = state.Yaw;
        mState.Pitch = std::clamp(state.Pitch, -89.0f, 89.0f);
        mState.Fov = std::clamp(state.Fov, 10.0f, 120.0f);
    }

    /**
     * @brief Sets the near and far clip planes.
     *
     * Invalid values (non-positive near or far <= near) are ignored.
     *
     * @param nearPlane The near clip distance.
     * @param farPlane The far clip distance.
     */
    void SetClipPlanes(f32 nearPlane, f32 farPlane) {
        if (nearPlane > 0.0f && farPlane > nearPlane) {
            mNear = nearPlane;
            mFar = farPlane;
        }
    }

    /**
     * @brief Orbits the camera around its target by a mouse delta.
     *
     * @param deltaX Horizontal delta in pixels.
     * @param deltaY Vertical delta in pixels.
     */
    void Orbit(f32 deltaX, f32 deltaY) {
        constexpr f32 kOrbitSensitivity = 0.3f;
        mState.Yaw += deltaX * kOrbitSensitivity;
        mState.Pitch = std::clamp(mState.Pitch + deltaY * kOrbitSensitivity,
                                  -89.0f, 89.0f);
    }

    /**
     * @brief Pans the camera target along the camera's right and up axes.
     *
     * @param deltaX Horizontal pan delta in pixels.
     * @param deltaY Vertical pan delta in pixels.
     */
    void Pan(f32 deltaX, f32 deltaY) {
        constexpr f32 kPanSensitivity = 0.002f;
        const vec3 forward = GetDirection();
        const vec3 right =
            glm::normalize(glm::cross(forward, vec3(0.0f, 1.0f, 0.0f)));
        const vec3 up = glm::normalize(glm::cross(right, forward));

        const f32 scale = kPanSensitivity * mState.Distance;
        mState.Target -= right * (deltaX * scale);
        mState.Target += up * (deltaY * scale);
    }

    /**
     * @brief Zooms the camera by adjusting its distance to the target.
     *
     * @param delta The zoom delta; positive zooms in.
     */
    void Zoom(f32 delta) {
        const f32 factor = std::pow(0.88f, delta);
        mState.Distance = std::clamp(mState.Distance * factor, 0.1f, 5000.0f);
    }

    /**
     * @brief Focuses the camera on a point at a given distance.
     *
     * @param target The world-space point to look at.
     * @param distance The desired distance; values <= 0.05 keep the current
     * distance.
     */
    void Focus(const vec3 &target, f32 distance) {
        mState.Target = target;
        if (distance > 0.05f) {
            mState.Distance = std::clamp(distance, 0.1f, 5000.0f);
        }
    }

    /**
     * @brief Builds the view matrix looking from the orbit position at the
     * target.
     *
     * @return mat4 The view matrix.
     */
    mat4 GetViewMatrix() const override {
        return glm::lookAt(GetPosition(), mState.Target,
                           vec3(0.0f, 1.0f, 0.0f));
    }

    /**
     * @brief Builds the perspective projection matrix (reversed-Z, zero-to-one
     * depth).
     *
     * @return mat4 The projection matrix.
     */
    mat4 GetProjectionMatrix() const override {
        // Reversed-Z (near -> 1.0, far -> 0.0) with GLM_FORCE_DEPTH_ZERO_TO_ONE
        // gives uniform floating-point depth precision across the full frustum.
        return glm::perspective(glm::radians(mState.Fov), GetAspectRatio(),
                                mFar, mNear);
    }

    /**
     * @brief Gets the near clip distance.
     *
     * @return f32 The near plane.
     */
    f32 GetNearPlane() const override { return mNear; }
    /**
     * @brief Gets the far clip distance.
     *
     * @return f32 The far plane.
     */
    f32 GetFarPlane() const override { return mFar; }
    /**
     * @brief Gets the vertical field of view in degrees.
     *
     * @return f32 The field of view.
     */
    f32 GetFov() const override { return mState.Fov; }

    /**
     * @brief Gets the viewport aspect ratio.
     *
     * @return f32 The width divided by height, or 1 when height is zero.
     */
    f32 GetAspectRatio() const override {
        return mExtent.y > 0
                   ? static_cast<f32>(mExtent.x) / static_cast<f32>(mExtent.y)
                   : 1.0f;
    }

    /**
     * @brief Computes the camera's world-space position from its orbit state.
     *
     * @return vec3 The camera position.
     */
    vec3 GetPosition() const override {
        const f32 radYaw = glm::radians(mState.Yaw);
        const f32 radPitch = glm::radians(mState.Pitch);
        return vec3{
            mState.Target.x +
                mState.Distance * std::cos(radPitch) * std::cos(radYaw),
            mState.Target.y + mState.Distance * std::sin(radPitch),
            mState.Target.z +
                mState.Distance * std::cos(radPitch) * std::sin(radYaw),
        };
    }

    /**
     * @brief Gets the normalized direction from the camera toward its target.
     *
     * @return vec3 The forward direction.
     */
    vec3 GetDirection() const override {
        const vec3 diff = mState.Target - GetPosition();
        const f32 len = glm::length(diff);
        return len > 1e-5f ? (diff / len) : vec3(0.0f, 0.0f, -1.0f);
    }

private:
    uvec2 mExtent{1280, 720};
    SnowEngine::EditorCameraState mState;
    f32 mNear{0.1f};
    f32 mFar{1000.0f};
};
} // namespace SnowEngine::Api
