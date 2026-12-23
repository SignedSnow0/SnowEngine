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
/**
 * @brief Checks the result of a Vulkan call and logs an error on failure.
 *
 * @param f The Vulkan expression whose result is checked.
 */
#define VK_CHECK(f)                                                            \
    do {                                                                       \
        VkResult res = (f);                                                    \
        if (res != VK_SUCCESS) {                                               \
            LOG_ERROR("Vulkan error: {}", string_VkResult(res));               \
        }                                                                      \
    } while (0)

/**
 * @brief A Vulkan queue handle together with its queue family index.
 */
struct Queue {
    u32 Index{UINT32_MAX};          ///< Queue family index.
    VkQueue Handle{VK_NULL_HANDLE}; ///< Vulkan queue handle.
};

/**
 * @brief Owns the Vulkan instance, physical and logical devices, queues,
 * allocator, and pipeline cache used by the Vulkan backend.
 */
class VkCore {
public:
    /**
     * @brief Initializes Vulkan and creates the device and supporting objects.
     *
     * @param enableValidation Enables Vulkan validation layers.
     */
    explicit VkCore(b8 enableValidation = false);
    /** @brief Shuts down Vulkan and releases all resources. */
    ~VkCore();

    /** @brief Copying is disabled; the core owns Vulkan resources. */
    VkCore(const VkCore &) = delete;
    /** @brief Copy assignment is disabled. */
    VkCore &operator=(const VkCore &) = delete;

    /**
     * @brief Gets the Vulkan instance.
     *
     * @return VkInstance The instance handle.
     */
    inline VkInstance GetInstance() const { return mInstance; }
    /**
     * @brief Gets the selected physical device.
     *
     * @return VkPhysicalDevice The physical device handle.
     */
    inline VkPhysicalDevice GetPhysicalDevice() const {
        return mPhysicalDevice;
    }
    /**
     * @brief Gets the logical device.
     *
     * @return VkDevice The logical device handle.
     */
    inline VkDevice GetDevice() const { return mDevice; }

    /**
     * @brief Gets the graphics queue.
     *
     * @return Queue The graphics queue and its family index.
     */
    inline Queue GetGraphicsQueue() const { return mGraphicsQueue; }
    /**
     * @brief Gets the compute queue.
     *
     * @return Queue The compute queue and its family index.
     */
    inline Queue GetComputeQueue() const { return mComputeQueue; }

    /**
     * @brief Gets the VMA allocator.
     *
     * @return VmaAllocator The allocator handle.
     */
    inline VmaAllocator GetAllocator() const { return mAllocator; }
    /**
     * @brief Gets the Vulkan pipeline cache.
     *
     * @return VkPipelineCache The pipeline cache handle.
     */
    inline VkPipelineCache GetPipelineCache() const { return mPipelineCache; }

    /**
     * @brief Checks whether the device and allocator were created successfully.
     *
     * @return b8 True if the core is valid.
     */
    b8 IsValid() const {
        return mDevice != VK_NULL_HANDLE && mAllocator != nullptr;
    }

    /**
     * @brief Blocks until all GPU work has completed.
     */
    void WaitIdle();
    /**
     * @brief Runs a callback with a temporary command buffer and submits it
     * synchronously.
     *
     * @param fn Callback that records commands into the command buffer.
     */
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
                                 VkCompareOp compareOp,
                                 f32 maxAnisotropy = 1.0f);

private:
    void CreateInstance(u32 apiVersion, b8 enableValidation);
    void
    PickPhysicalDevice(const std::vector<const char *> &requiredExtensions);
    void
    CreateLogicalDevice(const std::vector<const char *> &requiredExtensions);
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

    b8 mAnisotropySupported{false};
    f32 mMaxSamplerAnisotropy{1.0f};
};
} // namespace SnowEngine::Vulkan
