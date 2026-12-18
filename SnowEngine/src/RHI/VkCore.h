#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <vk_mem_alloc.h>
#include <volk.h>
#include <vulkan/vk_enum_string_helper.h>

#include "Core/Logger.h"
#include "Core/Types.h"

namespace SnowEngine::Vulkan {
#define VK_CHECK(f)                                                            \
    do {                                                                       \
        VkResult res = (f);                                                    \
        if (res != VK_SUCCESS) {                                               \
            LOG_ERROR("Vulkan error: {}", string_VkResult(res));               \
        }                                                                      \
    } while (0)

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
    inline VkPipelineCache GetPipelineCache() const { return mPipelineCache; }

    b8 IsValid() const {
        return mDevice != VK_NULL_HANDLE && mAllocator != nullptr;
    }

    void WaitIdle();
    void SubmitInstantCommand(std::function<void(::VkCommandBuffer)> fn);
    /** Submits a recorded command buffer to the graphics queue asynchronously
     * and signals @p fence upon GPU completion. */
    void Submit(::VkCommandBuffer commandBuffer, VkFence fence);
    /** Submits a recorded command buffer to the graphics queue and blocks
     * until it has completed. */
    void SubmitAndWait(::VkCommandBuffer commandBuffer);

    /** Configures the number of frames-in-flight for deferred deletion. */
    void SetFrameCount(u32 frameCount);
    /** Defers resource destruction until @p frameIndex completes on the GPU. */
    void EnqueueDeletion(u32 frameIndex, std::function<void()> fn);
    /** Runs all deferred deletions queued for @p frameIndex (call after its
     * fence has signaled). */
    void FlushDeletions(u32 frameIndex);
    /** Runs all deferred deletions across every frame slot (call after
     * vkDeviceWaitIdle). */
    void FlushAllDeletions();

    /** Returns a cached immutable VkSampler matching the requested parameters.
     *  Owned by VkCore and destroyed on device shutdown. */
    VkSampler GetOrCreateSampler(VkSamplerAddressMode addressMode,
                                 VkFilter filterMode, VkBorderColor borderColor,
                                 VkCompareOp compareOp);

private:
    void CreateInstance(u32 apiVersion, b8 enableValidation);
    void PickPhysicalDevice(
        const std::vector<const char *> &requiredExtensions);
    void CreateLogicalDevice(
        const std::vector<const char *> &requiredExtensions);
    void CreateInstantCommandBuffer();
    void CreateAllocator(u32 apiVersion);
    void CreatePipelineCache();
    void SavePipelineCache() const;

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
    VkPipelineCache mPipelineCache{VK_NULL_HANDLE};

    struct DeferredDeletion {
        u64 RetireTick{0};
        std::function<void()> Fn;
    };

    std::mutex mDeletionMutex;
    u32 mFrameCount{2};
    u64 mCompletedFrameTick{0};
    std::vector<DeferredDeletion> mPendingDeletions;

    std::mutex mInstantCommandMutex;

    std::mutex mSamplerCacheMutex;
    std::unordered_map<u64, VkSampler> mSamplerCache;
};
} // namespace SnowEngine::Vulkan
