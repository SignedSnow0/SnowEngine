#pragma once

#include <vector>

struct VkVertexInputBindingDescription;
struct VkVertexInputAttributeDescription;

namespace SnowEngine {
class IVertex {
public:
    virtual ~IVertex() = default;

    virtual std::vector<VkVertexInputBindingDescription>
    GetBindingDescription() const = 0;
    virtual std::vector<VkVertexInputAttributeDescription>
    GetAttributeDescriptions() const = 0;
};
} // namespace SnowEngine