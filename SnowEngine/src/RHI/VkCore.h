#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <vk_mem_alloc.h>
#include <volk.h>
#include <vulkan/vk_enum_string_helper.h>

#include "Core/Logger.h"
#include "Core/Types.h"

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
    explicit VkCore(b8 enableValidation = false);
    ~VkCore();

    VkCore(const VkCore &) = delete;
    VkCore &operator=(const VkCore &) = delete;

    inline VkInstance GetInstance() const { return mInstance; }
    inline VkPhysicalDevice GetPhysicalDevice() const {
        return mPhysicalDevice;
    }
    inline VkDevice GetDevice() const { return mDevice; }

    inline Queue GetGraphicsQueue() const { return mGraphicsQueue; }
    inline Queue GetComputeQueue() const { return mComputeQueue; }

    inline VmaAllocator GetAllocator() const { return mAllocator; }

    b8 IsValid() const {
        return mDevice != VK_NULL_HANDLE && mAllocator != nullptr;
    }

    void WaitIdle() const;
    void SubmitInstantCommand(std::function<void(::VkCommandBuffer)> fn);
    /** Submits a recorded command buffer to the graphics queue and blocks
     * until it has completed. Used by the headless frame loop. */
    void SubmitAndWait(::VkCommandBuffer commandBuffer);

private:
    void CreateInstance(u32 apiVersion, b8 enableValidation);
    void PickPhysicalDevice(
        const std::vector<const char *> &requiredExtensions);
    void CreateLogicalDevice(
        const std::vector<const char *> &requiredExtensions);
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

    VkInstance mInstance{VK_NULL_HANDLE};
    VkPhysicalDevice mPhysicalDevice{VK_NULL_HANDLE};
    VkDevice mDevice{VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT mDebugMessenger{VK_NULL_HANDLE};

    VkCommandPool mInstantCommandPool{VK_NULL_HANDLE};
    ::VkCommandBuffer mInstantCommandBuffer{VK_NULL_HANDLE};

    Queue mGraphicsQueue;
    Queue mComputeQueue;

    VmaAllocator mAllocator{nullptr};
};
} // namespace SnowEngine::Vulkan
