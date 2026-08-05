#pragma once

#include "Core/IEvent.hpp"

namespace SnowEngine {
class ILayer {
public:
    virtual ~ILayer() = default;

    virtual void OnAttach() {};
    virtual void OnDetach() {};
    virtual void OnUpdate(float dt) {};
    virtual void OnRender() {};
};
} // namespace SnowEngine