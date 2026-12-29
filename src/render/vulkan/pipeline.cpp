#include "render/vulkan/spvfxa.h"
#include "render/vulkan/spvfxb.h"
#include "render/vulkan/spvfxc.h"
#include "render/vulkan/spvprim.h"
#include "render/vulkan/spvquad.h"
#include "render/vulkan/state.h"
#include <cstddef>
#include <cstring>

namespace laque::vk {

void VkProcs::load(VkInstance inst) {
    auto g = [&](const char* n) { return getInstProc(inst, n); };
    destroyInst = reinterpret_cast<PfnDestroyInstance>(g("vkDestroyInstance"));
    enumPhys = reinterpret_cast<PfnEnumPhys>(g("vkEnumeratePhysicalDevices"));
    getQueueFam = reinterpret_cast<PfnGetQueueFam>(g("vkGetPhysicalDeviceQueueFamilyProperties"));
    getMemProps = reinterpret_cast<PfnGetMemProps>(g("vkGetPhysicalDeviceMemoryProperties"));
    createDevice = reinterpret_cast<PfnCreateDevice>(g("vkCreateDevice"));
    destroyDevice = reinterpret_cast<PfnDestroyDevice>(g("vkDestroyDevice"));
    getDeviceQueue = reinterpret_cast<PfnGetDeviceQueue>(g("vkGetDeviceQueue"));
    waitIdle = reinterpret_cast<PfnDeviceWaitIdle>(g("vkDeviceWaitIdle"));
#if defined(_WIN32)
    createWin32Surf = reinterpret_cast<PfnCreateWin32Surface>(g("vkCreateWin32SurfaceKHR"));
#endif
    createXlibSurf = reinterpret_cast<PfnCreateXlibSurface>(g("vkCreateXlibSurfaceKHR"));
    createWaylandSurf = reinterpret_cast<PfnCreateWaylandSurface>(g("vkCreateWaylandSurfaceKHR"));
    createMetalSurf = reinterpret_cast<PfnCreateMetalSurface>(g("vkCreateMetalSurfaceEXT"));
    createAndroidSurf = reinterpret_cast<PfnCreateAndroidSurface>(g("vkCreateAndroidSurfaceKHR"));
    destroySurface = reinterpret_cast<PfnDestroySurface>(g("vkDestroySurfaceKHR"));
    getSurfSupport = reinterpret_cast<PfnGetSurfSupport>(g("vkGetPhysicalDeviceSurfaceSupportKHR"));
    getSurfCaps = reinterpret_cast<PfnGetSurfCaps>(g("vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
    getSurfFormats = reinterpret_cast<PfnGetSurfFormats>(g("vkGetPhysicalDeviceSurfaceFormatsKHR"));
    createSwap = reinterpret_cast<PfnCreateSwap>(g("vkCreateSwapchainKHR"));
    destroySwap = reinterpret_cast<PfnDestroySwap>(g("vkDestroySwapchainKHR"));
    getSwapImages = reinterpret_cast<PfnGetSwapImages>(g("vkGetSwapchainImagesKHR"));
    acquireNext = reinterpret_cast<PfnAcquireNext>(g("vkAcquireNextImageKHR"));
    queuePresent = reinterpret_cast<PfnQueuePresent>(g("vkQueuePresentKHR"));
    createBuffer = reinterpret_cast<PfnCreateBuffer>(g("vkCreateBuffer"));
    destroyBuffer = reinterpret_cast<PfnDestroyBuffer>(g("vkDestroyBuffer"));
    getBufMemReq = reinterpret_cast<PfnGetBufMemReq>(g("vkGetBufferMemoryRequirements"));
    createImage = reinterpret_cast<PfnCreateImage>(g("vkCreateImage"));
    destroyImage = reinterpret_cast<PfnDestroyImage>(g("vkDestroyImage"));
    getImgMemReq = reinterpret_cast<PfnGetImgMemReq>(g("vkGetImageMemoryRequirements"));
    createImageView = reinterpret_cast<PfnCreateImageView>(g("vkCreateImageView"));
    destroyImageView = reinterpret_cast<PfnDestroyImageView>(g("vkDestroyImageView"));
    createSampler = reinterpret_cast<PfnCreateSampler>(g("vkCreateSampler"));
    destroySampler = reinterpret_cast<PfnDestroySampler>(g("vkDestroySampler"));
    allocMem = reinterpret_cast<PfnAllocMem>(g("vkAllocateMemory"));
    freeMem = reinterpret_cast<PfnFreeMem>(g("vkFreeMemory"));
    bindBufMem = reinterpret_cast<PfnBindBufMem>(g("vkBindBufferMemory"));
    bindImgMem = reinterpret_cast<PfnBindImgMem>(g("vkBindImageMemory"));
    mapMem = reinterpret_cast<PfnMapMem>(g("vkMapMemory"));
    unmapMem = reinterpret_cast<PfnUnmapMem>(g("vkUnmapMemory"));
    createShader = reinterpret_cast<PfnCreateShaderModule>(g("vkCreateShaderModule"));
    destroyShader = reinterpret_cast<PfnDestroyShaderModule>(g("vkDestroyShaderModule"));
    createDescLayout = reinterpret_cast<PfnCreateDescSetLayout>(g("vkCreateDescriptorSetLayout"));
    destroyDescLayout = reinterpret_cast<PfnDestroyDescSetLayout>(g("vkDestroyDescriptorSetLayout"));
    createPipeLayout = reinterpret_cast<PfnCreatePipeLayout>(g("vkCreatePipelineLayout"));
    destroyPipeLayout = reinterpret_cast<PfnDestroyPipeLayout>(g("vkDestroyPipelineLayout"));
    createDescPool = reinterpret_cast<PfnCreateDescPool>(g("vkCreateDescriptorPool"));
    destroyDescPool = reinterpret_cast<PfnDestroyDescPool>(g("vkDestroyDescriptorPool"));
    allocDescSets = reinterpret_cast<PfnAllocDescSets>(g("vkAllocateDescriptorSets"));
    updateDescSets = reinterpret_cast<PfnUpdateDescSets>(g("vkUpdateDescriptorSets"));
    createRenderPass = reinterpret_cast<PfnCreateRenderPass>(g("vkCreateRenderPass"));
    destroyRenderPass = reinterpret_cast<PfnDestroyRenderPass>(g("vkDestroyRenderPass"));
    createFramebuffer = reinterpret_cast<PfnCreateFramebuffer>(g("vkCreateFramebuffer"));
    destroyFramebuffer = reinterpret_cast<PfnDestroyFramebuffer>(g("vkDestroyFramebuffer"));
    createGraphicsPipes = reinterpret_cast<PfnCreateGraphicsPipes>(g("vkCreateGraphicsPipelines"));
    destroyPipeline = reinterpret_cast<PfnDestroyPipeline>(g("vkDestroyPipeline"));
    createCmdPool = reinterpret_cast<PfnCreateCmdPool>(g("vkCreateCommandPool"));
    destroyCmdPool = reinterpret_cast<PfnDestroyCmdPool>(g("vkDestroyCommandPool"));
    allocCmdBufs = reinterpret_cast<PfnAllocCmdBufs>(g("vkAllocateCommandBuffers"));
    resetCmdBuf = reinterpret_cast<PfnResetCmdBuf>(g("vkResetCommandBuffer"));
    beginCmdBuf = reinterpret_cast<PfnBeginCmdBuf>(g("vkBeginCommandBuffer"));
    endCmdBuf = reinterpret_cast<PfnEndCmdBuf>(g("vkEndCommandBuffer"));
    cmdBeginRP = reinterpret_cast<PfnCmdBeginRP>(g("vkCmdBeginRenderPass"));
    cmdEndRP = reinterpret_cast<PfnCmdEndRP>(g("vkCmdEndRenderPass"));
    cmdBindPipe = reinterpret_cast<PfnCmdBindPipe>(g("vkCmdBindPipeline"));
    cmdBindDescSets = reinterpret_cast<PfnCmdBindDescSets>(g("vkCmdBindDescriptorSets"));
    cmdBindVBs = reinterpret_cast<PfnCmdBindVBs>(g("vkCmdBindVertexBuffers"));
    cmdSetViewport = reinterpret_cast<PfnCmdSetViewport>(g("vkCmdSetViewport"));
    cmdSetScissor = reinterpret_cast<PfnCmdSetScissor>(g("vkCmdSetScissor"));
    cmdPushConstants = reinterpret_cast<PfnCmdPushConstants>(g("vkCmdPushConstants"));
    cmdDraw = reinterpret_cast<PfnCmdDraw>(g("vkCmdDraw"));
    cmdBarrier = reinterpret_cast<PfnCmdBarrier>(g("vkCmdPipelineBarrier"));
    cmdCopyBufToImg = reinterpret_cast<PfnCmdCopyBufToImg>(g("vkCmdCopyBufferToImage"));
    cmdCopyImgToBuf = reinterpret_cast<PfnCmdCopyImgToBuf>(g("vkCmdCopyImageToBuffer"));
    createSem = reinterpret_cast<PfnCreateSem>(g("vkCreateSemaphore"));
    destroySem = reinterpret_cast<PfnDestroySem>(g("vkDestroySemaphore"));
    createFence = reinterpret_cast<PfnCreateFence>(g("vkCreateFence"));
    destroyFence = reinterpret_cast<PfnDestroyFence>(g("vkDestroyFence"));
    resetFences = reinterpret_cast<PfnResetFences>(g("vkResetFences"));
    waitFences = reinterpret_cast<PfnWaitFences>(g("vkWaitForFences"));
    queueSubmit = reinterpret_cast<PfnQueueSubmit>(g("vkQueueSubmit"));
}

u32 findMemType(const VkGpuState& st, u32 bits, VkFlags want) {
    for (u32 i = 0; i < st.memProps.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && ((st.memProps.memoryTypes[i].propertyFlags & want) == want)) return i;
    }
    return 0xFFFFFFFFu;
}

bool ensureHostBuf(VkGpuState& st, VkGpuBuf& b, VkDeviceSize need, VkFlags usage) {
    if (b.buf && b.size >= need && b.mapped) return true;
    destroyBuf(st, b);
    VkDeviceSize sz = need < 65536u ? 65536u : need * 2u;
    VkBufferCreateInfo bci{ kSTypeBufferCI, nullptr, 0, sz, usage, kSharingExclusive, 0, nullptr };
    if (st.p.createBuffer(st.dev, &bci, nullptr, &b.buf) != kSuccess) return false;
    VkMemoryRequirements mr{};
    st.p.getBufMemReq(st.dev, b.buf, &mr);
    u32 idx = findMemType(st, mr.memoryTypeBits, kMemHostVisible | kMemHostCoherent);
    if (idx == 0xFFFFFFFFu) { destroyBuf(st, b); return false; }
    VkMemoryAllocateInfo mai{ kSTypeMemAllocInfo, nullptr, mr.size, idx };
    if (st.p.allocMem(st.dev, &mai, nullptr, &b.mem) != kSuccess) { destroyBuf(st, b); return false; }
    st.p.bindBufMem(st.dev, b.buf, b.mem, 0);
    if (st.p.mapMem(st.dev, b.mem, 0, sz, 0, &b.mapped) != kSuccess) { destroyBuf(st, b); return false; }
    b.size = sz;
    return true;
}

void destroyBuf(VkGpuState& st, VkGpuBuf& b) {
    if (!st.dev) return;
    if (b.mapped && b.mem && st.p.unmapMem) { st.p.unmapMem(st.dev, b.mem); b.mapped = nullptr; }
    if (b.buf && st.p.destroyBuffer) { st.p.destroyBuffer(st.dev, b.buf, nullptr); b.buf = 0; }
    if (b.mem && st.p.freeMem) { st.p.freeMem(st.dev, b.mem, nullptr); b.mem = 0; }
    b.size = 0;
}

namespace {

bool runOneShot(VkGpuState& st, void (*record)(VkGpuState&, VkCommandBuffer, void*), void* user) {
    st.p.resetCmdBuf(st.cmd, 0);
    VkCommandBufferBeginInfo bi{ kSTypeCmdBufBeginInfo, nullptr, kCmdBufOneTime, nullptr };
    if (st.p.beginCmdBuf(st.cmd, &bi) != kSuccess) return false;
    record(st, st.cmd, user);
    st.p.endCmdBuf(st.cmd);
    st.p.resetFences(st.dev, 1, &st.fence);
    VkSubmitInfo si{ kSTypeSubmitInfo, nullptr, 0, nullptr, nullptr, 1, &st.cmd, 0, nullptr };
    if (st.p.queueSubmit(st.queue, 1, &si, st.fence) != kSuccess) return false;
    return st.p.waitFences(st.dev, 1, &st.fence, 1, ~0ull) == kSuccess;
}

struct UploadArgs {
    VkBuffer buf;
    VkImage img;
    u32 x, y, w, h;
};

void recordUpload(VkGpuState& st, VkCommandBuffer cmd, void* ptr) {
    const auto* a = static_cast<const UploadArgs*>(ptr);
    VkImageSubresourceRange rng{ kImageAspectColor, 0, 1, 0, 1 };
    VkImageMemoryBarrier b0{ kSTypeImageMemBarrier, nullptr, 0, kAccessTransferWrite,
        kImageLayoutUndefined, kImageLayoutTransferDst, ~0u, ~0u, a->img, rng };
    st.p.cmdBarrier(cmd, kPipelineStageTop, kPipelineStageTransfer, 0, 0, nullptr, 0, nullptr, 1, &b0);
    VkBufferImageCopy bic{};
    bic.imageSubresource = { kImageAspectColor, 0, 0, 1 };
    bic.imageOffset = { static_cast<i32>(a->x), static_cast<i32>(a->y), 0 };
    bic.imageExtent = { a->w, a->h, 1 };
    st.p.cmdCopyBufToImg(cmd, a->buf, a->img, kImageLayoutTransferDst, 1, &bic);
    VkImageMemoryBarrier b1{ kSTypeImageMemBarrier, nullptr, kAccessTransferWrite, kAccessShaderRead,
        kImageLayoutTransferDst, kImageLayoutShaderReadOnly, ~0u, ~0u, a->img, rng };
    st.p.cmdBarrier(cmd, kPipelineStageTransfer, kPipelineStageFrag, 0, 0, nullptr, 0, nullptr, 1, &b1);
}

VkShaderModule makeModule(VkGpuState& st, const u32* code, size_t bytes) {
    VkShaderModuleCreateInfo ci{ kSTypeShaderModuleCI, nullptr, 0, bytes, code };
    VkShaderModule mod = 0;
    return st.p.createShader(st.dev, &ci, nullptr, &mod) == kSuccess ? mod : 0;
}

VkPipeline makePipe(VkGpuState& st, VkShaderModule vs, VkShaderModule fs,
    u32 stride, const VkVertexInputAttributeDescription* attrs, u32 attrCount) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { kSTypePipeShaderStageCI, nullptr, 0, kShaderStageVertex, vs, "main", nullptr },
        { kSTypePipeShaderStageCI, nullptr, 0, kShaderStageFragment, fs, "main", nullptr },
    };
    VkVertexInputBindingDescription bind{ 0, stride, 0 };
    VkPipelineVertexInputStateCreateInfo vi{ kSTypePipeVertexInputCI, nullptr, 0, 1, &bind, attrCount, attrs };
    VkPipelineInputAssemblyStateCreateInfo ia{ kSTypePipeInputAsmCI, nullptr, 0, 3, 0 };
    VkPipelineViewportStateCreateInfo vp{ kSTypePipeViewportCI, nullptr, 0, 1, nullptr, 1, nullptr };
    VkPipelineRasterizationStateCreateInfo rs{ kSTypePipeRasterCI, nullptr, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1.0f };
    VkPipelineMultisampleStateCreateInfo ms{ kSTypePipeMsaaCI, nullptr, 0, 1, 0, 0.0f, nullptr, 0, 0 };
    VkPipelineColorBlendAttachmentState ba{ 1, 1, 7, 0, 1, 7, 0, 15 };
    VkPipelineColorBlendStateCreateInfo cb{ kSTypePipeColorBlendCI, nullptr, 0, 0, 0, 1, &ba, { 0, 0, 0, 0 } };
    u32 dyns[2] = { 0, 1 };
    VkPipelineDynamicStateCreateInfo ds{ kSTypePipeDynamicCI, nullptr, 0, 2, dyns };
    VkGraphicsPipelineCreateInfo gp{ kSTypeGraphicsPipeCI, nullptr, 0, 2, stages, &vi, &ia, nullptr, &vp, &rs, &ms, nullptr, &cb, &ds, st.pipeLayout, st.renderPass, 0, 0, -1 };
    VkPipeline out = 0;
    return st.p.createGraphicsPipes(st.dev, 0, 1, &gp, nullptr, &out) == kSuccess ? out : 0;
}

}

bool createGpuTex(VkGpuState& st, VkGpuTex& tex, u32 w, u32 h, u32 fmt, const void* pixels, u32 pixelStrideBytes) {
    destroyGpuTex(st, tex);
    VkImageCreateInfo ici{ kSTypeImageCI, nullptr, 0, 1, fmt, { w, h, 1 }, 1, 1, 1, 0,
        kImageUsageTransferDst | kImageUsageSampled, kSharingExclusive, 0, nullptr, kImageLayoutUndefined };
    if (st.p.createImage(st.dev, &ici, nullptr, &tex.image) != kSuccess) return false;
    VkMemoryRequirements mr{};
    st.p.getImgMemReq(st.dev, tex.image, &mr);
    u32 idx = findMemType(st, mr.memoryTypeBits, kMemDeviceLocal);
    if (idx == 0xFFFFFFFFu) idx = findMemType(st, mr.memoryTypeBits, kMemHostVisible);
    if (idx == 0xFFFFFFFFu) { destroyGpuTex(st, tex); return false; }
    VkMemoryAllocateInfo mai{ kSTypeMemAllocInfo, nullptr, mr.size, idx };
    if (st.p.allocMem(st.dev, &mai, nullptr, &tex.mem) != kSuccess) { destroyGpuTex(st, tex); return false; }
    st.p.bindImgMem(st.dev, tex.image, tex.mem, 0);
    VkImageViewCreateInfo iv{ kSTypeImageViewCI, nullptr, 0, tex.image, 1, fmt, { 0, 0, 0, 0 }, { kImageAspectColor, 0, 1, 0, 1 } };
    if (st.p.createImageView(st.dev, &iv, nullptr, &tex.view) != kSuccess) { destroyGpuTex(st, tex); return false; }
    VkDescriptorSetAllocateInfo ai{ kSTypeDescSetAllocInfo, nullptr, st.descPool, 1, &st.descLayout };
    if (st.p.allocDescSets(st.dev, &ai, &tex.dset) != kSuccess) { destroyGpuTex(st, tex); return false; }
    VkDescriptorImageInfo di{ st.sampler, tex.view, kImageLayoutShaderReadOnly };
    VkWriteDescriptorSet wd{ kSTypeWriteDescSet, nullptr, tex.dset, 0, 0, 1, kDescTypeCombinedImgSampler, &di, nullptr, nullptr };
    st.p.updateDescSets(st.dev, 1, &wd, 0, nullptr);
    tex.w = w; tex.h = h; tex.fmt = fmt;
    if (pixels) return uploadGpuTex(st, tex, 0, 0, w, h, pixels, w * pixelStrideBytes);
    return true;
}

bool uploadGpuTex(VkGpuState& st, VkGpuTex& tex, u32 x, u32 y, u32 w, u32 h, const void* pixels, u32 rowBytes) {
    if (!tex.image || !pixels || w == 0 || h == 0) return false;
    VkDeviceSize bytes = static_cast<VkDeviceSize>(rowBytes) * h;
    VkGpuBuf stage{};
    if (!ensureHostBuf(st, stage, bytes, kBufferTransferSrc)) return false;
    std::memcpy(stage.mapped, pixels, static_cast<size_t>(bytes));
    UploadArgs a{ stage.buf, tex.image, x, y, w, h };
    bool ok = runOneShot(st, recordUpload, &a);
    destroyBuf(st, stage);
    return ok;
}

void destroyGpuTex(VkGpuState& st, VkGpuTex& tex) {
    if (!st.dev) return;
    if (tex.view && st.p.destroyImageView) st.p.destroyImageView(st.dev, tex.view, nullptr);
    if (tex.image && st.p.destroyImage) st.p.destroyImage(st.dev, tex.image, nullptr);
    if (tex.mem && st.p.freeMem) st.p.freeMem(st.dev, tex.mem, nullptr);
    tex = {};
}

bool createVkPipelines(VkGpuState& st) {
    VkAttachmentDescription att{ 0, st.swapFmt, 1, 1, 0, 2, 1, kImageLayoutUndefined, kImageLayoutPresentSrc };
    VkAttachmentReference ref{ 0, 2 };
    VkSubpassDescription sub{ 0, 0, 0, nullptr, 1, &ref, nullptr, nullptr, 0, nullptr };
    VkSubpassDependency dep{ ~0u, 0, kPipelineStageColorOut, kPipelineStageColorOut, 0, kAccessColorWrite, 0 };
    VkRenderPassCreateInfo rpci{ kSTypeRenderPassCI, nullptr, 0, 1, &att, 1, &sub, 1, &dep };
    if (st.p.createRenderPass(st.dev, &rpci, nullptr, &st.renderPass) != kSuccess) return false;

    VkDescriptorSetLayoutBinding b0{ 0, kDescTypeCombinedImgSampler, 1, kShaderStageFragment, nullptr };
    VkDescriptorSetLayoutCreateInfo dlci{ kSTypeDescSetLayoutCI, nullptr, 0, 1, &b0 };
    if (st.p.createDescLayout(st.dev, &dlci, nullptr, &st.descLayout) != kSuccess) return false;

    VkPushConstantRange pcr{ kShaderStageVertex | kShaderStageFragment, 0, 16 };
    VkPipelineLayoutCreateInfo plci{ kSTypePipeLayoutCI, nullptr, 0, 1, &st.descLayout, 1, &pcr };
    if (st.p.createPipeLayout(st.dev, &plci, nullptr, &st.pipeLayout) != kSuccess) return false;

    VkDescriptorPoolSize ps{ kDescTypeCombinedImgSampler, 256 };
    VkDescriptorPoolCreateInfo dpci{ kSTypeDescPoolCI, nullptr, 0, 256, 1, &ps };
    if (st.p.createDescPool(st.dev, &dpci, nullptr, &st.descPool) != kSuccess) return false;

    VkSamplerCreateInfo sci{ kSTypeSamplerCI, nullptr, 0, 1, 1, 0, 2, 2, 2, 0.0f, 0, 1.0f, 0, 0, 0.0f, 0.0f, 0, 0 };
    if (st.p.createSampler(st.dev, &sci, nullptr, &st.sampler) != kSuccess) return false;

    VkShaderModule qv = makeModule(st, kSpvQuadVS, sizeof(kSpvQuadVS));
    VkShaderModule qf = makeModule(st, kSpvQuadFS, sizeof(kSpvQuadFS));
    VkShaderModule gv = makeModule(st, kSpvGlyphVS, sizeof(kSpvGlyphVS));
    VkShaderModule gf = makeModule(st, kSpvGlyphFS, sizeof(kSpvGlyphFS));
    VkShaderModule tv = makeModule(st, kSpvTriVS, sizeof(kSpvTriVS));
    VkShaderModule tf = makeModule(st, kSpvTriFS, sizeof(kSpvTriFS));

    const VkVertexInputAttributeDescription qAttrs[] = {
        { 0, 0, 103, offsetof(VkQuadVert, x) },
        { 1, 0, 109, offsetof(VkQuadVert, r) },
        { 2, 0, 109, offsetof(VkQuadVert, rx) },
        { 3, 0, 109, offsetof(VkQuadVert, radTL) },
        { 4, 0, 109, offsetof(VkQuadVert, bdrT) },
        { 5, 0, 109, offsetof(VkQuadVert, c2r) },
        { 6, 0, 109, offsetof(VkQuadVert, cx) },
        { 7, 0, 109, offsetof(VkQuadVert, crTL) },
        { 8, 0, 109, offsetof(VkQuadVert, u0) },
        { 9, 0, 109, offsetof(VkQuadVert, kind) },
        { 10, 0, 109, offsetof(VkQuadVert, shdOx) },
        { 11, 0, 109, offsetof(VkQuadVert, rotRad) },
        { 12, 0, 109, offsetof(VkQuadVert, br) },
    };
    const VkVertexInputAttributeDescription gAttrs[] = {
        { 0, 0, 103, offsetof(VkGlyphVert, x) },
        { 1, 0, 103, offsetof(VkGlyphVert, u) },
        { 2, 0, 109, offsetof(VkGlyphVert, r) },
        { 3, 0, 109, offsetof(VkGlyphVert, cx) },
        { 4, 0, 109, offsetof(VkGlyphVert, crTL) },
    };
    const VkVertexInputAttributeDescription tAttrs[] = {
        { 0, 0, 103, offsetof(VkTriVert, x) },
        { 1, 0, 109, offsetof(VkTriVert, r) },
        { 2, 0, 109, offsetof(VkTriVert, cx) },
        { 3, 0, 109, offsetof(VkTriVert, crTL) },
    };

    if (qv && qf) st.quadPipe = makePipe(st, qv, qf, sizeof(VkQuadVert), qAttrs, 13);
    if (gv && gf) st.glyphPipe = makePipe(st, gv, gf, sizeof(VkGlyphVert), gAttrs, 5);
    if (tv && tf) st.triPipe = makePipe(st, tv, tf, sizeof(VkTriVert), tAttrs, 4);

    VkShaderModule fv = makeModule(st, kSpvFxVS, sizeof(kSpvFxVS));
    const VkVertexInputAttributeDescription fAttrs[] = {
        { 0, 0, 103, offsetof(VkFxVert, x) },
        { 1, 0, 103, offsetof(VkFxVert, u) },
        { 2, 0, 109, offsetof(VkFxVert, rx) },
        { 3, 0, 109, offsetof(VkFxVert, cx) },
        { 4, 0, 109, offsetof(VkFxVert, crTL) },
        { 5, 0, 109, offsetof(VkFxVert, rTL) },
        { 6, 0, 109, offsetof(VkFxVert, op) },
        { 7, 0, 109, offsetof(VkFxVert, mx) },
        { 8, 0, 109, offsetof(VkFxVert, p0) },
        { 9, 0, 109, offsetof(VkFxVert, p1) },
        { 10, 0, 109, offsetof(VkFxVert, p2) },
        { 11, 0, 109, offsetof(VkFxVert, p3) },
    };
    const u32* fxCode[7] = { kSpvFx0, kSpvFx1, kSpvFx2, kSpvFx3, kSpvFx4, kSpvFx5, kSpvFx6 };
    const size_t fxSize[7] = { sizeof(kSpvFx0), sizeof(kSpvFx1), sizeof(kSpvFx2), sizeof(kSpvFx3), sizeof(kSpvFx4), sizeof(kSpvFx5), sizeof(kSpvFx6) };
    if (fv) {
        for (u32 i = 0; i < 7u; ++i) {
            VkShaderModule fm = makeModule(st, fxCode[i], fxSize[i]);
            if (fm) {
                st.fxPipes[i] = makePipe(st, fv, fm, sizeof(VkFxVert), fAttrs, 12);
                st.p.destroyShader(st.dev, fm, nullptr);
            }
        }
        st.p.destroyShader(st.dev, fv, nullptr);
    }

    if (qv) st.p.destroyShader(st.dev, qv, nullptr);
    if (qf) st.p.destroyShader(st.dev, qf, nullptr);
    if (gv) st.p.destroyShader(st.dev, gv, nullptr);
    if (gf) st.p.destroyShader(st.dev, gf, nullptr);
    if (tv) st.p.destroyShader(st.dev, tv, nullptr);
    if (tf) st.p.destroyShader(st.dev, tf, nullptr);

    const u8 white[4] = { 255, 255, 255, 255 };
    createGpuTex(st, st.whiteTex, 1, 1, kFormatR8G8B8A8Unorm, white, 4);
    return st.quadPipe && st.glyphPipe && st.triPipe;
}

void destroyVkPipelines(VkGpuState& st) {
    if (!st.dev) return;
    for (auto& t : st.textures) destroyGpuTex(st, t);
    st.textures.clear();
    destroyGpuTex(st, st.atlasTex);
    destroyGpuTex(st, st.whiteTex);
    destroyBuf(st, st.qBuf);
    destroyBuf(st, st.gBuf);
    destroyBuf(st, st.tBuf);
    destroyBuf(st, st.fBuf);
    for (u32 i = 0; i < 7u; ++i) {
        if (st.fxPipes[i]) { st.p.destroyPipeline(st.dev, st.fxPipes[i], nullptr); st.fxPipes[i] = 0; }
    }
    st.fxKinds.clear();
    if (st.quadPipe) { st.p.destroyPipeline(st.dev, st.quadPipe, nullptr); st.quadPipe = 0; }
    if (st.glyphPipe) { st.p.destroyPipeline(st.dev, st.glyphPipe, nullptr); st.glyphPipe = 0; }
    if (st.triPipe) { st.p.destroyPipeline(st.dev, st.triPipe, nullptr); st.triPipe = 0; }
    if (st.sampler) { st.p.destroySampler(st.dev, st.sampler, nullptr); st.sampler = 0; }
    if (st.descPool) { st.p.destroyDescPool(st.dev, st.descPool, nullptr); st.descPool = 0; }
    if (st.pipeLayout) { st.p.destroyPipeLayout(st.dev, st.pipeLayout, nullptr); st.pipeLayout = 0; }
    if (st.descLayout) { st.p.destroyDescLayout(st.dev, st.descLayout, nullptr); st.descLayout = 0; }
    if (st.renderPass) { st.p.destroyRenderPass(st.dev, st.renderPass, nullptr); st.renderPass = 0; }
}

}
