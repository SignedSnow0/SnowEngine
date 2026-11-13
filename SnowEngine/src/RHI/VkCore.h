#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <vk_mem_alloc.h>
#include <volk.h>
#include <vulkan/vk_enum_string_helper.h>

#include "Core/Logger.h"
#include "Core/Types.h"

namespace SnowEngine {
class Window;
}

namespace SnowEngine::Vulkan {
#define VK_CHECK(f)                                                            \
    {                                                                          \
        VkResult res = (f);                                                    \
        if (res != VK_SUCCESS) {                                               \
            LOG_ERROR("Vulkan error: {}", string_VkResult(res));               \
        }                                                                      \
    }

struct Queue {
    u32 Index{UINT32_MAX};
    VkQueue Handle{VK_NULL_HANDLE};
};

class VkCore {
public:
    VkCore(std::weak_ptr<Window> window);
    ~VkCore();

    inline VkInstance GetInstance() const { return mInstance; }
    inline VkPhysicalDevice GetPhysicalDevice() const {
        return mPhysicalDevice;
    }
    inline VkDevice GetDevice() const { return mDevice; }

    inline Queue GetGraphicsQueue() const { return mGraphicsQueue; }
    inline Queue GetPresentQueue() const { return mPresentQueue; }
    inline Queue GetComputeQueue() const { return mComputeQueue; }

    inline VmaAllocator GetAllocator() const { return mAllocator; }

    void WaitIdle() const;
    void SubmitInstantCommand(std::function<void(::VkCommandBuffer)> fn);

private:
    void CreateInstance(u32 apiVersion);
    void PickPhysicalDevice(VkSurfaceKHR surface,
                            std::vector<const char *> requiredExtensions);
    void CreateLogicalDevice(std::vector<const char *> requiredExtensions);
    void CreateInstantCommandBuffer();
    void CreateAllocator(u32 apiVersion);

    b8 AreInstanceExtensionsSupported(
        const std::vector<const char *> &requiredExtensions);
    b8
    AreExtensionsSupported(VkPhysicalDevice device,
                           const std::vector<const char *> &requiredExtensions);
    b8 AreFeaturesSupported(VkPhysicalDevice device);
    b8 AreLayersSupported(const std::vector<const char *> &requiredLayers);
    u32 FindQueueFamilies(VkPhysicalDevice device, VkQueueFlags queueFlags);
    u32 FindPresentQueueFamily(VkPhysicalDevice device, VkSurfaceKHR surface);

    VkInstance mInstance;
    VkPhysicalDevice mPhysicalDevice;
    VkDevice mDevice;
    VkDebugUtilsMessengerEXT mDebugMessenger;

    VkCommandPool mInstantCommandPool;
    ::VkCommandBuffer mInstantCommandBuffer;

    Queue mGraphicsQueue;
    Queue mPresentQueue;
    Queue mComputeQueue;

    VmaAllocator mAllocator;
};
} // namespace SnowEngine::Vulkan