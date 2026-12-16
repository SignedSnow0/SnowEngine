#include "Core/ICamera.h"

namespace SnowEngine {
    std::array<vec4, 6> ICamera::GetFrustumPlanes() const {
        return ComputeFrustumPlanes(GetProjectionMatrix() * GetViewMatrix());
}

std::array<vec4, 6> ICamera::ComputeFrustumPlanes(const mat4 &viewProj) {
    std::array<vec4, 6> planes;

    mat4 transposed = glm::transpose(viewProj);

    planes[0] = transposed[3] + transposed[0];
    planes[1] = transposed[3] - transposed[0];
    planes[2] = transposed[3] + transposed[1];
    planes[3] = transposed[3] - transposed[1];
    planes[4] = transposed[2];
    planes[5] = transposed[3] - transposed[2];

    for (u32 i = 0; i < 6; i++) {
        f32 length = glm::length(vec3(planes[i]));
        if (length > 0.0f) {
            planes[i] /= length;
        }
    }

    return planes;
}
} // namespace SnowEngine
