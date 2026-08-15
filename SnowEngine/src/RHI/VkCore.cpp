#include "VkCore.h"

#include <iostream>
#include <set>

#include <GLFW/glfw3.h>

namespace SnowEngine::Vulkan {
VkResult createDebugUtilsMessengerEXT(
    VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkDebugUtilsMessengerEXT *pDebugMessenger) {
    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkCreateDebugUtilsMessengerEXT");
    if (func != nullptr) {
        LOG_INFO("Vulkan debug messenger created");
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    } else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

void destroyDebugUtilsMessengerEXT(VkInstance instance,
                                   VkDebugUtilsMessengerEXT debugMessenger,
                                   const VkAllocationCallbacks *pAllocator) {
    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkDestroyDebugUtilsMessengerEXT");
    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
        LOG_INFO("Vulkan debug messenger destroyed");
    }
}

static VKAPI_ATTR VkBool32 VKAPI_CALL
debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
              VkDebugUtilsMessageTypeFlagsEXT messageType,
              const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData,
              void *pUserData) {

    std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

    switch (messageSeverity) {
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
        Logger::LogInfo("[Validation Layer]: " +
                        std::string(pCallbackData->pMessage));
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

VkCore::VkCore(std::weak_ptr<Window> window) {
    CreateInstance();

    VkSurfaceKHR surface;
    if (glfwCreateWindowSurface(mInstance, window.lock()->NativeWindow(),
                                nullptr, &surface) != VK_SUCCESS) {
        LOG_ERROR("Failed to create window surface");
        return;
    }

    const std::vector<const char *> requiredExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    PickPhysicalDevice(surface, requiredExtensions);

    vkDestroySurfaceKHR(mInstance, surface, nullptr);

    CreateLogicalDevice(requiredExtensions);

    CreateInstantCommandBuffer();
}

VkCore::~VkCore() {
    vkDestroyCommandPool(mDevice, mInstantCommandPool, nullptr);

#ifndef NDEBUG
    destroyDebugUtilsMessengerEXT(mInstance, mDebugMessenger, nullptr);
#endif

    vkDestroyDevice(mDevice, nullptr);
    vkDestroyInstance(mInstance, nullptr);
}

void VkCore::WaitIdle() const { vkDeviceWaitIdle(mDevice); }

void VkCore::SubmitInstantCommand(std::function<void(VkCommandBuffer)> fn) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VK_CHECK(vkBeginCommandBuffer(mInstantCommandBuffer, &beginInfo));

    fn(mInstantCommandBuffer);

    VK_CHECK(vkEndCommandBuffer(mInstantCommandBuffer));

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &mInstantCommandBuffer;

    VK_CHECK(
        vkQueueSubmit(mGraphicsQueue.Queue, 1, &submitInfo, VK_NULL_HANDLE));

    vkQueueWaitIdle(mGraphicsQueue.Queue);
}

void VkCore::CreateInstance() {
#ifdef NDEBUG
    std::vector<const char *> requiredLayers = {};
    std::vector<const char *> requiredExtensions = {};
#else
    std::vector<const char *> requiredLayers = {"VK_LAYER_KHRONOS_validation"};

    std::vector<const char *> requiredExtensions = {
        VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
#endif

    requiredExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);

    uint32_t glfwExtensionCount = 0;
    const char **glfwExtensions;
    glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
    requiredExtensions.insert(requiredExtensions.end(), glfwExtensions,
                              glfwExtensions + glfwExtensionCount);

    if (!AreLayersSupported(requiredLayers)) {
        LOG_ERROR("Required Vulkan layers are not supported");
        return;
    }

    if (!AreInstanceExtensionsSupported(requiredExtensions)) {
        LOG_ERROR("Required Vulkan instance extensions are not supported");
        return;
    }

    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
    debugCreateInfo.sType =
        VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debugCreateInfo.messageSeverity =
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugCreateInfo.messageType =
        VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugCreateInfo.pfnUserCallback = debugCallback;

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "SnowEngine editor";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "SnowEngine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_2;

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size());
    createInfo.ppEnabledLayerNames = requiredLayers.data();
    createInfo.enabledExtensionCount =
        static_cast<uint32_t>(requiredExtensions.size());
    createInfo.ppEnabledExtensionNames = requiredExtensions.data();
#ifndef NDEBUG
    createInfo.pNext = nullptr;
#else
    createInfo.pNext = &debugCreateInfo;
#endif

    VK_CHECK(vkCreateInstance(&createInfo, nullptr, &mInstance));

    VK_CHECK(createDebugUtilsMessengerEXT(mInstance, &debugCreateInfo, nullptr,
                                          &mDebugMessenger));
}

void VkCore::PickPhysicalDevice(VkSurfaceKHR surface,
                                std::vector<const char *> requiredExtensions) {
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, nullptr);

    if (deviceCount == 0) {
        LOG_ERROR("Failed to find a GPU with Vulkan support");
        return;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, devices.data());

    for (const auto &device : devices) {
        uint32_t graphicsFamilyIndex =
            FindQueueFamilies(device, VK_QUEUE_GRAPHICS_BIT);
        uint32_t presentFamilyIndex = FindPresentQueueFamily(device, surface);
        uint32_t computeFamilyIndex =
            FindQueueFamilies(device, VK_QUEUE_COMPUTE_BIT);

        if (graphicsFamilyIndex != UINT32_MAX) {
            mGraphicsQueue.Index = graphicsFamilyIndex;
        }
        if (presentFamilyIndex != UINT32_MAX) {
            mPresentQueue.Index = presentFamilyIndex;
        }
        if (computeFamilyIndex != UINT32_MAX) {
            mComputeQueue.Index = computeFamilyIndex;
        }

        if (!AreExtensionsSupported(device, requiredExtensions)) {
            continue;
        }

        mPhysicalDevice = device;
        break;
    }

    if (mPhysicalDevice == VK_NULL_HANDLE) {
        LOG_ERROR("Failed to find a suitable GPU");
        return;
    }
}

void VkCore::CreateLogicalDevice(std::vector<const char *> requiredExtensions) {
    std::set<uint32_t> uniqueQueueFamilies = {
        mGraphicsQueue.Index, mPresentQueue.Index, mComputeQueue.Index};

    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    for (uint32_t queueFamily : uniqueQueueFamilies) {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = queueFamily;
        queueCreateInfo.queueCount = 1;
        float queuePriority = 1.0f;
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.push_back(queueCreateInfo);
    }

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount =
        static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();
    createInfo.enabledExtensionCount =
        static_cast<uint32_t>(requiredExtensions.size());
    createInfo.ppEnabledExtensionNames = requiredExtensions.data();

    VK_CHECK(vkCreateDevice(mPhysicalDevice, &createInfo, nullptr, &mDevice));

    for (uint32_t queueFamily : uniqueQueueFamilies) {
        vkGetDeviceQueue(mDevice, queueFamily, 0, &mGraphicsQueue.Queue);
        vkGetDeviceQueue(mDevice, queueFamily, 0, &mPresentQueue.Queue);
        vkGetDeviceQueue(mDevice, queueFamily, 0, &mComputeQueue.Queue);
    }
}

void VkCore::CreateInstantCommandBuffer() {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = mGraphicsQueue.Index;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT |
                     VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VK_CHECK(
        vkCreateCommandPool(mDevice, &poolInfo, nullptr, &mInstantCommandPool));

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = mInstantCommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;

    VK_CHECK(
        vkAllocateCommandBuffers(mDevice, &allocInfo, &mInstantCommandBuffer));
}

bool VkCore::AreInstanceExtensionsSupported(
    const std::vector<const char *> &requiredExtensions) {
    uint32_t extensionCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount,
                                           availableExtensions.data());

    for (const char *requiredExtension : requiredExtensions) {
        bool found = false;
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

bool VkCore::AreExtensionsSupported(
    VkPhysicalDevice device,
    const std::vector<const char *> &requiredExtensions) {
    uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         availableExtensions.data());

    for (const char *requiredExtension : requiredExtensions) {
        bool found = false;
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

bool VkCore::AreLayersSupported(
    const std::vector<const char *> &requiredLayers) {
    uint32_t layerCount;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    for (const char *requiredLayer : requiredLayers) {
        bool found = false;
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

uint32_t VkCore::FindQueueFamilies(VkPhysicalDevice device,
                                   VkQueueFlags queueFlags) {
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilies.size(); i++) {
        if (queueFamilies[i].queueFlags & queueFlags) {
            return i;
        }
    }

    return UINT32_MAX;
}

uint32_t VkCore::FindPresentQueueFamily(VkPhysicalDevice device,
                                        VkSurfaceKHR surface) {
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilies.size(); i++) {
        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface,
                                             &presentSupport);

        if (presentSupport) {
            return i;
        }
    }

    return UINT32_MAX;
}
} // namespace SnowEngine::Vulkan