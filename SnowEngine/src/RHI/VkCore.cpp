#include "VkCore.h"

#include <cstdarg>
#include <cstdio>

namespace SnowEngine::Vulkan {
void LogVmaLeak(const char *format, ...);
} // namespace SnowEngine::Vulkan

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#ifndef VMA_VULKAN_VERSION
#define VMA_VULKAN_VERSION 1004000
#endif
#define VMA_LEAK_LOG_FORMAT(...) ::SnowEngine::Vulkan::LogVmaLeak(__VA_ARGS__)
#include <volk.h>
#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

#include "Core/EnginePaths.h"
#include "Core/FileUtils.h"

namespace SnowEngine::Vulkan {
static VKAPI_ATTR VkBool32 VKAPI_CALL
debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
              VkDebugUtilsMessageTypeFlagsEXT messageType,
              const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData,
              void *pUserData) {
    (void)messageType;
    (void)pUserData;

    switch (messageSeverity) {
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
        // Logger::LogInfo("[Validation Layer]: " +
        //                 std::string(pCallbackData->pMessage));
        break;
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
        Logger::LogInfo("[Validation Layer]: " +
                        std::string(pCallbackData->pMessage));
        break;
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
        Logger::LogWarning("[Validation Layer]: " +
                           std::string(pCallbackData->pMessage));
        break;
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
        Logger::LogError("[Validation Layer]: " +
                         std::string(pCallbackData->pMessage));
        break;
    default:
        Logger::LogError("[Validation Layer]: " +
                         std::string(pCallbackData->pMessage));
        break;
    }

    return VK_FALSE;
}

VkCore::VkCore(b8 enableValidation) {
    if (volkInitialize() != VK_SUCCESS) {
        LOG_ERROR("Failed to initialize the Vulkan loader");
        return;
    }

    const u32 apiVersion = VK_API_VERSION_1_4;
    CreateInstance(apiVersion, enableValidation);
    if (mInstance == VK_NULL_HANDLE) {
        return;
    }

    const std::vector<const char *> requiredExtensions = {
        VK_EXT_MESH_SHADER_EXTENSION_NAME,
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
        VK_KHR_RAY_QUERY_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
        VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME,
    };

    PickPhysicalDevice(requiredExtensions);
    if (mPhysicalDevice == VK_NULL_HANDLE) {
        return;
    }

    CreateLogicalDevice(requiredExtensions);
    if (mDevice == VK_NULL_HANDLE) {
        return;
    }

    CreateInstantCommandBuffer();
    CreateAllocator(apiVersion);
    CreatePipelineCache();
    SetFrameCount(2);
}

VkCore::~VkCore() {
    if (mDevice != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(mDevice);
    }
    FlushAllDeletions();

    if (mDevice != VK_NULL_HANDLE && mPipelineCache != VK_NULL_HANDLE) {
        SavePipelineCache();
        vkDestroyPipelineCache(mDevice, mPipelineCache, nullptr);
        mPipelineCache = VK_NULL_HANDLE;
    }

    if (mAllocator != nullptr) {
        VmaTotalStatistics stats{};
        vmaCalculateStatistics(mAllocator, &stats);
        if (stats.total.statistics.allocationCount > 0) {
            LOG_ERROR("VMA memory leak detected before vmaDestroyAllocator: "
                      "{} unfreed allocation(s), {} bytes total",
                      stats.total.statistics.allocationCount,
                      stats.total.statistics.allocationBytes);

            char *statsString = nullptr;
            vmaBuildStatsString(mAllocator, &statsString, VK_TRUE);
            if (statsString != nullptr) {
                constexpr const char *kDumpPath = "vma_leak_dump.json";
                std::ofstream dumpFile(kDumpPath,
                                       std::ios::out | std::ios::trunc);
                if (dumpFile.is_open()) {
                    dumpFile << statsString;
                    LOG_ERROR("Wrote detailed VMA allocation map to '{}'",
                              kDumpPath);
                } else {
                    LOG_ERROR("Failed to write VMA leak dump to '{}'",
                              kDumpPath);
                }
                vmaFreeStatsString(mAllocator, statsString);
            }
        }

        vmaDestroyAllocator(mAllocator);
        mAllocator = nullptr;
    }

    if (mDevice != VK_NULL_HANDLE) {
        {
            std::lock_guard<std::mutex> lock(mSamplerCacheMutex);
            for (const auto &[_, sampler] : mSamplerCache) {
                if (sampler != VK_NULL_HANDLE) {
                    vkDestroySampler(mDevice, sampler, nullptr);
                }
            }
            mSamplerCache.clear();
        }
        if (mInstantCommandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(mDevice, mInstantCommandPool, nullptr);
        }
        vkDestroyDevice(mDevice, nullptr);
    }

    if (mDebugMessenger != VK_NULL_HANDLE && mInstance != VK_NULL_HANDLE) {
        vkDestroyDebugUtilsMessengerEXT(mInstance, mDebugMessenger, nullptr);
    }

    if (mInstance != VK_NULL_HANDLE) {
        vkDestroyInstance(mInstance, nullptr);
    }
}

void VkCore::WaitIdle() {
    if (mDevice != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(mDevice);
    }
    FlushAllDeletions();
}

void VkCore::Submit(::VkCommandBuffer commandBuffer, VkFence fence) {
    if (mGraphicsQueue.Handle == VK_NULL_HANDLE) {
        return;
    }

    if (fence != VK_NULL_HANDLE) {
        VK_CHECK(vkResetFences(mDevice, 1, &fence));
    }

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VK_CHECK(vkQueueSubmit(mGraphicsQueue.Handle, 1, &submitInfo, fence));
}

void VkCore::SetFrameCount(u32 frameCount) {
    std::lock_guard<std::mutex> lock(mDeletionMutex);
    mFrameCount = std::max(1u, frameCount);
}

void VkCore::EnqueueDeletion(u32 frameIndex, std::function<void()> fn) {
    (void)frameIndex;
    if (!fn) {
        return;
    }
    std::lock_guard<std::mutex> lock(mDeletionMutex);
    // Defer destruction until at least mFrameCount frames have completed so
    // every frame currently in flight finishes reading shared resources first.
    mPendingDeletions.push_back(DeferredDeletion{
        .RetireTick = mCompletedFrameTick + static_cast<u64>(mFrameCount),
        .Fn = std::move(fn),
    });
}

void VkCore::FlushDeletions(u32 frameIndex) {
    (void)frameIndex;
    std::vector<std::function<void()>> ready;
    {
        std::lock_guard<std::mutex> lock(mDeletionMutex);
        ++mCompletedFrameTick;
        size_t writeIdx = 0;
        for (size_t i = 0; i < mPendingDeletions.size(); ++i) {
            if (mPendingDeletions[i].RetireTick <= mCompletedFrameTick) {
                ready.push_back(std::move(mPendingDeletions[i].Fn));
            } else {
                if (writeIdx != i) {
                    mPendingDeletions[writeIdx] =
                        std::move(mPendingDeletions[i]);
                }
                ++writeIdx;
            }
        }
        mPendingDeletions.resize(writeIdx);
    }
    for (auto &fn : ready) {
        if (fn) {
            fn();
        }
    }
}

void VkCore::FlushAllDeletions() {
    // Loop until empty so cascading deletions enqueued by destructors are also
    // drained before vmaDestroyAllocator / vkDestroyDevice.
    while (true) {
        std::vector<std::function<void()>> pending;
        {
            std::lock_guard<std::mutex> lock(mDeletionMutex);
            if (mPendingDeletions.empty()) {
                break;
            }
            pending.reserve(mPendingDeletions.size());
            for (auto &entry : mPendingDeletions) {
                pending.push_back(std::move(entry.Fn));
            }
            mPendingDeletions.clear();
        }
        for (auto &fn : pending) {
            if (fn) {
                fn();
            }
        }
    }
}

VkSampler VkCore::GetOrCreateSampler(VkSamplerAddressMode addressMode,
                                     VkFilter filterMode,
                                     VkBorderColor borderColor,
                                     VkCompareOp compareOp,
                                     f32 maxAnisotropy) {
    const b8 useAniso = (filterMode == VK_FILTER_LINEAR) &&
                        (compareOp == VK_COMPARE_OP_NEVER) &&
                        (maxAnisotropy > 1.0f) && mAnisotropySupported;
    const f32 clampedAniso =
        useAniso ? std::clamp(maxAnisotropy, 1.0f, mMaxSamplerAnisotropy)
                 : 1.0f;
    const u32 anisoKey = useAniso ? static_cast<u32>(clampedAniso + 0.5f) : 1u;

    const u64 key =
        (static_cast<u64>(static_cast<u32>(addressMode)) & 0xFFull) |
        ((static_cast<u64>(static_cast<u32>(filterMode)) & 0xFFull) << 8) |
        ((static_cast<u64>(static_cast<u32>(borderColor)) & 0xFFull) << 16) |
        ((static_cast<u64>(static_cast<u32>(compareOp)) & 0xFFull) << 24) |
        ((static_cast<u64>(anisoKey) & 0xFFull) << 32);

    {
        std::lock_guard<std::mutex> lock(mSamplerCacheMutex);
        if (auto it = mSamplerCache.find(key); it != mSamplerCache.end()) {
            return it->second;
        }
    }

    const VkSamplerMipmapMode mipmapMode = filterMode == VK_FILTER_NEAREST
                                               ? VK_SAMPLER_MIPMAP_MODE_NEAREST
                                               : VK_SAMPLER_MIPMAP_MODE_LINEAR;
    VkSamplerCreateInfo samplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = filterMode,
        .minFilter = filterMode,
        .mipmapMode = mipmapMode,
        .addressModeU = addressMode,
        .addressModeV = addressMode,
        .addressModeW = addressMode,
        .mipLodBias = 0.0f,
        .anisotropyEnable = useAniso ? VK_TRUE : VK_FALSE,
        .maxAnisotropy = clampedAniso,
        .compareEnable = compareOp == VK_COMPARE_OP_NEVER ? VK_FALSE : VK_TRUE,
        .compareOp = compareOp,
        .minLod = 0.0f,
        .maxLod = VK_LOD_CLAMP_NONE,
        .borderColor = borderColor,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VkSampler sampler = VK_NULL_HANDLE;
    VK_CHECK(vkCreateSampler(mDevice, &samplerInfo, nullptr, &sampler));
    if (sampler == VK_NULL_HANDLE) {
        return VK_NULL_HANDLE;
    }

    std::lock_guard<std::mutex> lock(mSamplerCacheMutex);
    auto [it, inserted] = mSamplerCache.emplace(key, sampler);
    if (!inserted) {
        vkDestroySampler(mDevice, sampler, nullptr);
        return it->second;
    }
    return sampler;
}

void VkCore::CreatePipelineCache() {
    std::vector<u8> initialData;
    const std::filesystem::path cachePath =
        EnginePaths::Resolve("cache://pipeline_cache.bin");
    std::error_code ec;
    if (std::filesystem::exists(cachePath, ec)) {
        std::ifstream file(cachePath, std::ios::binary | std::ios::ate);
        if (file.is_open()) {
            const std::streamsize size = file.tellg();
            if (size > 0) {
                initialData.resize(static_cast<size_t>(size));
                file.seekg(0, std::ios::beg);
                if (!file.read(reinterpret_cast<char *>(initialData.data()),
                               size)) {
                    initialData.clear();
                }
            }
        }
    }

    VkPipelineCacheCreateInfo cacheInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .initialDataSize = initialData.size(),
        .pInitialData = initialData.empty() ? nullptr : initialData.data(),
    };

    VkResult result =
        vkCreatePipelineCache(mDevice, &cacheInfo, nullptr, &mPipelineCache);
    if (result != VK_SUCCESS && !initialData.empty()) {
        cacheInfo.initialDataSize = 0;
        cacheInfo.pInitialData = nullptr;
        VK_CHECK(vkCreatePipelineCache(mDevice, &cacheInfo, nullptr,
                                       &mPipelineCache));
    } else {
        VK_CHECK(result);
    }
}

void VkCore::SavePipelineCache() const {
    if (mDevice == VK_NULL_HANDLE || mPipelineCache == VK_NULL_HANDLE) {
        return;
    }

    size_t dataSize = 0;
    if (vkGetPipelineCacheData(mDevice, mPipelineCache, &dataSize, nullptr) !=
            VK_SUCCESS ||
        dataSize == 0) {
        return;
    }

    std::vector<u8> data(dataSize);
    if (vkGetPipelineCacheData(mDevice, mPipelineCache, &dataSize,
                               data.data()) != VK_SUCCESS) {
        return;
    }

    const std::filesystem::path cachePath =
        EnginePaths::Resolve("cache://pipeline_cache.bin");
    std::error_code ec;
    std::filesystem::create_directories(cachePath.parent_path(), ec);
    WriteFileAtomic(cachePath, data.data(), dataSize);
}

void VkCore::SubmitAndWait(::VkCommandBuffer commandBuffer) {
    if (mGraphicsQueue.Handle == VK_NULL_HANDLE) {
        return;
    }

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VK_CHECK(
        vkQueueSubmit(mGraphicsQueue.Handle, 1, &submitInfo, VK_NULL_HANDLE));
    vkQueueWaitIdle(mGraphicsQueue.Handle);
}

void VkCore::SubmitInstantCommand(std::function<void(VkCommandBuffer)> fn) {
    std::lock_guard<std::mutex> lock(mInstantCommandMutex);

    VkCommandBufferBeginInfo beginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };

    VK_CHECK(vkBeginCommandBuffer(mInstantCommandBuffer, &beginInfo));

    fn(mInstantCommandBuffer);

    VK_CHECK(vkEndCommandBuffer(mInstantCommandBuffer));

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &mInstantCommandBuffer;

    VK_CHECK(
        vkQueueSubmit(mGraphicsQueue.Handle, 1, &submitInfo, VK_NULL_HANDLE));

    vkQueueWaitIdle(mGraphicsQueue.Handle);
}

void VkCore::CreateInstance(u32 apiVersion, b8 enableValidation) {
    std::vector<const char *> requiredLayers;
    std::vector<const char *> requiredExtensions;
    b8 validationEnabled = false;

    // Debug labels/object names are used unconditionally by the renderer, so
    // the debug utils extension must be enabled even without validation
    // layers. It is provided by the Vulkan loader.
    const std::vector<const char *> debugExtensions = {
        VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
    if (AreInstanceExtensionsSupported(debugExtensions)) {
        requiredExtensions = debugExtensions;
    }

    if (enableValidation) {
        const std::vector<const char *> validationLayers = {
            "VK_LAYER_KHRONOS_validation"};

        if (AreLayersSupported(validationLayers) &&
            AreInstanceExtensionsSupported(debugExtensions)) {
            requiredLayers = validationLayers;
            validationEnabled = true;
            LOG_INFO("Using Vulkan validation layers");
        } else {
            LOG_WARNING("Vulkan validation layers were requested but are not "
                        "available; continuing without validation");
        }
    }

    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = debugCallback,
    };

    VkApplicationInfo appInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "SnowEngine editor",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "SnowEngine",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = apiVersion,
    };

    VkInstanceCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = validationEnabled ? &debugCreateInfo : nullptr,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<u32>(requiredLayers.size()),
        .ppEnabledLayerNames =
            requiredLayers.empty() ? nullptr : requiredLayers.data(),
        .enabledExtensionCount = static_cast<u32>(requiredExtensions.size()),
        .ppEnabledExtensionNames =
            requiredExtensions.empty() ? nullptr : requiredExtensions.data(),
    };

    const VkResult result = vkCreateInstance(&createInfo, nullptr, &mInstance);
    if (result != VK_SUCCESS) {
        LOG_ERROR("Failed to create Vulkan instance: {}",
                  string_VkResult(result));
        mInstance = VK_NULL_HANDLE;
        return;
    }

    volkLoadInstance(mInstance);

    if (validationEnabled) {
        const VkResult messengerResult = vkCreateDebugUtilsMessengerEXT(
            mInstance, &debugCreateInfo, nullptr, &mDebugMessenger);
        if (messengerResult != VK_SUCCESS) {
            LOG_WARNING("Failed to create Vulkan debug messenger: {}",
                        string_VkResult(messengerResult));
            mDebugMessenger = VK_NULL_HANDLE;
        }
    }
}

void VkCore::PickPhysicalDevice(
    const std::vector<const char *> &requiredExtensions) {
    u32 deviceCount = 0;
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, nullptr);

    if (deviceCount == 0) {
        LOG_ERROR("Failed to find a GPU with Vulkan support");
        return;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, devices.data());

    i32 bestScore = -1;
    for (const auto &device : devices) {
        if (!AreExtensionsSupported(device, requiredExtensions)) {
            continue;
        }

        if (!AreFeaturesSupported(device)) {
            continue;
        }

        const u32 graphicsFamilyIndex =
            FindQueueFamilies(device, VK_QUEUE_GRAPHICS_BIT);
        const u32 computeFamilyIndex =
            FindQueueFamilies(device, VK_QUEUE_COMPUTE_BIT);
        if (graphicsFamilyIndex == UINT32_MAX ||
            computeFamilyIndex == UINT32_MAX) {
            continue;
        }

        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(device, &props);
        i32 score = 0;
        switch (props.deviceType) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            score = 1000;
            break;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            score = 100;
            break;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            score = 50;
            break;
        default:
            score = 10;
            break;
        }

        if (score > bestScore) {
            bestScore = score;
            mGraphicsQueue.Index = graphicsFamilyIndex;
            mComputeQueue.Index = computeFamilyIndex;
            mPhysicalDevice = device;
        }
    }

    if (mPhysicalDevice == VK_NULL_HANDLE) {
        LOG_ERROR("Failed to find a suitable GPU");
        return;
    }
}

void VkCore::CreateLogicalDevice(
    const std::vector<const char *> &requiredExtensions) {
    std::set<u32> uniqueQueueFamilies = {mGraphicsQueue.Index,
                                         mComputeQueue.Index};

    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    const f32 queuePriority = 1.0f;
    for (u32 queueFamily : uniqueQueueFamilies) {
        VkDeviceQueueCreateInfo queueCreateInfo{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        };

        queueCreateInfos.push_back(queueCreateInfo);
    }

    VkPhysicalDeviceVulkan13Features features13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .shaderDemoteToHelperInvocation = VK_TRUE,
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
        .maintenance4 = VK_TRUE,
    };

    VkPhysicalDeviceVulkan12Features features12{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &features13,
        .storageBuffer8BitAccess = VK_TRUE,
        .uniformAndStorageBuffer8BitAccess = VK_TRUE,
        .descriptorIndexing = VK_TRUE,
        .shaderUniformBufferArrayNonUniformIndexing = VK_TRUE,
        .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
        .shaderStorageBufferArrayNonUniformIndexing = VK_TRUE,
        .shaderStorageImageArrayNonUniformIndexing = VK_TRUE,
        .shaderInputAttachmentArrayNonUniformIndexing = VK_TRUE,
        .descriptorBindingUniformBufferUpdateAfterBind = VK_TRUE,
        .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
        .descriptorBindingStorageImageUpdateAfterBind = VK_TRUE,
        .descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE,
        .descriptorBindingPartiallyBound = VK_TRUE,
        .descriptorBindingVariableDescriptorCount = VK_TRUE,
        .runtimeDescriptorArray = VK_TRUE,
        .scalarBlockLayout = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };
    // NOTE: drawIndirectCount must be assigned (not designated) to keep
    // MSVC designated-initializer member ordering valid.
    features12.drawIndirectCount = VK_TRUE;

    VkPhysicalDeviceVulkan11Features features11{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext = &features12,
        .shaderDrawParameters = VK_TRUE,
    };

    VkPhysicalDeviceMeshShaderFeaturesEXT meshShaderFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
        .pNext = &features11,
        .taskShader = VK_TRUE,
        .meshShader = VK_TRUE,
    };

    VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
        .pNext = &meshShaderFeatures,
        .rayQuery = VK_TRUE,
    };

    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingPipelineFeatures{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR,
        .pNext = &rayQueryFeatures,
        .rayTracingPipeline = VK_TRUE,
    };

    VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructureFeatures{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext = &rayTracingPipelineFeatures,
        .accelerationStructure = VK_TRUE,
    };

    VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR
        rayTracingPositionFetchFeatures{
            .sType =
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR,
            .pNext = &accelerationStructureFeatures,
            .rayTracingPositionFetch = VK_TRUE,
        };

    VkPhysicalDeviceFeatures supportedFeatures{};
    vkGetPhysicalDeviceFeatures(mPhysicalDevice, &supportedFeatures);
    VkPhysicalDeviceProperties deviceProps{};
    vkGetPhysicalDeviceProperties(mPhysicalDevice, &deviceProps);
    mAnisotropySupported = supportedFeatures.samplerAnisotropy == VK_TRUE;
    mMaxSamplerAnisotropy =
        mAnisotropySupported
            ? std::min(16.0f, deviceProps.limits.maxSamplerAnisotropy)
            : 1.0f;

    VkPhysicalDeviceFeatures2 features2{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &rayTracingPositionFetchFeatures,
        .features =
            {
                .multiDrawIndirect = VK_TRUE,
                .drawIndirectFirstInstance = VK_TRUE,
                .depthClamp = VK_TRUE,
                .samplerAnisotropy = mAnisotropySupported ? VK_TRUE : VK_FALSE,
            },
    };

    VkDeviceCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features2,
        .queueCreateInfoCount = static_cast<u32>(queueCreateInfos.size()),
        .pQueueCreateInfos = queueCreateInfos.data(),
        .enabledExtensionCount = static_cast<u32>(requiredExtensions.size()),
        .ppEnabledExtensionNames = requiredExtensions.data(),
    };

    const VkResult result =
        vkCreateDevice(mPhysicalDevice, &createInfo, nullptr, &mDevice);
    if (result != VK_SUCCESS) {
        LOG_ERROR("Failed to create Vulkan device: {}",
                  string_VkResult(result));
        mDevice = VK_NULL_HANDLE;
        return;
    }

    volkLoadDevice(mDevice);

    vkGetDeviceQueue(mDevice, mGraphicsQueue.Index, 0, &mGraphicsQueue.Handle);
    vkGetDeviceQueue(mDevice, mComputeQueue.Index, 0, &mComputeQueue.Handle);
}

void VkCore::CreateInstantCommandBuffer() {
    VkCommandPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT |
                 VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = mGraphicsQueue.Index,
    };

    VK_CHECK(
        vkCreateCommandPool(mDevice, &poolInfo, nullptr, &mInstantCommandPool));

    VkCommandBufferAllocateInfo allocInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = mInstantCommandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };

    VK_CHECK(
        vkAllocateCommandBuffers(mDevice, &allocInfo, &mInstantCommandBuffer));
}

void VkCore::CreateAllocator(u32 apiVersion) {
    VmaVulkanFunctions vulkanFunctions{
        .vkGetInstanceProcAddr = vkGetInstanceProcAddr,
        .vkGetDeviceProcAddr = vkGetDeviceProcAddr,
    };

    VmaAllocatorCreateInfo allocatorInfo{
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = mPhysicalDevice,
        .device = mDevice,
        .pVulkanFunctions = &vulkanFunctions,
        .instance = mInstance,
        .vulkanApiVersion = apiVersion,
    };

    VK_CHECK(vmaCreateAllocator(&allocatorInfo, &mAllocator));
}

b8 VkCore::AreInstanceExtensionsSupported(
    const std::vector<const char *> &requiredExtensions) {
    u32 extensionCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount,
                                           availableExtensions.data());

    for (const char *requiredExtension : requiredExtensions) {
        b8 found = false;
        for (const auto &extension : availableExtensions) {
            if (strcmp(requiredExtension, extension.extensionName) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

b8 VkCore::AreExtensionsSupported(
    VkPhysicalDevice device,
    const std::vector<const char *> &requiredExtensions) {
    u32 extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         availableExtensions.data());

    for (const char *requiredExtension : requiredExtensions) {
        b8 found = false;
        for (const auto &extension : availableExtensions) {
            if (strcmp(requiredExtension, extension.extensionName) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

b8 VkCore::AreFeaturesSupported(VkPhysicalDevice device) {
    VkPhysicalDeviceVulkan12Features features12{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
    };

    VkPhysicalDeviceVulkan11Features features11{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext = &features12,
    };

    VkPhysicalDeviceVulkan13Features features13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = &features11,
    };

    VkPhysicalDeviceMeshShaderFeaturesEXT meshShaderFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
        .pNext = &features13,
    };

    VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
        .pNext = &meshShaderFeatures,
    };

    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingPipelineFeatures{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR,
        .pNext = &rayQueryFeatures,
    };

    VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructureFeatures{
        .sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext = &rayTracingPipelineFeatures,
    };

    VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR
        rayTracingPositionFetchFeatures{
            .sType =
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR,
            .pNext = &accelerationStructureFeatures,
        };

    VkPhysicalDeviceFeatures2 requiredFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &rayTracingPositionFetchFeatures,
    };

    vkGetPhysicalDeviceFeatures2(device, &requiredFeatures);

    b8 valid = true;
    valid &= meshShaderFeatures.taskShader == VK_TRUE;
    valid &= meshShaderFeatures.meshShader == VK_TRUE;
    valid &= features13.shaderDemoteToHelperInvocation == VK_TRUE;
    valid &= features12.bufferDeviceAddress == VK_TRUE;
    valid &= features12.drawIndirectCount == VK_TRUE;
    valid &= features11.shaderDrawParameters == VK_TRUE;
    valid &= accelerationStructureFeatures.accelerationStructure == VK_TRUE;
    valid &= rayTracingPipelineFeatures.rayTracingPipeline == VK_TRUE;
    valid &= rayQueryFeatures.rayQuery == VK_TRUE;
    valid &= rayTracingPositionFetchFeatures.rayTracingPositionFetch == VK_TRUE;
    valid &= requiredFeatures.features.multiDrawIndirect == VK_TRUE;
    valid &= requiredFeatures.features.drawIndirectFirstInstance == VK_TRUE;
    valid &= requiredFeatures.features.depthClamp == VK_TRUE;

    return valid;
}

b8 VkCore::AreLayersSupported(const std::vector<const char *> &requiredLayers) {
    u32 layerCount;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    for (const char *requiredLayer : requiredLayers) {
        b8 found = false;
        for (const auto &layer : availableLayers) {
            if (strcmp(requiredLayer, layer.layerName) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

u32 VkCore::FindQueueFamilies(VkPhysicalDevice device,
                              VkQueueFlags queueFlags) {
    u32 queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             queueFamilies.data());

    for (u32 i = 0; i < queueFamilies.size(); i++) {
        if (queueFamilies[i].queueFlags & queueFlags) {
            return i;
        }
    }

    return UINT32_MAX;
}
} // namespace SnowEngine::Vulkan

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace SnowEngine::Vulkan {
void LogVmaLeak(const char *format, ...) {
    char buffer[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    const std::string msg = std::string("[VMA Leak] ") + buffer;
    SnowEngine::Logger::LogError(msg);
#ifdef _WIN32
    OutputDebugStringA((msg + "\n").c_str());
#endif
}
} // namespace SnowEngine::Vulkan