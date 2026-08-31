#pragma once

#include "Core/Types.h"

namespace SnowEngine {
class ILayer {
public:
    virtual ~ILayer() = default;

    virtual void OnAttach() {};
    virtual void OnDetach() {};
    virtual void OnUpdate(f32 dt) {};
    virtual void OnRender(f32 dt) {};
};
} // namespace SnowEngine