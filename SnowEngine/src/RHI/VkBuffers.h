#pragma once

#include <array>
#include <string>

#include <glm/glm.hpp>

#include "VkCore.h"
#include "VkRenderPass.h"

namespace SnowEngine {
struct Vertex {
    glm::vec3 Position;
    glm::vec3 Normal;
    glm::vec2 UV;

    static VkVertexInputBindingDescription GetBindingDescription() {
        VkVertexInputBindingDescription bindingDescription{};
        bindingDescription.binding = 0;
        bindingDescription.stride = sizeof(Vertex);
        bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        return bindingDescription;
    }

    static std::array<VkVertexInputAttributeDescription, 3>
    GetAttributeDescriptions() {
        std::array<VkVertexInputAttributeDescription, 3>
            attributeDescriptions{};
        attributeDescriptions[0].binding = 0;
        attributeDescriptions[0].location = 0;
        attributeDescriptions[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributeDescriptions[0].offset = offsetof(Vertex, Position);

        attributeDescriptions[1].binding = 0;
        attributeDescriptions[1].location = 1;
        attributeDescriptions[1].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributeDescriptions[1].offset = offsetof(Vertex, Normal);

        attributeDescriptions[2].binding = 0;
        attributeDescriptions[2].location = 2;
        attributeDescriptions[2].format = VK_FORMAT_R32G32_SFLOAT;
        attributeDescriptions[2].offset = offsetof(Vertex, UV);

        return attributeDescriptions;
    }
};

void CopyBuffer(VkCore *core, ::VkBuffer srcBuffer, ::VkBuffer dstBuffer,
                VkDeviceSize size, VkDeviceSize srcOffset = 0,
                VkDeviceSize dstOffset = 0);
uint32_t FindMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter,
                        VkMemoryPropertyFlags properties);
VkDeviceMemory AllocateMemory(VkPhysicalDevice physicalDevice, VkDevice device,
                              VkMemoryPropertyFlags properties,
                              VkMemoryRequirements memRequirements);
void TransitionImageLayout(VkCore *core, ::VkImage image, VkFormat format,
                           VkImageLayout oldLayout, VkImageLayout newLayout);

class VkBuffer {
public:
    VkBuffer(VkCore *core, VkDeviceSize size, VkBufferUsageFlags usage,
             VkMemoryPropertyFlags properties);
    ~VkBuffer();

    ::VkBuffer Buffer() const { return mBuffer; }
    VkDeviceMemory Memory() const { return mBufferMemory; }
    VkDeviceSize Size() const { return mSize; }

protected:
    VkCore *mCore;
    ::VkBuffer mBuffer;
    VkDeviceMemory mBufferMemory;
    VkDeviceSize mSize;

private:
    void CreateBuffer(VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties);
};

class VkVertexBuffer : public VkBuffer {
public:
    VkVertexBuffer(VkCore *core, const Vertex *data, uint32_t count);

    uint32_t Count() const { return mCount; }

private:
    uint32_t mCount;
};

class VkIndexBuffer : public VkBuffer {
public:
    VkIndexBuffer(VkCore *core, const uint32_t *data, uint32_t count);

    uint32_t Count() const { return mCount; }

private:
    uint32_t mCount;
};

template <typename T> class VkUniformBuffer : public VkBuffer {
public:
    VkUniformBuffer(VkCore *core, const T *data);

    void Update(const T *data);
};

template <typename T>
VkUniformBuffer<T>::VkUniformBuffer(VkCore *core, const T *data)
    : VkBuffer(core, sizeof(T), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
    Update(data);
}

template <typename T> void VkUniformBuffer<T>::Update(const T *data) {
    void *mappedData;
    vkMapMemory(mCore->Device(), mBufferMemory, 0, mSize, 0, &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(mSize));
    vkUnmapMemory(mCore->Device(), mBufferMemory);
}

class VkImage {
public:
    VkImage(VkCore *core, uint32_t width, uint32_t height, VkFormat format,
            VkImageUsageFlags usage, VkImageLayout layout);
    ~VkImage();

    ::VkImage Image() const { return mImage; }
    VkImageView ImageView() const { return mImageView; }
    VkImageLayout Layout() const { return mImageLayout; }
    VkFormat Format() const { return mFormat; }
    VkExtent2D Extent() const { return mExtent; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageAspectFlags aspectFlags);

    VkCore *mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    VkDeviceMemory mImageMemory;
    VkImageView mImageView;
    VkImageLayout mImageLayout;
};

class VkFramebuffer {
public:
    VkFramebuffer(VkCore *core, VkRenderPass *renderPass, VkImage *image,
                  VkImage *depthImage = nullptr);
    ~VkFramebuffer();

    ::VkFramebuffer Framebuffer() const { return mFramebuffer; }
    VkExtent2D Extent() const { return mExtent; }
    VkImage *Image() const { return mImage; }

private:
    void CreateFramebuffer();

    VkCore *mCore;
    VkImage *mImage;
    VkImage *mDepthImage;
    VkRenderPass *mRenderPass;
    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;
};
} // namespace SnowEngine