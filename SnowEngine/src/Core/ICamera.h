#pragma once

#include <array>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Interface for a camera used for rendering and culling.
 *
 * Provides view and projection matrices, clipping plane distances, and the
 * camera's position and orientation.
 */
class ICamera {
public:
    /** @brief Destroys the camera interface. */
    virtual ~ICamera() = default;

    /**
     * @brief Gets the view matrix of the camera.
     *
     * @return mat4 The world-to-view transformation matrix.
     */
    virtual mat4 GetViewMatrix() const = 0;
    /**
     * @brief Gets the projection matrix of the camera.
     *
     * @return mat4 The view-to-clip transformation matrix.
     */
    virtual mat4 GetProjectionMatrix() const = 0;

    /**
     * @brief Gets the distance to the near clipping plane.
     *
     * @return f32 The near plane distance in world units.
     */
    virtual f32 GetNearPlane() const = 0;
    /**
     * @brief Gets the distance to the far clipping plane.
     *
     * @return f32 The far plane distance in world units.
     */
    virtual f32 GetFarPlane() const = 0;
    /**
     * @brief Gets the vertical field of view of the camera.
     *
     * @return f32 The field of view in degrees.
     */
    virtual f32 GetFov() const = 0;
    /**
     * @brief Gets the aspect ratio of the camera viewport.
     *
     * @return f32 The viewport width divided by its height.
     */
    virtual f32 GetAspectRatio() const = 0;

    /**
     * @brief Gets the world-space position of the camera.
     *
     * @return vec3 The camera position.
     */
    virtual vec3 GetPosition() const = 0;
    /**
     * @brief Gets the world-space forward direction of the camera.
     *
     * @return vec3 The normalized viewing direction.
     */
    virtual vec3 GetDirection() const = 0;

    /**
     * @brief Computes the six frustum planes for this camera.
     *
     * @return std::array<vec4, 6> The frustum planes (left, right, bottom,
     * top, near, far) in world space, with the plane normal in xyz and the
     * distance in w.
     */
    std::array<vec4, 6> GetFrustumPlanes() const;

    /**
     * @brief Updates the camera state for the current frame.
     *
     * @param dt The delta time in seconds since the previous update.
     */
    virtual void Update([[maybe_unused]] f32 dt) {};

    /**
     * @brief Extracts the six frustum planes from a combined view-projection
     * matrix.
     *
     * @param viewProj The combined view-projection matrix.
     * @return std::array<vec4, 6> The normalized frustum planes.
     */
    static std::array<vec4, 6> ComputeFrustumPlanes(const mat4 &viewProj);
};
} // namespace SnowEngine
