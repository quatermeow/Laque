#pragma once

#include <types.h>
#include <windows.h>

namespace laque::vk {

using VkFlags = u32;
using VkBool32 = u32;
using VkDeviceSize = u64;
using VkResult = i32;

struct VkInstance_T;
struct VkPhysicalDevice_T;
struct VkDevice_T;
struct VkQueue_T;
struct VkCommandBuffer_T;

using VkInstance = VkInstance_T*;
using VkPhysicalDevice = VkPhysicalDevice_T*;
using VkDevice = VkDevice_T*;
using VkQueue = VkQueue_T*;
using VkCommandBuffer = VkCommandBuffer_T*;
using VkSurfaceKHR = u64;
using VkSwapchainKHR = u64;
using VkImage = u64;
using VkBuffer = u64;
using VkDeviceMemory = u64;
using VkCommandPool = u64;
using VkSemaphore = u64;
using VkFence = u64;

constexpr VkResult kSuccess = 0;
constexpr u32 kApiVersion10 = (1u << 22);

constexpr i32 kSTypeAppInfo = 0;
constexpr i32 kSTypeInstanceCI = 1;
constexpr i32 kSTypeDeviceQueueCI = 2;
constexpr i32 kSTypeDeviceCI = 3;
constexpr i32 kSTypeSubmitInfo = 4;
constexpr i32 kSTypeMemAllocInfo = 5;
constexpr i32 kSTypeFenceCI = 8;
constexpr i32 kSTypeSemaphoreCI = 9;
constexpr i32 kSTypeBufferCI = 12;
constexpr i32 kSTypeCmdPoolCI = 39;
constexpr i32 kSTypeCmdBufAllocInfo = 40;
constexpr i32 kSTypeCmdBufBeginInfo = 42;
constexpr i32 kSTypeImageMemBarrier = 45;
constexpr i32 kSTypeSwapchainCI = 1000001000;
constexpr i32 kSTypePresentInfo = 1000001001;
constexpr i32 kSTypeWin32SurfaceCI = 1000009000;

constexpr u32 kQueueGraphicsBit = 1u;
constexpr u32 kMemHostVisible = 2u;
constexpr u32 kMemHostCoherent = 4u;
constexpr u32 kBufferTransferSrc = 1u;
constexpr u32 kImageUsageTransferDst = 2u;
constexpr u32 kImageUsageColorAttachment = 16u;
constexpr u32 kImageAspectColor = 1u;
constexpr u32 kImageLayoutUndefined = 0;
constexpr u32 kImageLayoutTransferDst = 7;
constexpr u32 kImageLayoutPresentSrc = 1000001002;
constexpr u32 kFormatB8G8R8A8Unorm = 44;
constexpr u32 kFormatR8G8B8A8Unorm = 37;
constexpr u32 kColorSpaceSrgb = 0;
constexpr u32 kPresentModeFifo = 2;
constexpr u32 kCompositeAlphaOpaque = 1;
constexpr u32 kSharingExclusive = 0;
constexpr u32 kCmdPoolResetBit = 2;
constexpr u32 kCmdBufPrimary = 0;
constexpr u32 kCmdBufOneTime = 1;
constexpr u32 kPipelineStageTop = 1u;
constexpr u32 kPipelineStageTransfer = 4096u;
constexpr u32 kPipelineStageBottom = 8192u;
constexpr u32 kAccessTransferWrite = 4096u;
constexpr u32 kMaxMemoryTypes = 32;
constexpr u32 kMaxMemoryHeaps = 16;

struct VkExtent2D { u32 width; u32 height; };
struct VkExtent3D { u32 width; u32 height; u32 depth; };
struct VkOffset3D { i32 x; i32 y; i32 z; };

struct VkApplicationInfo {
    i32 sType;
    const void* pNext;
    const char* pApplicationName;
    u32 applicationVersion;
    const char* pEngineName;
    u32 engineVersion;
    u32 apiVersion;
};

struct VkInstanceCreateInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    const VkApplicationInfo* pApplicationInfo;
    u32 enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    u32 enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
};

struct VkWin32SurfaceCreateInfoKHR {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    HINSTANCE hinstance;
    HWND hwnd;
};

struct VkQueueFamilyProperties {
    VkFlags queueFlags;
    u32 queueCount;
    u32 timestampValidBits;
    VkExtent3D minImageTransferGranularity;
};

struct VkDeviceQueueCreateInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    u32 queueFamilyIndex;
    u32 queueCount;
    const f32* pQueuePriorities;
};

struct VkDeviceCreateInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    u32 queueCreateInfoCount;
    const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    u32 enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    u32 enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
    const void* pEnabledFeatures;
};

struct VkSurfaceCapabilitiesKHR {
    u32 minImageCount;
    u32 maxImageCount;
    VkExtent2D currentExtent;
    VkExtent2D minImageExtent;
    VkExtent2D maxImageExtent;
    u32 maxImageArrayLayers;
    VkFlags supportedTransforms;
    u32 currentTransform;
    VkFlags supportedCompositeAlpha;
    VkFlags supportedUsageFlags;
};

struct VkSurfaceFormatKHR {
    u32 format;
    u32 colorSpace;
};

struct VkSwapchainCreateInfoKHR {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    VkSurfaceKHR surface;
    u32 minImageCount;
    u32 imageFormat;
    u32 imageColorSpace;
    VkExtent2D imageExtent;
    u32 imageArrayLayers;
    VkFlags imageUsage;
    u32 imageSharingMode;
    u32 queueFamilyIndexCount;
    const u32* pQueueFamilyIndices;
    u32 preTransform;
    u32 compositeAlpha;
    u32 presentMode;
    VkBool32 clipped;
    VkSwapchainKHR oldSwapchain;
};

struct VkMemoryType { VkFlags propertyFlags; u32 heapIndex; };
struct VkMemoryHeap { VkDeviceSize size; VkFlags flags; };

struct VkPhysicalDeviceMemoryProperties {
    u32 memoryTypeCount;
    VkMemoryType memoryTypes[kMaxMemoryTypes];
    u32 memoryHeapCount;
    VkMemoryHeap memoryHeaps[kMaxMemoryHeaps];
};

struct VkMemoryRequirements {
    VkDeviceSize size;
    VkDeviceSize alignment;
    u32 memoryTypeBits;
};

struct VkBufferCreateInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    VkDeviceSize size;
    VkFlags usage;
    u32 sharingMode;
    u32 queueFamilyIndexCount;
    const u32* pQueueFamilyIndices;
};

struct VkMemoryAllocateInfo {
    i32 sType;
    const void* pNext;
    VkDeviceSize allocationSize;
    u32 memoryTypeIndex;
};

struct VkCommandPoolCreateInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    u32 queueFamilyIndex;
};

struct VkCommandBufferAllocateInfo {
    i32 sType;
    const void* pNext;
    VkCommandPool commandPool;
    u32 level;
    u32 commandBufferCount;
};

struct VkCommandBufferBeginInfo {
    i32 sType;
    const void* pNext;
    VkFlags flags;
    const void* pInheritanceInfo;
};

struct VkImageSubresourceRange {
    VkFlags aspectMask;
    u32 baseMipLevel;
    u32 levelCount;
    u32 baseArrayLayer;
    u32 layerCount;
};

struct VkImageSubresourceLayers {
    VkFlags aspectMask;
    u32 mipLevel;
    u32 baseArrayLayer;
    u32 layerCount;
};

struct VkImageMemoryBarrier {
    i32 sType;
    const void* pNext;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
    u32 oldLayout;
    u32 newLayout;
    u32 srcQueueFamilyIndex;
    u32 dstQueueFamilyIndex;
    VkImage image;
    VkImageSubresourceRange subresourceRange;
};

struct VkBufferImageCopy {
    VkDeviceSize bufferOffset;
    u32 bufferRowLength;
    u32 bufferImageHeight;
    VkImageSubresourceLayers imageSubresource;
    VkOffset3D imageOffset;
    VkExtent3D imageExtent;
};

struct VkSemaphoreCreateInfo { i32 sType; const void* pNext; VkFlags flags; };
struct VkFenceCreateInfo { i32 sType; const void* pNext; VkFlags flags; };

struct VkSubmitInfo {
    i32 sType;
    const void* pNext;
    u32 waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    const VkFlags* pWaitDstStageMask;
    u32 commandBufferCount;
    const VkCommandBuffer* pCommandBuffers;
    u32 signalSemaphoreCount;
    const VkSemaphore* pSignalSemaphores;
};

struct VkPresentInfoKHR {
    i32 sType;
    const void* pNext;
    u32 waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    u32 swapchainCount;
    const VkSwapchainKHR* pSwapchains;
    const u32* pImageIndices;
    VkResult* pResults;
};

using PfnVoid = void (*)();
using PfnGetInstanceProcAddr = PfnVoid(*)(VkInstance, const char*);
using PfnCreateInstance = VkResult(*)(const VkInstanceCreateInfo*, const void*, VkInstance*);
using PfnDestroyInstance = void(*)(VkInstance, const void*);
using PfnEnumPhys = VkResult(*)(VkInstance, u32*, VkPhysicalDevice*);
using PfnGetQueueFam = void(*)(VkPhysicalDevice, u32*, VkQueueFamilyProperties*);
using PfnGetMemProps = void(*)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*);
using PfnCreateDevice = VkResult(*)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*);
using PfnDestroyDevice = void(*)(VkDevice, const void*);
using PfnGetDeviceQueue = void(*)(VkDevice, u32, u32, VkQueue*);
using PfnDeviceWaitIdle = VkResult(*)(VkDevice);
using PfnCreateWin32Surface = VkResult(*)(VkInstance, const VkWin32SurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
using PfnDestroySurface = void(*)(VkInstance, VkSurfaceKHR, const void*);
using PfnGetSurfSupport = VkResult(*)(VkPhysicalDevice, u32, VkSurfaceKHR, VkBool32*);
using PfnGetSurfCaps = VkResult(*)(VkPhysicalDevice, VkSurfaceKHR, VkSurfaceCapabilitiesKHR*);
using PfnGetSurfFormats = VkResult(*)(VkPhysicalDevice, VkSurfaceKHR, u32*, VkSurfaceFormatKHR*);
using PfnCreateSwap = VkResult(*)(VkDevice, const VkSwapchainCreateInfoKHR*, const void*, VkSwapchainKHR*);
using PfnDestroySwap = void(*)(VkDevice, VkSwapchainKHR, const void*);
using PfnGetSwapImages = VkResult(*)(VkDevice, VkSwapchainKHR, u32*, VkImage*);
using PfnAcquireNext = VkResult(*)(VkDevice, VkSwapchainKHR, u64, VkSemaphore, VkFence, u32*);
using PfnQueuePresent = VkResult(*)(VkQueue, const VkPresentInfoKHR*);
using PfnCreateBuffer = VkResult(*)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*);
using PfnDestroyBuffer = void(*)(VkDevice, VkBuffer, const void*);
using PfnGetBufMemReq = void(*)(VkDevice, VkBuffer, VkMemoryRequirements*);
using PfnAllocMem = VkResult(*)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*);
using PfnFreeMem = void(*)(VkDevice, VkDeviceMemory, const void*);
using PfnBindBufMem = VkResult(*)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize);
using PfnMapMem = VkResult(*)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**);
using PfnUnmapMem = void(*)(VkDevice, VkDeviceMemory);
using PfnCreateCmdPool = VkResult(*)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*);
using PfnDestroyCmdPool = void(*)(VkDevice, VkCommandPool, const void*);
using PfnAllocCmdBufs = VkResult(*)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*);
using PfnResetCmdBuf = VkResult(*)(VkCommandBuffer, VkFlags);
using PfnBeginCmdBuf = VkResult(*)(VkCommandBuffer, const VkCommandBufferBeginInfo*);
using PfnEndCmdBuf = VkResult(*)(VkCommandBuffer);
using PfnCmdBarrier = void(*)(VkCommandBuffer, VkFlags, VkFlags, VkFlags, u32, const void*, u32, const void*, u32, const VkImageMemoryBarrier*);
using PfnCmdCopyBufToImg = void(*)(VkCommandBuffer, VkBuffer, VkImage, u32, u32, const VkBufferImageCopy*);
using PfnCreateSem = VkResult(*)(VkDevice, const VkSemaphoreCreateInfo*, const void*, VkSemaphore*);
using PfnDestroySem = void(*)(VkDevice, VkSemaphore, const void*);
using PfnCreateFence = VkResult(*)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*);
using PfnDestroyFence = void(*)(VkDevice, VkFence, const void*);
using PfnResetFences = VkResult(*)(VkDevice, u32, const VkFence*);
using PfnWaitFences = VkResult(*)(VkDevice, u32, const VkFence*, VkBool32, u64);
using PfnQueueSubmit = VkResult(*)(VkQueue, u32, const VkSubmitInfo*, VkFence);

}
