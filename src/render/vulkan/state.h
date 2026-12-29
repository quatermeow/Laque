#pragma once

#include "render/vulkan/abiext.h"
#include <draw.h>
#include <vector>

namespace laque::vk {

struct VkQuadVert {
    f32 x, y;
    f32 r, g, b, a;
    f32 rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL;
    f32 bdrT, bdrR, bdrB, bdrL;
    f32 c2r, c2g, c2b, c2a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
    f32 u0, v0, u1, v1;
    f32 kind, opacity, gradMode, cornerSmooth;
    f32 shdOx, shdOy, shdBlur, shdSpread;
    f32 rotRad, scaleX, scaleY, gradAngle;
    f32 br, bg, bb, ba;
};

struct VkGlyphVert {
    f32 x, y, u, v;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct VkTriVert {
    f32 x, y;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct VkFxVert {
    f32 x, y, u, v;
    f32 rx, ry, rw, rh;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
    f32 rTL, rTR, rBR, rBL;
    f32 op, em, time, dpi;
    f32 mx, my, vw, vh;
    f32 p0[4];
    f32 p1[4];
    f32 p2[4];
    f32 p3[4];
};

struct VkGpuTex {
    VkImage image = 0;
    VkDeviceMemory mem = 0;
    VkImageView view = 0;
    VkDescriptorSet dset = 0;
    u32 w = 0;
    u32 h = 0;
    u32 fmt = 0;
};

struct VkGpuBuf {
    VkBuffer buf = 0;
    VkDeviceMemory mem = 0;
    void* mapped = nullptr;
    VkDeviceSize size = 0;
};

struct VkProcs {
    PfnGetInstanceProcAddr getInstProc = nullptr;
    PfnDestroyInstance destroyInst = nullptr;
    PfnEnumPhys enumPhys = nullptr;
    PfnGetQueueFam getQueueFam = nullptr;
    PfnGetMemProps getMemProps = nullptr;
    PfnCreateDevice createDevice = nullptr;
    PfnDestroyDevice destroyDevice = nullptr;
    PfnGetDeviceQueue getDeviceQueue = nullptr;
    PfnDeviceWaitIdle waitIdle = nullptr;
#if defined(_WIN32)
    PfnCreateWin32Surface createWin32Surf = nullptr;
#endif
    PfnCreateXlibSurface createXlibSurf = nullptr;
    PfnCreateWaylandSurface createWaylandSurf = nullptr;
    PfnCreateMetalSurface createMetalSurf = nullptr;
    PfnCreateAndroidSurface createAndroidSurf = nullptr;
    PfnDestroySurface destroySurface = nullptr;
    PfnGetSurfSupport getSurfSupport = nullptr;
    PfnGetSurfCaps getSurfCaps = nullptr;
    PfnGetSurfFormats getSurfFormats = nullptr;
    PfnCreateSwap createSwap = nullptr;
    PfnDestroySwap destroySwap = nullptr;
    PfnGetSwapImages getSwapImages = nullptr;
    PfnAcquireNext acquireNext = nullptr;
    PfnQueuePresent queuePresent = nullptr;
    PfnCreateBuffer createBuffer = nullptr;
    PfnDestroyBuffer destroyBuffer = nullptr;
    PfnGetBufMemReq getBufMemReq = nullptr;
    PfnCreateImage createImage = nullptr;
    PfnDestroyImage destroyImage = nullptr;
    PfnGetImgMemReq getImgMemReq = nullptr;
    PfnCreateImageView createImageView = nullptr;
    PfnDestroyImageView destroyImageView = nullptr;
    PfnCreateSampler createSampler = nullptr;
    PfnDestroySampler destroySampler = nullptr;
    PfnAllocMem allocMem = nullptr;
    PfnFreeMem freeMem = nullptr;
    PfnBindBufMem bindBufMem = nullptr;
    PfnBindImgMem bindImgMem = nullptr;
    PfnMapMem mapMem = nullptr;
    PfnUnmapMem unmapMem = nullptr;
    PfnCreateShaderModule createShader = nullptr;
    PfnDestroyShaderModule destroyShader = nullptr;
    PfnCreateDescSetLayout createDescLayout = nullptr;
    PfnDestroyDescSetLayout destroyDescLayout = nullptr;
    PfnCreatePipeLayout createPipeLayout = nullptr;
    PfnDestroyPipeLayout destroyPipeLayout = nullptr;
    PfnCreateDescPool createDescPool = nullptr;
    PfnDestroyDescPool destroyDescPool = nullptr;
    PfnAllocDescSets allocDescSets = nullptr;
    PfnUpdateDescSets updateDescSets = nullptr;
    PfnCreateRenderPass createRenderPass = nullptr;
    PfnDestroyRenderPass destroyRenderPass = nullptr;
    PfnCreateFramebuffer createFramebuffer = nullptr;
    PfnDestroyFramebuffer destroyFramebuffer = nullptr;
    PfnCreateGraphicsPipes createGraphicsPipes = nullptr;
    PfnDestroyPipeline destroyPipeline = nullptr;
    PfnCreateCmdPool createCmdPool = nullptr;
    PfnDestroyCmdPool destroyCmdPool = nullptr;
    PfnAllocCmdBufs allocCmdBufs = nullptr;
    PfnResetCmdBuf resetCmdBuf = nullptr;
    PfnBeginCmdBuf beginCmdBuf = nullptr;
    PfnEndCmdBuf endCmdBuf = nullptr;
    PfnCmdBeginRP cmdBeginRP = nullptr;
    PfnCmdEndRP cmdEndRP = nullptr;
    PfnCmdBindPipe cmdBindPipe = nullptr;
    PfnCmdBindDescSets cmdBindDescSets = nullptr;
    PfnCmdBindVBs cmdBindVBs = nullptr;
    PfnCmdSetViewport cmdSetViewport = nullptr;
    PfnCmdSetScissor cmdSetScissor = nullptr;
    PfnCmdPushConstants cmdPushConstants = nullptr;
    PfnCmdDraw cmdDraw = nullptr;
    PfnCmdBarrier cmdBarrier = nullptr;
    PfnCmdCopyBufToImg cmdCopyBufToImg = nullptr;
    PfnCmdCopyImgToBuf cmdCopyImgToBuf = nullptr;
    PfnCreateSem createSem = nullptr;
    PfnDestroySem destroySem = nullptr;
    PfnCreateFence createFence = nullptr;
    PfnDestroyFence destroyFence = nullptr;
    PfnResetFences resetFences = nullptr;
    PfnWaitFences waitFences = nullptr;
    PfnQueueSubmit queueSubmit = nullptr;

    void load(VkInstance inst);
};

struct VkGpuState {
    VkProcs p{};
    VkInstance inst = nullptr;
    VkSurfaceKHR surface = 0;
    VkPhysicalDevice phys = nullptr;
    VkDevice dev = nullptr;
    VkQueue queue = nullptr;
    u32 qFam = 0;
    VkPhysicalDeviceMemoryProperties memProps{};
    VkSwapchainKHR swap = 0;
    u32 swapFmt = kFormatB8G8R8A8Unorm;
    bool swapSrgb = false;
    u32 w = 1280;
    u32 h = 800;
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;
    VkRenderPass renderPass = 0;
    VkDescriptorSetLayout descLayout = 0;
    VkPipelineLayout pipeLayout = 0;
    VkDescriptorPool descPool = 0;
    VkSampler sampler = 0;
    VkPipeline quadPipe = 0;
    VkPipeline glyphPipe = 0;
    VkPipeline triPipe = 0;
    VkPipeline fxPipes[7] = {};
    VkCommandPool pool = 0;
    VkCommandBuffer cmd = nullptr;
    VkSemaphore semImg = 0;
    VkSemaphore semDone = 0;
    VkFence fence = 0;
    VkGpuBuf qBuf{};
    VkGpuBuf gBuf{};
    VkGpuBuf tBuf{};
    VkGpuBuf fBuf{};
    VkGpuTex whiteTex{};
    VkGpuTex atlasTex{};
    std::vector<VkGpuTex> textures;
    std::vector<u32> fxKinds;
};

u32 findMemType(const VkGpuState& st, u32 bits, VkFlags want);
bool ensureHostBuf(VkGpuState& st, VkGpuBuf& b, VkDeviceSize need, VkFlags usage);
void destroyBuf(VkGpuState& st, VkGpuBuf& b);
bool createGpuTex(VkGpuState& st, VkGpuTex& tex, u32 w, u32 h, u32 fmt, const void* pixels, u32 pixelStrideBytes);
bool uploadGpuTex(VkGpuState& st, VkGpuTex& tex, u32 x, u32 y, u32 w, u32 h, const void* pixels, u32 rowBytes);
void destroyGpuTex(VkGpuState& st, VkGpuTex& tex);
bool createVkPipelines(VkGpuState& st);
void destroyVkPipelines(VkGpuState& st);
void uploadVkVerts(VkGpuState& st, const DrawList& list,
    std::vector<VkQuadVert>& qVerts, std::vector<VkGlyphVert>& gVerts,
    std::vector<VkTriVert>& tVerts, std::vector<VkFxVert>& fVerts);

}
