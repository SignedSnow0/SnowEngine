#pragma once

#include <functional>
#include <vector>

#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/vulkan.h>

#include "Core/Logger.h"
#include "Core/Window.h"

namespace SnowEngine {
#ifdef NDEBUG
#define VK_CHECK(f) (f);
#else
#define VK_CHECK(f)                                                            \
    {                                                                          \
        VkResult res = (f);                                                    \
        if (res != VK_SUCCESS) {                                               \
            LOG_ERROR("Vulkan error: {}", string_VkResult(res));               \
        }                                                                      \
    }
#endif

struct Queue {
    uint32_t Index{UINT32_MAX};
    VkQueue Queue;
};

class VkCore {
public:
    VkCore(std::weak_ptr<Window> window);
    ~VkCore();

    VkInstance Instance() const { return mInstance; }
    VkPhysicalDevice PhysicalDevice() const { return mPhysicalDevice; }
    VkDevice Device() const { return mDevice; }

    Queue GraphicsQueue() const { return mGraphicsQueue; }
    Queue PresentQueue() const { return mPresentQueue; }
    Queue ComputeQueue() const { return mComputeQueue; }

    void WaitIdle() const;
    void SubmitInstantCommand(std::function<void(::VkCommandBuffer)> fn);

private:
    void CreateInstance();
    void PickPhysicalDevice(VkSurfaceKHR surface,
                            std::vector<const char *> requiredExtensions);
    void CreateLogicalDevice(std::vector<const char *> requiredExtensions);
    void CreateInstantCommandBuffer();

    bool AreInstanceExtensionsSupported(
        const std::vector<const char *> &requiredExtensions);
    bool
    AreExtensionsSupported(VkPhysicalDevice device,
                           const std::vector<const char *> &requiredExtensions);
    bool AreLayersSupported(const std::vector<const char *> &requiredLayers);
    uint32_t FindQueueFamilies(VkPhysicalDevice device,
                               VkQueueFlags queueFlags);
    uint32_t FindPresentQueueFamily(VkPhysicalDevice device,
                                    VkSurfaceKHR surface);

    VkInstance mInstance;
    VkPhysicalDevice mPhysicalDevice;
    VkDevice mDevice;
    VkDebugUtilsMessengerEXT mDebugMessenger;

    VkCommandPool mInstantCommandPool;
    ::VkCommandBuffer mInstantCommandBuffer;

    Queue mGraphicsQueue;
    Queue mPresentQueue;
    Queue mComputeQueue;
};
} // namespace SnowEngine