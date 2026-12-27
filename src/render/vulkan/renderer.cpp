#include "render/png.h"
#include "render/registry.h"
#include "render/vulkan/abi.h"
#include "render/vulkan/raster.h"
#include <cstring>
#include <vector>

namespace laque {

namespace {

class VulkanRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        (void)transparent;
        m_hwnd = static_cast<HWND>(nativeWindow);
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;

        m_lib = LoadLibraryA("vulkan-1.dll");
        if (!m_lib) return false;
        m_getInstProc = reinterpret_cast<vk::PfnGetInstanceProcAddr>(GetProcAddress(m_lib, "vkGetInstanceProcAddr"));
        if (!m_getInstProc) return false;

        auto createInst = reinterpret_cast<vk::PfnCreateInstance>(m_getInstProc(nullptr, "vkCreateInstance"));
        if (!createInst) return false;

        vk::VkApplicationInfo app{};
        app.sType = vk::kSTypeAppInfo;
        app.pApplicationName = "Laque";
        app.pEngineName = "Laque";
        app.apiVersion = vk::kApiVersion10;

        const char* instExts[] = { "VK_KHR_surface", "VK_KHR_win32_surface" };
        vk::VkInstanceCreateInfo ici{};
        ici.sType = vk::kSTypeInstanceCI;
        ici.pApplicationInfo = &app;
        ici.enabledExtensionCount = 2;
        ici.ppEnabledExtensionNames = instExts;
        if (createInst(&ici, nullptr, &m_inst) != vk::kSuccess || !m_inst) return false;

        loadInstProcs();
        if (!m_destroyInst || !m_enumPhys || !m_createWin32Surf || !m_createDevice) return false;

        vk::VkWin32SurfaceCreateInfoKHR sci{};
        sci.sType = vk::kSTypeWin32SurfaceCI;
        sci.hinstance = GetModuleHandle(nullptr);
        sci.hwnd = m_hwnd;
        if (m_createWin32Surf(m_inst, &sci, nullptr, &m_surface) != vk::kSuccess || !m_surface) return false;

        u32 devCount = 0;
        m_enumPhys(m_inst, &devCount, nullptr);
        if (devCount == 0) return false;
        std::vector<vk::VkPhysicalDevice> phys(devCount);
        m_enumPhys(m_inst, &devCount, phys.data());

        for (auto pd : phys) {
            u32 qCount = 0;
            m_getQueueFam(pd, &qCount, nullptr);
            std::vector<vk::VkQueueFamilyProperties> qps(qCount);
            m_getQueueFam(pd, &qCount, qps.data());
            for (u32 qi = 0; qi < qCount; ++qi) {
                vk::VkBool32 sup = 0;
                if ((qps[qi].queueFlags & vk::kQueueGraphicsBit) && m_getSurfSupport(pd, qi, m_surface, &sup) == vk::kSuccess && sup) {
                    m_phys = pd;
                    m_qFam = qi;
                    break;
                }
            }
            if (m_phys) break;
        }
        if (!m_phys) return false;

        f32 prio = 1.0f;
        vk::VkDeviceQueueCreateInfo qci{};
        qci.sType = vk::kSTypeDeviceQueueCI;
        qci.queueFamilyIndex = m_qFam;
        qci.queueCount = 1;
        qci.pQueuePriorities = &prio;

        const char* devExts[] = { "VK_KHR_swapchain" };
        vk::VkDeviceCreateInfo dci{};
        dci.sType = vk::kSTypeDeviceCI;
        dci.queueCreateInfoCount = 1;
        dci.pQueueCreateInfos = &qci;
        dci.enabledExtensionCount = 1;
        dci.ppEnabledExtensionNames = devExts;
        if (m_createDevice(m_phys, &dci, nullptr, &m_dev) != vk::kSuccess || !m_dev) return false;

        m_getDeviceQueue(m_dev, m_qFam, 0, &m_queue);
        m_getMemProps(m_phys, &m_memProps);

        vk::VkCommandPoolCreateInfo cpci{};
        cpci.sType = vk::kSTypeCmdPoolCI;
        cpci.flags = vk::kCmdPoolResetBit;
        cpci.queueFamilyIndex = m_qFam;
        if (m_createCmdPool(m_dev, &cpci, nullptr, &m_pool) != vk::kSuccess) return false;

        vk::VkCommandBufferAllocateInfo cbai{};
        cbai.sType = vk::kSTypeCmdBufAllocInfo;
        cbai.commandPool = m_pool;
        cbai.level = vk::kCmdBufPrimary;
        cbai.commandBufferCount = 1;
        if (m_allocCmdBufs(m_dev, &cbai, &m_cmd) != vk::kSuccess) return false;

        vk::VkSemaphoreCreateInfo smci{ vk::kSTypeSemaphoreCI, nullptr, 0 };
        vk::VkFenceCreateInfo fci{ vk::kSTypeFenceCI, nullptr, 0 };
        m_createSem(m_dev, &smci, nullptr, &m_semImg);
        m_createSem(m_dev, &smci, nullptr, &m_semDone);
        m_createFence(m_dev, &fci, nullptr, &m_fence);

        return createSwapchainAndStaging();
    }

    void shutdown() override {
        if (m_dev && m_waitIdle) m_waitIdle(m_dev);
        destroySwapchainAndStaging();
        if (m_dev) {
            if (m_fence && m_destroyFence) m_destroyFence(m_dev, m_fence, nullptr);
            if (m_semDone && m_destroySem) m_destroySem(m_dev, m_semDone, nullptr);
            if (m_semImg && m_destroySem) m_destroySem(m_dev, m_semImg, nullptr);
            if (m_pool && m_destroyCmdPool) m_destroyCmdPool(m_dev, m_pool, nullptr);
            if (m_destroyDevice) m_destroyDevice(m_dev, nullptr);
            m_dev = nullptr;
        }
        if (m_inst) {
            if (m_surface && m_destroySurface) m_destroySurface(m_inst, m_surface, nullptr);
            if (m_destroyInst) m_destroyInst(m_inst, nullptr);
            m_inst = nullptr;
        }
        if (m_lib) { FreeLibrary(m_lib); m_lib = nullptr; }
    }

    void resize(u32 width, u32 height) override {
        if (!m_dev || width == 0 || height == 0) return;
        if (width == m_w && height == m_h) return;
        m_waitIdle(m_dev);
        destroySwapchainAndStaging();
        m_w = width;
        m_h = height;
        createSwapchainAndStaging();
    }

    void render(const DrawList& list) override {
        if (!m_dev || !m_swap || !m_mapped) return;
        m_fb.resize(static_cast<size_t>(m_w) * m_h * 4u);
        vk::rasterDrawList(m_fb.data(), m_w, m_h, list, m_textures, m_fxKinds);
        std::memcpy(m_mapped, m_fb.data(), m_fb.size());
        m_hasFrame = true;
    }

    void present(bool vsync) override {
        (void)vsync;
        if (!m_dev || !m_swap || !m_hasFrame) return;
        u32 imgIdx = 0;
        if (m_acquireNext(m_dev, m_swap, ~0ull, m_semImg, 0, &imgIdx) != vk::kSuccess) return;
        vk::VkImage img = m_images[imgIdx];

        m_resetCmdBuf(m_cmd, 0);
        vk::VkCommandBufferBeginInfo bi{ vk::kSTypeCmdBufBeginInfo, nullptr, vk::kCmdBufOneTime, nullptr };
        m_beginCmdBuf(m_cmd, &bi);

        vk::VkImageSubresourceRange range{ vk::kImageAspectColor, 0, 1, 0, 1 };
        vk::VkImageMemoryBarrier toDst{ vk::kSTypeImageMemBarrier, nullptr, 0, vk::kAccessTransferWrite,
            vk::kImageLayoutUndefined, vk::kImageLayoutTransferDst, ~0u, ~0u, img, range };
        m_cmdBarrier(m_cmd, vk::kPipelineStageTop, vk::kPipelineStageTransfer, 0, 0, nullptr, 0, nullptr, 1, &toDst);

        vk::VkBufferImageCopy bic{};
        bic.imageSubresource = { vk::kImageAspectColor, 0, 0, 1 };
        bic.imageExtent = { m_w, m_h, 1 };
        m_cmdCopyBufToImg(m_cmd, m_stageBuf, img, vk::kImageLayoutTransferDst, 1, &bic);

        vk::VkImageMemoryBarrier toPres{ vk::kSTypeImageMemBarrier, nullptr, vk::kAccessTransferWrite, 0,
            vk::kImageLayoutTransferDst, vk::kImageLayoutPresentSrc, ~0u, ~0u, img, range };
        m_cmdBarrier(m_cmd, vk::kPipelineStageTransfer, vk::kPipelineStageBottom, 0, 0, nullptr, 0, nullptr, 1, &toPres);
        m_endCmdBuf(m_cmd);

        m_resetFences(m_dev, 1, &m_fence);
        vk::VkFlags waitStage = vk::kPipelineStageTransfer;
        vk::VkSubmitInfo si{ vk::kSTypeSubmitInfo, nullptr, 1, &m_semImg, &waitStage, 1, &m_cmd, 1, &m_semDone };
        if (m_queueSubmit(m_queue, 1, &si, m_fence) == vk::kSuccess) {
            m_waitFences(m_dev, 1, &m_fence, 1, ~0ull);
        }

        vk::VkPresentInfoKHR pi{ vk::kSTypePresentInfo, nullptr, 1, &m_semDone, 1, &m_swap, &imgIdx, nullptr };
        m_queuePresent(m_queue, &pi);
    }

    bool saveSnapshot(Str path) override {
        if (!m_hasFrame || m_fb.empty()) return false;
        return writePngBgra(path, m_w, m_h, m_fb.data(), m_w * 4u);
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        if (!rgba || width == 0 || height == 0) return kNoTexture;
        vk::VkTexSlot s{ width, height, { rgba, rgba + static_cast<size_t>(width) * height * 4u } };
        m_textures.push_back(std::move(s));
        return static_cast<TextureId>(m_textures.size());
    }
    TextureId loadTexture(Str path) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgba(path, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    TextureId loadTextureFromMemory(Span<const u8> data) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgbaFromMemory(data, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_textures.size()) return {};
        return { static_cast<f32>(m_textures[tex - 1].w), static_cast<f32>(m_textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_textures.size()) return;
        m_textures[tex - 1] = {};
    }
    ShaderId createShaderBuiltin(u32 builtinId) override {
        if (builtinId >= 7u) return kNoShader;
        m_fxKinds.push_back(builtinId);
        return static_cast<ShaderId>(m_fxKinds.size());
    }
    void destroyShader(ShaderId shader) override {
        if (shader == kNoShader || shader > m_fxKinds.size()) return;
        m_fxKinds[shader - 1] = 0xFFFFFFFFu;
    }

private:
    void loadInstProcs() {
        auto g = [&](const char* n) { return m_getInstProc(m_inst, n); };
        m_destroyInst = reinterpret_cast<vk::PfnDestroyInstance>(g("vkDestroyInstance"));
        m_enumPhys = reinterpret_cast<vk::PfnEnumPhys>(g("vkEnumeratePhysicalDevices"));
        m_getQueueFam = reinterpret_cast<vk::PfnGetQueueFam>(g("vkGetPhysicalDeviceQueueFamilyProperties"));
        m_getMemProps = reinterpret_cast<vk::PfnGetMemProps>(g("vkGetPhysicalDeviceMemoryProperties"));
        m_createDevice = reinterpret_cast<vk::PfnCreateDevice>(g("vkCreateDevice"));
        m_destroyDevice = reinterpret_cast<vk::PfnDestroyDevice>(g("vkDestroyDevice"));
        m_getDeviceQueue = reinterpret_cast<vk::PfnGetDeviceQueue>(g("vkGetDeviceQueue"));
        m_waitIdle = reinterpret_cast<vk::PfnDeviceWaitIdle>(g("vkDeviceWaitIdle"));
        m_createWin32Surf = reinterpret_cast<vk::PfnCreateWin32Surface>(g("vkCreateWin32SurfaceKHR"));
        m_destroySurface = reinterpret_cast<vk::PfnDestroySurface>(g("vkDestroySurfaceKHR"));
        m_getSurfSupport = reinterpret_cast<vk::PfnGetSurfSupport>(g("vkGetPhysicalDeviceSurfaceSupportKHR"));
        m_getSurfCaps = reinterpret_cast<vk::PfnGetSurfCaps>(g("vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
        m_getSurfFormats = reinterpret_cast<vk::PfnGetSurfFormats>(g("vkGetPhysicalDeviceSurfaceFormatsKHR"));
        m_createSwap = reinterpret_cast<vk::PfnCreateSwap>(g("vkCreateSwapchainKHR"));
        m_destroySwap = reinterpret_cast<vk::PfnDestroySwap>(g("vkDestroySwapchainKHR"));
        m_getSwapImages = reinterpret_cast<vk::PfnGetSwapImages>(g("vkGetSwapchainImagesKHR"));
        m_acquireNext = reinterpret_cast<vk::PfnAcquireNext>(g("vkAcquireNextImageKHR"));
        m_queuePresent = reinterpret_cast<vk::PfnQueuePresent>(g("vkQueuePresentKHR"));
        m_createBuffer = reinterpret_cast<vk::PfnCreateBuffer>(g("vkCreateBuffer"));
        m_destroyBuffer = reinterpret_cast<vk::PfnDestroyBuffer>(g("vkDestroyBuffer"));
        m_getBufMemReq = reinterpret_cast<vk::PfnGetBufMemReq>(g("vkGetBufferMemoryRequirements"));
        m_allocMem = reinterpret_cast<vk::PfnAllocMem>(g("vkAllocateMemory"));
        m_freeMem = reinterpret_cast<vk::PfnFreeMem>(g("vkFreeMemory"));
        m_bindBufMem = reinterpret_cast<vk::PfnBindBufMem>(g("vkBindBufferMemory"));
        m_mapMem = reinterpret_cast<vk::PfnMapMem>(g("vkMapMemory"));
        m_unmapMem = reinterpret_cast<vk::PfnUnmapMem>(g("vkUnmapMemory"));
        m_createCmdPool = reinterpret_cast<vk::PfnCreateCmdPool>(g("vkCreateCommandPool"));
        m_destroyCmdPool = reinterpret_cast<vk::PfnDestroyCmdPool>(g("vkDestroyCommandPool"));
        m_allocCmdBufs = reinterpret_cast<vk::PfnAllocCmdBufs>(g("vkAllocateCommandBuffers"));
        m_resetCmdBuf = reinterpret_cast<vk::PfnResetCmdBuf>(g("vkResetCommandBuffer"));
        m_beginCmdBuf = reinterpret_cast<vk::PfnBeginCmdBuf>(g("vkBeginCommandBuffer"));
        m_endCmdBuf = reinterpret_cast<vk::PfnEndCmdBuf>(g("vkEndCommandBuffer"));
        m_cmdBarrier = reinterpret_cast<vk::PfnCmdBarrier>(g("vkCmdPipelineBarrier"));
        m_cmdCopyBufToImg = reinterpret_cast<vk::PfnCmdCopyBufToImg>(g("vkCmdCopyBufferToImage"));
        m_createSem = reinterpret_cast<vk::PfnCreateSem>(g("vkCreateSemaphore"));
        m_destroySem = reinterpret_cast<vk::PfnDestroySem>(g("vkDestroySemaphore"));
        m_createFence = reinterpret_cast<vk::PfnCreateFence>(g("vkCreateFence"));
        m_destroyFence = reinterpret_cast<vk::PfnDestroyFence>(g("vkDestroyFence"));
        m_resetFences = reinterpret_cast<vk::PfnResetFences>(g("vkResetFences"));
        m_waitFences = reinterpret_cast<vk::PfnWaitFences>(g("vkWaitForFences"));
        m_queueSubmit = reinterpret_cast<vk::PfnQueueSubmit>(g("vkQueueSubmit"));
    }

    bool createSwapchainAndStaging() {
        vk::VkSurfaceCapabilitiesKHR caps{};
        if (m_getSurfCaps(m_phys, m_surface, &caps) != vk::kSuccess) return false;
        u32 w = caps.currentExtent.width != 0xFFFFFFFFu ? caps.currentExtent.width : m_w;
        u32 h = caps.currentExtent.height != 0xFFFFFFFFu ? caps.currentExtent.height : m_h;
        m_w = w > 1 ? w : 1;
        m_h = h > 1 ? h : 1;

        u32 fmt = vk::kFormatB8G8R8A8Unorm;
        u32 fcnt = 0;
        m_getSurfFormats(m_phys, m_surface, &fcnt, nullptr);
        if (fcnt > 0) {
            std::vector<vk::VkSurfaceFormatKHR> fmts(fcnt);
            m_getSurfFormats(m_phys, m_surface, &fcnt, fmts.data());
            for (const auto& f : fmts) {
                if (f.format == vk::kFormatB8G8R8A8Unorm && f.colorSpace == vk::kColorSpaceSrgb) {
                    fmt = f.format;
                    break;
                }
            }
        }

        vk::VkSwapchainCreateInfoKHR sw{};
        sw.sType = vk::kSTypeSwapchainCI;
        sw.surface = m_surface;
        sw.minImageCount = caps.minImageCount < 2 ? 2 : caps.minImageCount;
        sw.imageFormat = fmt;
        sw.imageColorSpace = vk::kColorSpaceSrgb;
        sw.imageExtent = { m_w, m_h };
        sw.imageArrayLayers = 1;
        sw.imageUsage = vk::kImageUsageTransferDst | vk::kImageUsageColorAttachment;
        sw.imageSharingMode = vk::kSharingExclusive;
        sw.preTransform = caps.currentTransform;
        sw.compositeAlpha = vk::kCompositeAlphaOpaque;
        sw.presentMode = vk::kPresentModeFifo;
        sw.clipped = 1;
        if (m_createSwap(m_dev, &sw, nullptr, &m_swap) != vk::kSuccess || !m_swap) return false;

        u32 icnt = 0;
        m_getSwapImages(m_dev, m_swap, &icnt, nullptr);
        m_images.resize(icnt);
        m_getSwapImages(m_dev, m_swap, &icnt, m_images.data());

        vk::VkDeviceSize bytes = static_cast<vk::VkDeviceSize>(m_w) * m_h * 4u;
        vk::VkBufferCreateInfo bci{};
        bci.sType = vk::kSTypeBufferCI;
        bci.size = bytes;
        bci.usage = vk::kBufferTransferSrc;
        bci.sharingMode = vk::kSharingExclusive;
        if (m_createBuffer(m_dev, &bci, nullptr, &m_stageBuf) != vk::kSuccess) return false;

        vk::VkMemoryRequirements mr{};
        m_getBufMemReq(m_dev, m_stageBuf, &mr);
        u32 memIdx = 0;
        bool found = false;
        u32 want = vk::kMemHostVisible | vk::kMemHostCoherent;
        for (u32 i = 0; i < m_memProps.memoryTypeCount; ++i) {
            if ((mr.memoryTypeBits & (1u << i)) && ((m_memProps.memoryTypes[i].propertyFlags & want) == want)) {
                memIdx = i;
                found = true;
                break;
            }
        }
        if (!found) return false;
        vk::VkMemoryAllocateInfo mai{ vk::kSTypeMemAllocInfo, nullptr, mr.size, memIdx };
        if (m_allocMem(m_dev, &mai, nullptr, &m_stageMem) != vk::kSuccess) return false;
        m_bindBufMem(m_dev, m_stageBuf, m_stageMem, 0);
        return m_mapMem(m_dev, m_stageMem, 0, bytes, 0, &m_mapped) == vk::kSuccess;
    }

    void destroySwapchainAndStaging() {
        if (m_mapped && m_stageMem && m_unmapMem) { m_unmapMem(m_dev, m_stageMem); m_mapped = nullptr; }
        if (m_stageBuf && m_destroyBuffer) { m_destroyBuffer(m_dev, m_stageBuf, nullptr); m_stageBuf = 0; }
        if (m_stageMem && m_freeMem) { m_freeMem(m_dev, m_stageMem, nullptr); m_stageMem = 0; }
        if (m_swap && m_destroySwap) { m_destroySwap(m_dev, m_swap, nullptr); m_swap = 0; }
        m_images.clear();
        m_hasFrame = false;
    }

    HMODULE m_lib = nullptr;
    HWND m_hwnd = nullptr;
    u32 m_w = 1280, m_h = 800;
    vk::VkInstance m_inst = nullptr;
    vk::VkSurfaceKHR m_surface = 0;
    vk::VkPhysicalDevice m_phys = nullptr;
    vk::VkDevice m_dev = nullptr;
    vk::VkQueue m_queue = nullptr;
    u32 m_qFam = 0;
    vk::VkPhysicalDeviceMemoryProperties m_memProps{};
    vk::VkSwapchainKHR m_swap = 0;
    std::vector<vk::VkImage> m_images;
    vk::VkBuffer m_stageBuf = 0;
    vk::VkDeviceMemory m_stageMem = 0;
    void* m_mapped = nullptr;
    std::vector<u8> m_fb;
    std::vector<vk::VkTexSlot> m_textures;
    std::vector<u32> m_fxKinds;
    bool m_hasFrame = false;
    vk::VkCommandPool m_pool = 0;
    vk::VkCommandBuffer m_cmd = nullptr;
    vk::VkSemaphore m_semImg = 0, m_semDone = 0;
    vk::VkFence m_fence = 0;

    vk::PfnGetInstanceProcAddr m_getInstProc = nullptr;
    vk::PfnDestroyInstance m_destroyInst = nullptr;
    vk::PfnEnumPhys m_enumPhys = nullptr;
    vk::PfnGetQueueFam m_getQueueFam = nullptr;
    vk::PfnGetMemProps m_getMemProps = nullptr;
    vk::PfnCreateDevice m_createDevice = nullptr;
    vk::PfnDestroyDevice m_destroyDevice = nullptr;
    vk::PfnGetDeviceQueue m_getDeviceQueue = nullptr;
    vk::PfnDeviceWaitIdle m_waitIdle = nullptr;
    vk::PfnCreateWin32Surface m_createWin32Surf = nullptr;
    vk::PfnDestroySurface m_destroySurface = nullptr;
    vk::PfnGetSurfSupport m_getSurfSupport = nullptr;
    vk::PfnGetSurfCaps m_getSurfCaps = nullptr;
    vk::PfnGetSurfFormats m_getSurfFormats = nullptr;
    vk::PfnCreateSwap m_createSwap = nullptr;
    vk::PfnDestroySwap m_destroySwap = nullptr;
    vk::PfnGetSwapImages m_getSwapImages = nullptr;
    vk::PfnAcquireNext m_acquireNext = nullptr;
    vk::PfnQueuePresent m_queuePresent = nullptr;
    vk::PfnCreateBuffer m_createBuffer = nullptr;
    vk::PfnDestroyBuffer m_destroyBuffer = nullptr;
    vk::PfnGetBufMemReq m_getBufMemReq = nullptr;
    vk::PfnAllocMem m_allocMem = nullptr;
    vk::PfnFreeMem m_freeMem = nullptr;
    vk::PfnBindBufMem m_bindBufMem = nullptr;
    vk::PfnMapMem m_mapMem = nullptr;
    vk::PfnUnmapMem m_unmapMem = nullptr;
    vk::PfnCreateCmdPool m_createCmdPool = nullptr;
    vk::PfnDestroyCmdPool m_destroyCmdPool = nullptr;
    vk::PfnAllocCmdBufs m_allocCmdBufs = nullptr;
    vk::PfnResetCmdBuf m_resetCmdBuf = nullptr;
    vk::PfnBeginCmdBuf m_beginCmdBuf = nullptr;
    vk::PfnEndCmdBuf m_endCmdBuf = nullptr;
    vk::PfnCmdBarrier m_cmdBarrier = nullptr;
    vk::PfnCmdCopyBufToImg m_cmdCopyBufToImg = nullptr;
    vk::PfnCreateSem m_createSem = nullptr;
    vk::PfnDestroySem m_destroySem = nullptr;
    vk::PfnCreateFence m_createFence = nullptr;
    vk::PfnDestroyFence m_destroyFence = nullptr;
    vk::PfnResetFences m_resetFences = nullptr;
    vk::PfnWaitFences m_waitFences = nullptr;
    vk::PfnQueueSubmit m_queueSubmit = nullptr;
};

}

Renderer* createVulkanRenderer() {
    return new VulkanRenderer();
}

}
