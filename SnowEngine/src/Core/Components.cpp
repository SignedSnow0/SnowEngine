#include "Components.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace SnowEngine {
quat TransformComponent::FromEulerDegrees(const vec3 &eulerDeg) {
    // Intrinsic X -> Y -> Z order matching historical SnowEngine projects.
    const quat qx =
        glm::angleAxis(glm::radians(eulerDeg.x), vec3(1.0f, 0.0f, 0.0f));
    const quat qy =
        glm::angleAxis(glm::radians(eulerDeg.y), vec3(0.0f, 1.0f, 0.0f));
    const quat qz =
        glm::angleAxis(glm::radians(eulerDeg.z), vec3(0.0f, 0.0f, 1.0f));
    return glm::normalize(qx * qy * qz);
}

vec3 TransformComponent::ToEulerDegrees(const quat &q) {
    const quat nq = glm::length(q) > 1e-6f ? glm::normalize(q)
                                           : quat(1.0f, 0.0f, 0.0f, 0.0f);
    const mat3 m = glm::mat3_cast(nq);

    // Inverse of M = Rx(a) * Ry(b) * Rz(c):
    //   M[2][0] = sin(b)
    //   M[2][1] = -sin(a) * cos(b),  M[2][2] = cos(a) * cos(b)
    //   M[1][0] = -cos(b) * sin(c),  M[0][0] = cos(b) * cos(c)
    const f32 sinY = std::clamp(m[2][0], -1.0f, 1.0f);
    const f32 y = std::asin(sinY);
    f32 x = 0.0f;
    f32 z = 0.0f;

    if (std::abs(sinY) < 0.99999f) {
        x = std::atan2(-m[2][1], m[2][2]);
        z = std::atan2(-m[1][0], m[0][0]);
    } else {
        x = std::atan2(m[1][2], m[1][1]);
        z = 0.0f;
    }

    return vec3(glm::degrees(x), glm::degrees(y), glm::degrees(z));
}

void TransformComponent::SetEulerDegrees(const vec3 &eulerDeg) {
    Rotation = FromEulerDegrees(eulerDeg);
    mEulerHint = eulerDeg;
    mEulerHintQuat = Rotation;
}

vec3 TransformComponent::GetEulerDegrees() const {
    const f32 rotLen = glm::length(Rotation);
    if (rotLen <= 1e-6f) {
        return vec3(0.0f);
    }
    const quat normRot = Rotation / rotLen;
    if (std::abs(glm::dot(normRot, mEulerHintQuat)) > 0.99999f) {
        return mEulerHint;
    }
    return ToEulerDegrees(normRot);
}

mat4 TransformComponent::LocalMatrix() const {
    const quat q = glm::length(Rotation) > 1e-6f
                       ? glm::normalize(Rotation)
                       : quat(1.0f, 0.0f, 0.0f, 0.0f);
    return glm::translate(mat4(1.0f), Position) * glm::mat4_cast(q) *
           glm::scale(mat4(1.0f), Scale);
}

vec3 TransformComponent::Direction() const {
    const quat q = glm::length(Rotation) > 1e-6f
                       ? glm::normalize(Rotation)
                       : quat(1.0f, 0.0f, 0.0f, 0.0f);
    const vec3 dir = q * vec3(0.0f, 0.0f, -1.0f);
    const f32 len = glm::length(dir);
    return len > 1e-6f ? (dir / len) : vec3(0.0f, 0.0f, -1.0f);
}

vec3 WorldTransformComponent::WorldForward() const {
    const vec3 dir = mat3(Current) * vec3(0.0f, 0.0f, -1.0f);
    const f32 len = glm::length(dir);
    return len > 1e-6f ? (dir / len) : vec3(0.0f, 0.0f, -1.0f);
}
} // namespace SnowEngine
