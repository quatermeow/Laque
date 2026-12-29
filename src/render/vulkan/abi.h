#pragma once

#include <types.h>

#if defined(_WIN32)
#include <windows.h>
#endif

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
using VkImageView = u64;
using VkBuffer = u64;
using VkDeviceMemory = u64;
using VkCommandPool = u64;
using VkSemaphore = u64;
using VkFence = u64;
using VkShaderModule = u64;
using VkRenderPass = u64;
using VkFramebuffer = u64;
using VkPipeline = u64;
using VkPipelineLayout = u64;
using VkPipelineCache = u64;
using VkDescriptorSetLayout = u64;
using VkDescriptorPool = u64;
using VkDescriptorSet = u64;
using VkSampler = u64;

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
constexpr i32 kSTypeImageCI = 14;
constexpr i32 kSTypeImageViewCI = 15;
constexpr i32 kSTypeShaderModuleCI = 16;
constexpr i32 kSTypePipeShaderStageCI = 18;
constexpr i32 kSTypePipeVertexInputCI = 19;
constexpr i32 kSTypePipeInputAsmCI = 20;
constexpr i32 kSTypePipeViewportCI = 22;
constexpr i32 kSTypePipeRasterCI = 23;
constexpr i32 kSTypePipeMsaaCI = 24;
constexpr i32 kSTypePipeColorBlendCI = 26;
constexpr i32 kSTypePipeDynamicCI = 27;
constexpr i32 kSTypeGraphicsPipeCI = 28;
constexpr i32 kSTypePipeLayoutCI = 30;
constexpr i32 kSTypeSamplerCI = 31;
constexpr i32 kSTypeDescSetLayoutCI = 32;
constexpr i32 kSTypeDescPoolCI = 33;
constexpr i32 kSTypeDescSetAllocInfo = 34;
constexpr i32 kSTypeWriteDescSet = 35;
constexpr i32 kSTypeFramebufferCI = 37;
constexpr i32 kSTypeRenderPassCI = 38;
constexpr i32 kSTypeCmdPoolCI = 39;
constexpr i32 kSTypeCmdBufAllocInfo = 40;
constexpr i32 kSTypeCmdBufBeginInfo = 42;
constexpr i32 kSTypeRenderPassBeginInfo = 43;
constexpr i32 kSTypeImageMemBarrier = 45;
constexpr i32 kSTypeSwapchainCI = 1000001000;
constexpr i32 kSTypePresentInfo = 1000001001;
constexpr i32 kSTypeXlibSurfaceCI = 1000004000;
constexpr i32 kSTypeWaylandSurfaceCI = 1000006000;
constexpr i32 kSTypeAndroidSurfaceCI = 1000008000;
constexpr i32 kSTypeWin32SurfaceCI = 1000009000;
constexpr i32 kSTypeMetalSurfaceCI = 1000217000;

constexpr u32 kQueueGraphicsBit = 1u;
constexpr u32 kMemDeviceLocal = 1u;
constexpr u32 kMemHostVisible = 2u;
constexpr u32 kMemHostCoherent = 4u;
constexpr u32 kBufferTransferSrc = 1u;
constexpr u32 kBufferTransferDst = 2u;
constexpr u32 kBufferVertex = 128u;
constexpr u32 kImageUsageTransferSrc = 1u;
constexpr u32 kImageUsageTransferDst = 2u;
constexpr u32 kImageUsageSampled = 4u;
constexpr u32 kImageUsageColorAttachment = 16u;
constexpr u32 kImageAspectColor = 1u;
constexpr u32 kImageLayoutUndefined = 0;
constexpr u32 kImageLayoutShaderReadOnly = 5;
constexpr u32 kImageLayoutTransferSrc = 6;
constexpr u32 kImageLayoutTransferDst = 7;
constexpr u32 kImageLayoutPresentSrc = 1000001002;
constexpr u32 kFormatR8Unorm = 9;
constexpr u32 kFormatR8G8B8A8Unorm = 37;
constexpr u32 kFormatR8G8B8A8Srgb = 43;
constexpr u32 kFormatB8G8R8A8Unorm = 44;
constexpr u32 kFormatB8G8R8A8Srgb = 50;
constexpr u32 kColorSpaceSrgb = 0;
constexpr u32 kPresentModeImmediate = 0;
constexpr u32 kPresentModeFifo = 2;
constexpr u32 kCompositeAlphaOpaque = 1;
constexpr u32 kSharingExclusive = 0;
constexpr u32 kCmdPoolResetBit = 2;
constexpr u32 kCmdBufPrimary = 0;
constexpr u32 kCmdBufOneTime = 1;
constexpr u32 kPipelineStageTop = 1u;
constexpr u32 kPipelineStageColorOut = 1024u;
constexpr u32 kPipelineStageTransfer = 4096u;
constexpr u32 kPipelineStageBottom = 8192u;
constexpr u32 kPipelineStageFrag = 128u;
constexpr u32 kAccessShaderRead = 32u;
constexpr u32 kAccessColorWrite = 256u;
constexpr u32 kAccessTransferRead = 2048u;
constexpr u32 kAccessTransferWrite = 4096u;
constexpr u32 kShaderStageVertex = 1u;
constexpr u32 kShaderStageFragment = 16u;
constexpr u32 kDescTypeCombinedImgSampler = 1u;
constexpr u32 kMaxMemoryTypes = 32;
constexpr u32 kMaxMemoryHeaps = 16;

struct VkExtent2D { u32 width; u32 height; };
struct VkExtent3D { u32 width; u32 height; u32 depth; };
struct VkOffset2D { i32 x; i32 y; };
struct VkOffset3D { i32 x; i32 y; i32 z; };
struct VkRect2D { VkOffset2D offset; VkExtent2D extent; };
struct VkViewport { f32 x; f32 y; f32 width; f32 height; f32 minDepth; f32 maxDepth; };

struct VkApplicationInfo {
    i32 sType; const void* pNext; const char* pApplicationName; u32 applicationVersion;
    const char* pEngineName; u32 engineVersion; u32 apiVersion;
};

struct VkInstanceCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; const VkApplicationInfo* pApplicationInfo;
    u32 enabledLayerCount; const char* const* ppEnabledLayerNames;
    u32 enabledExtensionCount; const char* const* ppEnabledExtensionNames;
};

#if defined(_WIN32)
struct VkWin32SurfaceCreateInfoKHR {
    i32 sType; const void* pNext; VkFlags flags; HINSTANCE hinstance; HWND hwnd;
};
#endif

struct VkXlibSurfaceCreateInfoKHR {
    i32 sType; const void* pNext; VkFlags flags; void* dpy; unsigned long window;
};

struct VkWaylandSurfaceCreateInfoKHR {
    i32 sType; const void* pNext; VkFlags flags; void* display; void* surface;
};

struct VkMetalSurfaceCreateInfoEXT {
    i32 sType; const void* pNext; VkFlags flags; const void* pLayer;
};

struct VkAndroidSurfaceCreateInfoKHR {
    i32 sType; const void* pNext; VkFlags flags; void* window;
};

struct VkQueueFamilyProperties {
    VkFlags queueFlags; u32 queueCount; u32 timestampValidBits; VkExtent3D minImageTransferGranularity;
};

struct VkDeviceQueueCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 queueFamilyIndex; u32 queueCount; const f32* pQueuePriorities;
};

struct VkDeviceCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 queueCreateInfoCount; const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    u32 enabledLayerCount; const char* const* ppEnabledLayerNames;
    u32 enabledExtensionCount; const char* const* ppEnabledExtensionNames;
    const void* pEnabledFeatures;
};

struct VkSurfaceCapabilitiesKHR {
    u32 minImageCount; u32 maxImageCount; VkExtent2D currentExtent; VkExtent2D minImageExtent;
    VkExtent2D maxImageExtent; u32 maxImageArrayLayers; VkFlags supportedTransforms;
    u32 currentTransform; VkFlags supportedCompositeAlpha; VkFlags supportedUsageFlags;
};

struct VkSurfaceFormatKHR { u32 format; u32 colorSpace; };

struct VkSwapchainCreateInfoKHR {
    i32 sType; const void* pNext; VkFlags flags; VkSurfaceKHR surface;
    u32 minImageCount; u32 imageFormat; u32 imageColorSpace; VkExtent2D imageExtent;
    u32 imageArrayLayers; VkFlags imageUsage; u32 imageSharingMode;
    u32 queueFamilyIndexCount; const u32* pQueueFamilyIndices;
    u32 preTransform; u32 compositeAlpha; u32 presentMode; VkBool32 clipped; VkSwapchainKHR oldSwapchain;
};

struct VkMemoryType { VkFlags propertyFlags; u32 heapIndex; };
struct VkMemoryHeap { VkDeviceSize size; VkFlags flags; };

struct VkPhysicalDeviceMemoryProperties {
    u32 memoryTypeCount; VkMemoryType memoryTypes[kMaxMemoryTypes];
    u32 memoryHeapCount; VkMemoryHeap memoryHeaps[kMaxMemoryHeaps];
};

struct VkMemoryRequirements { VkDeviceSize size; VkDeviceSize alignment; u32 memoryTypeBits; };

struct VkBufferCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkDeviceSize size; VkFlags usage;
    u32 sharingMode; u32 queueFamilyIndexCount; const u32* pQueueFamilyIndices;
};

struct VkMemoryAllocateInfo {
    i32 sType; const void* pNext; VkDeviceSize allocationSize; u32 memoryTypeIndex;
};

struct VkImageSubresourceRange {
    VkFlags aspectMask; u32 baseMipLevel; u32 levelCount; u32 baseArrayLayer; u32 layerCount;
};

struct VkImageSubresourceLayers {
    VkFlags aspectMask; u32 mipLevel; u32 baseArrayLayer; u32 layerCount;
};

struct VkImageMemoryBarrier {
    i32 sType; const void* pNext; VkFlags srcAccessMask; VkFlags dstAccessMask;
    u32 oldLayout; u32 newLayout; u32 srcQueueFamilyIndex; u32 dstQueueFamilyIndex;
    VkImage image; VkImageSubresourceRange subresourceRange;
};

struct VkBufferImageCopy {
    VkDeviceSize bufferOffset; u32 bufferRowLength; u32 bufferImageHeight;
    VkImageSubresourceLayers imageSubresource; VkOffset3D imageOffset; VkExtent3D imageExtent;
};

struct VkCommandPoolCreateInfo { i32 sType; const void* pNext; VkFlags flags; u32 queueFamilyIndex; };
struct VkCommandBufferAllocateInfo { i32 sType; const void* pNext; VkCommandPool commandPool; u32 level; u32 commandBufferCount; };
struct VkCommandBufferBeginInfo { i32 sType; const void* pNext; VkFlags flags; const void* pInheritanceInfo; };
struct VkSemaphoreCreateInfo { i32 sType; const void* pNext; VkFlags flags; };
struct VkFenceCreateInfo { i32 sType; const void* pNext; VkFlags flags; };

struct VkSubmitInfo {
    i32 sType; const void* pNext; u32 waitSemaphoreCount; const VkSemaphore* pWaitSemaphores;
    const VkFlags* pWaitDstStageMask; u32 commandBufferCount; const VkCommandBuffer* pCommandBuffers;
    u32 signalSemaphoreCount; const VkSemaphore* pSignalSemaphores;
};

struct VkPresentInfoKHR {
    i32 sType; const void* pNext; u32 waitSemaphoreCount; const VkSemaphore* pWaitSemaphores;
    u32 swapchainCount; const VkSwapchainKHR* pSwapchains; const u32* pImageIndices; VkResult* pResults;
};

}
