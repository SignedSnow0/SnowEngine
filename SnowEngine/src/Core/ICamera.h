#pragma once

#include "Core/Types.h"

namespace SnowEngine {
class ICamera {
public:
    virtual ~ICamera() = default;

    virtual mat4 GetViewMatrix() const = 0;
    virtual mat4 GetProjectionMatrix() const = 0;

    virtual f32 GetNearPlane() const = 0;
    virtual f32 GetFarPlane() const = 0;
    virtual f32 GetFov() const = 0;
    virtual f32 GetAspectRatio() const = 0;

    virtual vec3 GetPosition() const = 0;
    virtual vec3 GetDirection() const = 0;

    virtual void Update(f32 dt) {};
};
} // namespace SnowEngine