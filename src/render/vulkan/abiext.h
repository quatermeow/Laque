#pragma once

#include "render/vulkan/abi.h"

namespace laque::vk {

struct VkImageCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 imageType; u32 format;
    VkExtent3D extent; u32 mipLevels; u32 arrayLayers; u32 samples; u32 tiling;
    VkFlags usage; u32 sharingMode; u32 queueFamilyIndexCount; const u32* pQueueFamilyIndices;
    u32 initialLayout;
};

struct VkComponentMapping { u32 r; u32 g; u32 b; u32 a; };

struct VkImageViewCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkImage image; u32 viewType; u32 format;
    VkComponentMapping components; VkImageSubresourceRange subresourceRange;
};

struct VkSamplerCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 magFilter; u32 minFilter; u32 mipmapMode;
    u32 addressModeU; u32 addressModeV; u32 addressModeW; f32 mipLodBias;
    VkBool32 anisotropyEnable; f32 maxAnisotropy; VkBool32 compareEnable; u32 compareOp;
    f32 minLod; f32 maxLod; u32 borderColor; VkBool32 unnormalizedCoordinates;
};

struct VkShaderModuleCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; size_t codeSize; const u32* pCode;
};

struct VkDescriptorSetLayoutBinding {
    u32 binding; u32 descriptorType; u32 descriptorCount; VkFlags stageFlags; const VkSampler* pImmutableSamplers;
};

struct VkDescriptorSetLayoutCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 bindingCount; const VkDescriptorSetLayoutBinding* pBindings;
};

struct VkPushConstantRange { VkFlags stageFlags; u32 offset; u32 size; };

struct VkPipelineLayoutCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 setLayoutCount; const VkDescriptorSetLayout* pSetLayouts;
    u32 pushConstantRangeCount; const VkPushConstantRange* pPushConstantRanges;
};

struct VkDescriptorPoolSize { u32 type; u32 descriptorCount; };

struct VkDescriptorPoolCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 maxSets;
    u32 poolSizeCount; const VkDescriptorPoolSize* pPoolSizes;
};

struct VkDescriptorSetAllocateInfo {
    i32 sType; const void* pNext; VkDescriptorPool descriptorPool;
    u32 descriptorSetCount; const VkDescriptorSetLayout* pSetLayouts;
};

struct VkDescriptorImageInfo { VkSampler sampler; VkImageView imageView; u32 imageLayout; };

struct VkWriteDescriptorSet {
    i32 sType; const void* pNext; VkDescriptorSet dstSet; u32 dstBinding; u32 dstArrayElement;
    u32 descriptorCount; u32 descriptorType; const VkDescriptorImageInfo* pImageInfo;
    const void* pBufferInfo; const void* pTexelBufferView;
};

struct VkAttachmentDescription {
    VkFlags flags; u32 format; u32 samples; u32 loadOp; u32 storeOp;
    u32 stencilLoadOp; u32 stencilStoreOp; u32 initialLayout; u32 finalLayout;
};

struct VkAttachmentReference { u32 attachment; u32 layout; };

struct VkSubpassDescription {
    VkFlags flags; u32 pipelineBindPoint;
    u32 inputAttachmentCount; const VkAttachmentReference* pInputAttachments;
    u32 colorAttachmentCount; const VkAttachmentReference* pColorAttachments;
    const VkAttachmentReference* pResolveAttachments;
    const VkAttachmentReference* pDepthStencilAttachment;
    u32 preserveAttachmentCount; const u32* pPreserveAttachments;
};

struct VkSubpassDependency {
    u32 srcSubpass; u32 dstSubpass; VkFlags srcStageMask; VkFlags dstStageMask;
    VkFlags srcAccessMask; VkFlags dstAccessMask; VkFlags dependencyFlags;
};

struct VkRenderPassCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 attachmentCount; const VkAttachmentDescription* pAttachments;
    u32 subpassCount; const VkSubpassDescription* pSubpasses;
    u32 dependencyCount; const VkSubpassDependency* pDependencies;
};

struct VkFramebufferCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkRenderPass renderPass;
    u32 attachmentCount; const VkImageView* pAttachments; u32 width; u32 height; u32 layers;
};

struct VkClearColorValue { f32 float32[4]; };
struct VkClearValue { VkClearColorValue color; };

struct VkRenderPassBeginInfo {
    i32 sType; const void* pNext; VkRenderPass renderPass; VkFramebuffer framebuffer;
    VkRect2D renderArea; u32 clearValueCount; const VkClearValue* pClearValues;
};

struct VkPipelineShaderStageCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkFlags stage; VkShaderModule module;
    const char* pName; const void* pSpecializationInfo;
};

struct VkVertexInputBindingDescription { u32 binding; u32 stride; u32 inputRate; };
struct VkVertexInputAttributeDescription { u32 location; u32 binding; u32 format; u32 offset; };

struct VkPipelineVertexInputStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 vertexBindingDescriptionCount; const VkVertexInputBindingDescription* pVertexBindingDescriptions;
    u32 vertexAttributeDescriptionCount; const VkVertexInputAttributeDescription* pVertexAttributeDescriptions;
};

struct VkPipelineInputAssemblyStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 topology; VkBool32 primitiveRestartEnable;
};

struct VkPipelineViewportStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 viewportCount; const VkViewport* pViewports; u32 scissorCount; const VkRect2D* pScissors;
};

struct VkPipelineRasterizationStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkBool32 depthClampEnable; VkBool32 rasterizerDiscardEnable;
    u32 polygonMode; VkFlags cullMode; u32 frontFace; VkBool32 depthBiasEnable;
    f32 depthBiasConstantFactor; f32 depthBiasClamp; f32 depthBiasSlopeFactor; f32 lineWidth;
};

struct VkPipelineMultisampleStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 rasterizationSamples; VkBool32 sampleShadingEnable;
    f32 minSampleShading; const u32* pSampleMask; VkBool32 alphaToCoverageEnable; VkBool32 alphaToOneEnable;
};

struct VkPipelineColorBlendAttachmentState {
    VkBool32 blendEnable; u32 srcColorBlendFactor; u32 dstColorBlendFactor; u32 colorBlendOp;
    u32 srcAlphaBlendFactor; u32 dstAlphaBlendFactor; u32 alphaBlendOp; VkFlags colorWriteMask;
};

struct VkPipelineColorBlendStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; VkBool32 logicOpEnable; u32 logicOp;
    u32 attachmentCount; const VkPipelineColorBlendAttachmentState* pAttachments; f32 blendConstants[4];
};

struct VkPipelineDynamicStateCreateInfo {
    i32 sType; const void* pNext; VkFlags flags; u32 dynamicStateCount; const u32* pDynamicStates;
};

struct VkGraphicsPipelineCreateInfo {
    i32 sType; const void* pNext; VkFlags flags;
    u32 stageCount; const VkPipelineShaderStageCreateInfo* pStages;
    const VkPipelineVertexInputStateCreateInfo* pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo* pInputAssemblyState;
    const void* pTessellationState;
    const VkPipelineViewportStateCreateInfo* pViewportState;
    const VkPipelineRasterizationStateCreateInfo* pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo* pMultisampleState;
    const void* pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo* pColorBlendState;
    const VkPipelineDynamicStateCreateInfo* pDynamicState;
    VkPipelineLayout layout; VkRenderPass renderPass; u32 subpass;
    VkPipeline basePipelineHandle; i32 basePipelineIndex;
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
#if defined(_WIN32)
using PfnCreateWin32Surface = VkResult(*)(VkInstance, const VkWin32SurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
#endif
using PfnCreateXlibSurface = VkResult(*)(VkInstance, const VkXlibSurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
using PfnCreateWaylandSurface = VkResult(*)(VkInstance, const VkWaylandSurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
using PfnCreateMetalSurface = VkResult(*)(VkInstance, const VkMetalSurfaceCreateInfoEXT*, const void*, VkSurfaceKHR*);
using PfnCreateAndroidSurface = VkResult(*)(VkInstance, const VkAndroidSurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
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
using PfnCreateImage = VkResult(*)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*);
using PfnDestroyImage = void(*)(VkDevice, VkImage, const void*);
using PfnGetImgMemReq = void(*)(VkDevice, VkImage, VkMemoryRequirements*);
using PfnCreateImageView = VkResult(*)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*);
using PfnDestroyImageView = void(*)(VkDevice, VkImageView, const void*);
using PfnCreateSampler = VkResult(*)(VkDevice, const VkSamplerCreateInfo*, const void*, VkSampler*);
using PfnDestroySampler = void(*)(VkDevice, VkSampler, const void*);
using PfnAllocMem = VkResult(*)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*);
using PfnFreeMem = void(*)(VkDevice, VkDeviceMemory, const void*);
using PfnBindBufMem = VkResult(*)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize);
using PfnBindImgMem = VkResult(*)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize);
using PfnMapMem = VkResult(*)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**);
using PfnUnmapMem = void(*)(VkDevice, VkDeviceMemory);
using PfnCreateShaderModule = VkResult(*)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*);
using PfnDestroyShaderModule = void(*)(VkDevice, VkShaderModule, const void*);
using PfnCreateDescSetLayout = VkResult(*)(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const void*, VkDescriptorSetLayout*);
using PfnDestroyDescSetLayout = void(*)(VkDevice, VkDescriptorSetLayout, const void*);
using PfnCreatePipeLayout = VkResult(*)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*);
using PfnDestroyPipeLayout = void(*)(VkDevice, VkPipelineLayout, const void*);
using PfnCreateDescPool = VkResult(*)(VkDevice, const VkDescriptorPoolCreateInfo*, const void*, VkDescriptorPool*);
using PfnDestroyDescPool = void(*)(VkDevice, VkDescriptorPool, const void*);
using PfnAllocDescSets = VkResult(*)(VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*);
using PfnUpdateDescSets = void(*)(VkDevice, u32, const VkWriteDescriptorSet*, u32, const void*);
using PfnCreateRenderPass = VkResult(*)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*);
using PfnDestroyRenderPass = void(*)(VkDevice, VkRenderPass, const void*);
using PfnCreateFramebuffer = VkResult(*)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*);
using PfnDestroyFramebuffer = void(*)(VkDevice, VkFramebuffer, const void*);
using PfnCreateGraphicsPipes = VkResult(*)(VkDevice, VkPipelineCache, u32, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*);
using PfnDestroyPipeline = void(*)(VkDevice, VkPipeline, const void*);
using PfnCreateCmdPool = VkResult(*)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*);
using PfnDestroyCmdPool = void(*)(VkDevice, VkCommandPool, const void*);
using PfnAllocCmdBufs = VkResult(*)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*);
using PfnResetCmdBuf = VkResult(*)(VkCommandBuffer, VkFlags);
using PfnBeginCmdBuf = VkResult(*)(VkCommandBuffer, const VkCommandBufferBeginInfo*);
using PfnEndCmdBuf = VkResult(*)(VkCommandBuffer);
using PfnCmdBeginRP = void(*)(VkCommandBuffer, const VkRenderPassBeginInfo*, u32);
using PfnCmdEndRP = void(*)(VkCommandBuffer);
using PfnCmdBindPipe = void(*)(VkCommandBuffer, u32, VkPipeline);
using PfnCmdBindDescSets = void(*)(VkCommandBuffer, u32, VkPipelineLayout, u32, u32, const VkDescriptorSet*, u32, const u32*);
using PfnCmdBindVBs = void(*)(VkCommandBuffer, u32, u32, const VkBuffer*, const VkDeviceSize*);
using PfnCmdSetViewport = void(*)(VkCommandBuffer, u32, u32, const VkViewport*);
using PfnCmdSetScissor = void(*)(VkCommandBuffer, u32, u32, const VkRect2D*);
using PfnCmdPushConstants = void(*)(VkCommandBuffer, VkPipelineLayout, VkFlags, u32, u32, const void*);
using PfnCmdDraw = void(*)(VkCommandBuffer, u32, u32, u32, u32);
using PfnCmdBarrier = void(*)(VkCommandBuffer, VkFlags, VkFlags, VkFlags, u32, const void*, u32, const void*, u32, const VkImageMemoryBarrier*);
using PfnCmdCopyBufToImg = void(*)(VkCommandBuffer, VkBuffer, VkImage, u32, u32, const VkBufferImageCopy*);
using PfnCmdCopyImgToBuf = void(*)(VkCommandBuffer, VkImage, u32, VkBuffer, u32, const VkBufferImageCopy*);
using PfnCreateSem = VkResult(*)(VkDevice, const VkSemaphoreCreateInfo*, const void*, VkSemaphore*);
using PfnDestroySem = void(*)(VkDevice, VkSemaphore, const void*);
using PfnCreateFence = VkResult(*)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*);
using PfnDestroyFence = void(*)(VkDevice, VkFence, const void*);
using PfnResetFences = VkResult(*)(VkDevice, u32, const VkFence*);
using PfnWaitFences = VkResult(*)(VkDevice, u32, const VkFence*, VkBool32, u64);
using PfnQueueSubmit = VkResult(*)(VkQueue, u32, const VkSubmitInfo*, VkFence);

}
