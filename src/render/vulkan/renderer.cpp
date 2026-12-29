#include "render/core/plan.h"
#include "render/png.h"
#include "render/registry.h"
#include "render/vulkan/state.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#if !defined(_WIN32)
#include <dlfcn.h>
#if defined(__APPLE__)
#include "platform/macos/platform.h"
#elif !defined(__ANDROID__)
#include "platform/linux/platform.h"
#endif
#endif

namespace laque {

namespace {

class VulkanRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        (void)transparent;
        m_native = nativeWindow;
        m_st.w = width > 1 ? width : 1;
        m_st.h = height > 1 ? height : 1;
        if (!loadVulkanLib()) return false;

        auto createInst = reinterpret_cast<vk::PfnCreateInstance>(m_st.p.getInstProc(nullptr, "vkCreateInstance"));
        if (!createInst) return false;

        vk::VkApplicationInfo app{ vk::kSTypeAppInfo, nullptr, "Laque", 1, "Laque", 1, vk::kApiVersion10 };
#if defined(_WIN32)
        const char* instExts[] = { "VK_KHR_surface", "VK_KHR_win32_surface" };
#elif defined(__ANDROID__)
        const char* instExts[] = { "VK_KHR_surface", "VK_KHR_android_surface" };
#elif defined(__APPLE__)
        const char* instExts[] = { "VK_KHR_surface", "VK_EXT_metal_surface" };
#else
        const char* instExts[] = { "VK_KHR_surface", linuxIsWayland() ? "VK_KHR_wayland_surface" : "VK_KHR_xlib_surface" };
#endif
        vk::VkInstanceCreateInfo ici{ vk::kSTypeInstanceCI, nullptr, 0, &app, 0, nullptr, 2, instExts };
        if (createInst(&ici, nullptr, &m_st.inst) != vk::kSuccess || !m_st.inst) return false;
        m_st.p.load(m_st.inst);
        if (!createSurface(nativeWindow)) return false;

        u32 devCount = 0;
        m_st.p.enumPhys(m_st.inst, &devCount, nullptr);
        if (devCount == 0) return false;
        std::vector<vk::VkPhysicalDevice> phys(devCount);
        m_st.p.enumPhys(m_st.inst, &devCount, phys.data());
        for (auto pd : phys) {
            u32 qCount = 0;
            m_st.p.getQueueFam(pd, &qCount, nullptr);
            std::vector<vk::VkQueueFamilyProperties> qps(qCount);
            m_st.p.getQueueFam(pd, &qCount, qps.data());
            for (u32 qi = 0; qi < qCount; ++qi) {
                vk::VkBool32 sup = 0;
                if ((qps[qi].queueFlags & vk::kQueueGraphicsBit) && m_st.p.getSurfSupport(pd, qi, m_st.surface, &sup) == vk::kSuccess && sup) {
                    m_st.phys = pd; m_st.qFam = qi; break;
                }
            }
            if (m_st.phys) break;
        }
        if (!m_st.phys) return false;

        f32 prio = 1.0f;
        vk::VkDeviceQueueCreateInfo qci{ vk::kSTypeDeviceQueueCI, nullptr, 0, m_st.qFam, 1, &prio };
        const char* devExts[] = { "VK_KHR_swapchain" };
        vk::VkDeviceCreateInfo dci{ vk::kSTypeDeviceCI, nullptr, 0, 1, &qci, 0, nullptr, 1, devExts, nullptr };
        if (m_st.p.createDevice(m_st.phys, &dci, nullptr, &m_st.dev) != vk::kSuccess || !m_st.dev) return false;

        m_st.p.getDeviceQueue(m_st.dev, m_st.qFam, 0, &m_st.queue);
        m_st.p.getMemProps(m_st.phys, &m_st.memProps);

        vk::VkCommandPoolCreateInfo cpci{ vk::kSTypeCmdPoolCI, nullptr, vk::kCmdPoolResetBit, m_st.qFam };
        if (m_st.p.createCmdPool(m_st.dev, &cpci, nullptr, &m_st.pool) != vk::kSuccess) return false;
        vk::VkCommandBufferAllocateInfo cbai{ vk::kSTypeCmdBufAllocInfo, nullptr, m_st.pool, vk::kCmdBufPrimary, 1 };
        if (m_st.p.allocCmdBufs(m_st.dev, &cbai, &m_st.cmd) != vk::kSuccess) return false;

        vk::VkSemaphoreCreateInfo smci{ vk::kSTypeSemaphoreCI, nullptr, 0 };
        vk::VkFenceCreateInfo fci{ vk::kSTypeFenceCI, nullptr, 0 };
        m_st.p.createSem(m_st.dev, &smci, nullptr, &m_st.semImg);
        m_st.p.createSem(m_st.dev, &smci, nullptr, &m_st.semDone);
        m_st.p.createFence(m_st.dev, &fci, nullptr, &m_st.fence);

        if (!createSwapchain()) return false;
        if (!vk::createVkPipelines(m_st)) return false;
        return createFramebuffers();
    }

    bool recreateSurface(void* nativeWindow, u32 width, u32 height) override {
        if (!m_st.dev) return init(nativeWindow, width, height, false);
        suspendSurface();
        m_native = nativeWindow;
        m_st.w = width > 1 ? width : 1;
        m_st.h = height > 1 ? height : 1;
        if (!createSurface(nativeWindow)) return false;
        if (!createSwapchain()) return false;
        return createFramebuffers();
    }

    void suspendSurface() override {
        if (m_st.dev && m_st.p.waitIdle) m_st.p.waitIdle(m_st.dev);
        destroySwapchain();
        if (m_st.inst && m_st.surface && m_st.p.destroySurface) {
            m_st.p.destroySurface(m_st.inst, m_st.surface, nullptr);
            m_st.surface = 0;
        }
    }

    void shutdown() override {
        if (m_st.dev && m_st.p.waitIdle) m_st.p.waitIdle(m_st.dev);
        destroySwapchain();
        vk::destroyVkPipelines(m_st);
        if (m_st.dev) {
            if (m_st.fence) m_st.p.destroyFence(m_st.dev, m_st.fence, nullptr);
            if (m_st.semDone) m_st.p.destroySem(m_st.dev, m_st.semDone, nullptr);
            if (m_st.semImg) m_st.p.destroySem(m_st.dev, m_st.semImg, nullptr);
            if (m_st.pool) m_st.p.destroyCmdPool(m_st.dev, m_st.pool, nullptr);
            m_st.p.destroyDevice(m_st.dev, nullptr);
            m_st.dev = nullptr;
        }
        if (m_st.inst) {
            if (m_st.surface) m_st.p.destroySurface(m_st.inst, m_st.surface, nullptr);
            m_st.p.destroyInst(m_st.inst, nullptr);
            m_st.inst = nullptr;
        }
        closeVulkanLib();
    }

    void resize(u32 width, u32 height) override {
        if (!m_st.dev || !m_st.surface || width == 0 || height == 0) return;
        if (width == m_st.w && height == m_st.h) return;
        m_st.p.waitIdle(m_st.dev);
        destroySwapchain();
        m_st.w = width;
        m_st.h = height;
        if (createSwapchain()) createFramebuffers();
    }

    void render(const DrawList& list) override {
        m_list = list;
        if (!m_st.dev || !m_st.swap || m_st.framebuffers.empty()) return;
        uploadAtlas(list);
        vk::uploadVkVerts(m_st, list, m_qVerts, m_gVerts, m_tVerts, m_fVerts);

        if (m_st.p.acquireNext(m_st.dev, m_st.swap, ~0ull, m_st.semImg, 0, &m_imgIdx) != vk::kSuccess) {
            m_hasFrame = false;
            return;
        }

        m_st.p.resetCmdBuf(m_st.cmd, 0);
        vk::VkCommandBufferBeginInfo bi{ vk::kSTypeCmdBufBeginInfo, nullptr, vk::kCmdBufOneTime, nullptr };
        m_st.p.beginCmdBuf(m_st.cmd, &bi);

        f32 cr = m_st.swapSrgb ? rcore::srgbToLin(list.clearColor.r) : list.clearColor.r;
        f32 cg = m_st.swapSrgb ? rcore::srgbToLin(list.clearColor.g) : list.clearColor.g;
        f32 cb = m_st.swapSrgb ? rcore::srgbToLin(list.clearColor.b) : list.clearColor.b;
        vk::VkClearValue cv{ { { cr, cg, cb, 1.0f } } };
        vk::VkRenderPassBeginInfo rbi{ vk::kSTypeRenderPassBeginInfo, nullptr, m_st.renderPass,
            m_st.framebuffers[m_imgIdx], { { 0, 0 }, { m_st.w, m_st.h } }, 1, &cv };
        m_st.p.cmdBeginRP(m_st.cmd, &rbi, 0);

        vk::VkViewport vp{ 0.0f, 0.0f, static_cast<f32>(m_st.w), static_cast<f32>(m_st.h), 0.0f, 1.0f };
        vk::VkRect2D sc{ { 0, 0 }, { m_st.w, m_st.h } };
        m_st.p.cmdSetViewport(m_st.cmd, 0, 1, &vp);
        m_st.p.cmdSetScissor(m_st.cmd, 0, 1, &sc);
        f32 pc[4] = { list.width, list.height, list.dpiScale, m_st.swapSrgb ? 1.0f : 0.0f };
        m_st.p.cmdPushConstants(m_st.cmd, m_st.pipeLayout, vk::kShaderStageVertex | vk::kShaderStageFragment, 0, 16, pc);

        vk::VkDeviceSize off = 0;
        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0 && m_st.qBuf.buf) {
                m_st.p.cmdBindPipe(m_st.cmd, 0, m_st.quadPipe);
                m_st.p.cmdBindVBs(m_st.cmd, 0, 1, &m_st.qBuf.buf, &off);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    vk::VkDescriptorSet ds = (tex != kNoTexture && tex <= m_st.textures.size() && m_st.textures[tex - 1].dset)
                        ? m_st.textures[tex - 1].dset : m_st.whiteTex.dset;
                    if (ds) m_st.p.cmdBindDescSets(m_st.cmd, 0, m_st.pipeLayout, 0, 1, &ds, 0, nullptr);
                    m_st.p.cmdDraw(m_st.cmd, (runEnd - cur) * 6u, 1, cur * 6u, 0);
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_st.gBuf.buf && m_st.atlasTex.dset) {
                m_st.p.cmdBindPipe(m_st.cmd, 0, m_st.glyphPipe);
                m_st.p.cmdBindVBs(m_st.cmd, 0, 1, &m_st.gBuf.buf, &off);
                m_st.p.cmdBindDescSets(m_st.cmd, 0, m_st.pipeLayout, 0, 1, &m_st.atlasTex.dset, 0, nullptr);
                m_st.p.cmdDraw(m_st.cmd, cmd.count * 6u, 1, cmd.offset * 6u, 0);
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0 && m_st.tBuf.buf) {
                m_st.p.cmdBindPipe(m_st.cmd, 0, m_st.triPipe);
                m_st.p.cmdBindVBs(m_st.cmd, 0, 1, &m_st.tBuf.buf, &off);
                m_st.p.cmdDraw(m_st.cmd, cmd.count, 1, cmd.offset, 0);
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount && m_st.fBuf.buf) {
                const ShaderCall& scall = list.shaderCalls[cmd.offset];
                if (scall.shader != kNoShader && scall.shader <= m_st.fxKinds.size()) {
                    u32 kind = m_st.fxKinds[scall.shader - 1];
                    if (kind < 7u && m_st.fxPipes[kind]) {
                        m_st.p.cmdBindPipe(m_st.cmd, 0, m_st.fxPipes[kind]);
                        m_st.p.cmdBindVBs(m_st.cmd, 0, 1, &m_st.fBuf.buf, &off);
                        m_st.p.cmdDraw(m_st.cmd, 6, 1, cmd.offset * 6u, 0);
                    }
                }
            }
        }

        m_st.p.cmdEndRP(m_st.cmd);
        m_st.p.endCmdBuf(m_st.cmd);

        m_st.p.resetFences(m_st.dev, 1, &m_st.fence);
        vk::VkFlags waitStage = vk::kPipelineStageColorOut;
        vk::VkSubmitInfo si{ vk::kSTypeSubmitInfo, nullptr, 1, &m_st.semImg, &waitStage, 1, &m_st.cmd, 1, &m_st.semDone };
        if (m_st.p.queueSubmit(m_st.queue, 1, &si, m_st.fence) == vk::kSuccess) {
            m_st.p.waitFences(m_st.dev, 1, &m_st.fence, 1, ~0ull);
            m_hasFrame = true;
        }
    }

    void present(bool) override {
        if (!m_st.dev || !m_st.swap || !m_hasFrame) return;
        vk::VkPresentInfoKHR pi{ vk::kSTypePresentInfo, nullptr, 1, &m_st.semDone, 1, &m_st.swap, &m_imgIdx, nullptr };
        m_st.p.queuePresent(m_st.queue, &pi);
        m_hasFrame = false;
    }

    bool saveSnapshot(Str path) override {
        if (!m_st.dev || m_imgIdx >= m_st.images.size() || !m_st.p.cmdCopyImgToBuf) return false;
        vk::VkDeviceSize bytes = static_cast<vk::VkDeviceSize>(m_st.w) * m_st.h * 4u;
        vk::VkGpuBuf rb{};
        if (!vk::ensureHostBuf(m_st, rb, bytes, vk::kBufferTransferDst)) return false;
        m_st.p.resetCmdBuf(m_st.cmd, 0);
        vk::VkCommandBufferBeginInfo bi{ vk::kSTypeCmdBufBeginInfo, nullptr, vk::kCmdBufOneTime, nullptr };
        m_st.p.beginCmdBuf(m_st.cmd, &bi);
        vk::VkImage img = m_st.images[m_imgIdx];
        vk::VkImageSubresourceRange rng{ vk::kImageAspectColor, 0, 1, 0, 1 };
        vk::VkImageMemoryBarrier b0{ vk::kSTypeImageMemBarrier, nullptr, 0, vk::kAccessTransferRead,
            vk::kImageLayoutPresentSrc, vk::kImageLayoutTransferSrc, ~0u, ~0u, img, rng };
        m_st.p.cmdBarrier(m_st.cmd, vk::kPipelineStageTop, vk::kPipelineStageTransfer, 0, 0, nullptr, 0, nullptr, 1, &b0);
        vk::VkBufferImageCopy bic{};
        bic.imageSubresource = { vk::kImageAspectColor, 0, 0, 1 };
        bic.imageExtent = { m_st.w, m_st.h, 1 };
        m_st.p.cmdCopyImgToBuf(m_st.cmd, img, vk::kImageLayoutTransferSrc, rb.buf, 1, &bic);
        vk::VkImageMemoryBarrier b1{ vk::kSTypeImageMemBarrier, nullptr, vk::kAccessTransferRead, 0,
            vk::kImageLayoutTransferSrc, vk::kImageLayoutPresentSrc, ~0u, ~0u, img, rng };
        m_st.p.cmdBarrier(m_st.cmd, vk::kPipelineStageTransfer, vk::kPipelineStageBottom, 0, 0, nullptr, 0, nullptr, 1, &b1);
        m_st.p.endCmdBuf(m_st.cmd);
        m_st.p.resetFences(m_st.dev, 1, &m_st.fence);
        vk::VkSubmitInfo si{ vk::kSTypeSubmitInfo, nullptr, 0, nullptr, nullptr, 1, &m_st.cmd, 0, nullptr };
        bool ok = false;
        if (m_st.p.queueSubmit(m_st.queue, 1, &si, m_st.fence) == vk::kSuccess) {
            m_st.p.waitFences(m_st.dev, 1, &m_st.fence, 1, ~0ull);
            bool bgra = (m_st.swapFmt == vk::kFormatB8G8R8A8Unorm || m_st.swapFmt == vk::kFormatB8G8R8A8Srgb);
            ok = bgra ? writePngBgra(path, m_st.w, m_st.h, static_cast<const u8*>(rb.mapped), m_st.w * 4u)
                      : writePngRgba(path, m_st.w, m_st.h, static_cast<const u8*>(rb.mapped), m_st.w * 4u);
        }
        vk::destroyBuf(m_st, rb);
        return ok;
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        if (!m_st.dev || !rgba || width == 0 || height == 0) return kNoTexture;
        vk::VkGpuTex t{};
        u32 fmt = m_st.swapSrgb ? vk::kFormatR8G8B8A8Srgb : vk::kFormatR8G8B8A8Unorm;
        if (!vk::createGpuTex(m_st, t, width, height, fmt, rgba, 4)) return kNoTexture;
        m_st.textures.push_back(t);
        return static_cast<TextureId>(m_st.textures.size());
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
        if (tex == kNoTexture || tex > m_st.textures.size()) return {};
        return { static_cast<f32>(m_st.textures[tex - 1].w), static_cast<f32>(m_st.textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_st.textures.size()) return;
        vk::destroyGpuTex(m_st, m_st.textures[tex - 1]);
    }
    ShaderId createShaderBuiltin(u32 builtinId) override {
        if (builtinId >= 7u || !m_st.fxPipes[builtinId]) return kNoShader;
        m_st.fxKinds.push_back(builtinId);
        return static_cast<ShaderId>(m_st.fxKinds.size());
    }
    void destroyShader(ShaderId shader) override {
        if (shader == kNoShader || shader > m_st.fxKinds.size()) return;
        m_st.fxKinds[shader - 1] = 0xFFFFFFFFu;
    }

private:
    bool loadVulkanLib() {
#if defined(_WIN32)
        m_lib = LoadLibraryA("vulkan-1.dll");
        if (!m_lib) return false;
        m_st.p.getInstProc = reinterpret_cast<vk::PfnGetInstanceProcAddr>(GetProcAddress(m_lib, "vkGetInstanceProcAddr"));
#elif defined(__ANDROID__)
        m_lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
        if (!m_lib) return false;
        m_st.p.getInstProc = reinterpret_cast<vk::PfnGetInstanceProcAddr>(dlsym(m_lib, "vkGetInstanceProcAddr"));
#elif defined(__APPLE__)
        m_lib = dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
        if (!m_lib) m_lib = dlopen("libvulkan.dylib", RTLD_NOW | RTLD_LOCAL);
        if (!m_lib) m_lib = dlopen("libMoltenVK.dylib", RTLD_NOW | RTLD_LOCAL);
        if (!m_lib) return false;
        m_st.p.getInstProc = reinterpret_cast<vk::PfnGetInstanceProcAddr>(dlsym(m_lib, "vkGetInstanceProcAddr"));
#else
        m_lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!m_lib) return false;
        m_st.p.getInstProc = reinterpret_cast<vk::PfnGetInstanceProcAddr>(dlsym(m_lib, "vkGetInstanceProcAddr"));
#endif
        return m_st.p.getInstProc != nullptr;
    }

    void closeVulkanLib() {
        if (!m_lib) return;
#if defined(_WIN32)
        FreeLibrary(m_lib);
#else
        dlclose(m_lib);
#endif
        m_lib = nullptr;
    }

    bool createSurface(void* nativeWindow) {
#if defined(_WIN32)
        if (!m_st.p.createWin32Surf) return false;
        vk::VkWin32SurfaceCreateInfoKHR sci{ vk::kSTypeWin32SurfaceCI, nullptr, 0, GetModuleHandle(nullptr), static_cast<HWND>(nativeWindow) };
        return m_st.p.createWin32Surf(m_st.inst, &sci, nullptr, &m_st.surface) == vk::kSuccess && m_st.surface;
#elif defined(__ANDROID__)
        if (!m_st.p.createAndroidSurf) return false;
        vk::VkAndroidSurfaceCreateInfoKHR sci{ vk::kSTypeAndroidSurfaceCI, nullptr, 0, nativeWindow };
        return m_st.p.createAndroidSurf(m_st.inst, &sci, nullptr, &m_st.surface) == vk::kSuccess && m_st.surface;
#elif defined(__APPLE__)
        if (!m_st.p.createMetalSurf) return false;
        void* layer = macosMetalLayer(nativeWindow);
        if (!layer) return false;
        vk::VkMetalSurfaceCreateInfoEXT sci{ vk::kSTypeMetalSurfaceCI, nullptr, 0, layer };
        return m_st.p.createMetalSurf(m_st.inst, &sci, nullptr, &m_st.surface) == vk::kSuccess && m_st.surface;
#else
        if (linuxIsWayland()) {
            if (!m_st.p.createWaylandSurf) return false;
            void* dpy = linuxCurrentWaylandDisplay();
            if (!dpy) return false;
            vk::VkWaylandSurfaceCreateInfoKHR sci{ vk::kSTypeWaylandSurfaceCI, nullptr, 0, dpy, nativeWindow };
            return m_st.p.createWaylandSurf(m_st.inst, &sci, nullptr, &m_st.surface) == vk::kSuccess && m_st.surface;
        }
        if (!m_st.p.createXlibSurf) return false;
        void* dpy = linuxCurrentDisplay();
        if (!dpy) return false;
        vk::VkXlibSurfaceCreateInfoKHR sci{ vk::kSTypeXlibSurfaceCI, nullptr, 0, dpy, reinterpret_cast<unsigned long>(nativeWindow) };
        return m_st.p.createXlibSurf(m_st.inst, &sci, nullptr, &m_st.surface) == vk::kSuccess && m_st.surface;
#endif
    }

    bool createSwapchain() {
        vk::VkSurfaceCapabilitiesKHR caps{};
        if (m_st.p.getSurfCaps(m_st.phys, m_st.surface, &caps) != vk::kSuccess) return false;
        u32 w = caps.currentExtent.width != 0xFFFFFFFFu ? caps.currentExtent.width : m_st.w;
        u32 h = caps.currentExtent.height != 0xFFFFFFFFu ? caps.currentExtent.height : m_st.h;
        m_st.w = w > 1 ? w : 1; m_st.h = h > 1 ? h : 1;

        m_st.swapFmt = vk::kFormatB8G8R8A8Unorm;
        m_st.swapSrgb = false;
        u32 fcnt = 0;
        m_st.p.getSurfFormats(m_st.phys, m_st.surface, &fcnt, nullptr);
        if (fcnt > 0) {
            std::vector<vk::VkSurfaceFormatKHR> fmts(fcnt);
            m_st.p.getSurfFormats(m_st.phys, m_st.surface, &fcnt, fmts.data());
            for (const auto& f : fmts) {
                if (f.format == vk::kFormatB8G8R8A8Srgb || f.format == vk::kFormatR8G8B8A8Srgb) {
                    m_st.swapFmt = f.format; m_st.swapSrgb = true; break;
                }
            }
            if (!m_st.swapSrgb) m_st.swapFmt = fmts[0].format;
        }

        vk::VkSwapchainCreateInfoKHR sw{};
        sw.sType = vk::kSTypeSwapchainCI;
        sw.surface = m_st.surface;
        sw.minImageCount = caps.minImageCount < 2 ? 2 : caps.minImageCount;
        sw.imageFormat = m_st.swapFmt;
        sw.imageColorSpace = vk::kColorSpaceSrgb;
        sw.imageExtent = { m_st.w, m_st.h };
        sw.imageArrayLayers = 1;
        sw.imageUsage = vk::kImageUsageColorAttachment | vk::kImageUsageTransferSrc;
        sw.imageSharingMode = vk::kSharingExclusive;
        sw.preTransform = caps.currentTransform;
        sw.compositeAlpha = vk::kCompositeAlphaOpaque;
        sw.presentMode = vk::kPresentModeFifo;
        sw.clipped = 1;
        if (m_st.p.createSwap(m_st.dev, &sw, nullptr, &m_st.swap) != vk::kSuccess || !m_st.swap) return false;
        u32 icnt = 0;
        m_st.p.getSwapImages(m_st.dev, m_st.swap, &icnt, nullptr);
        m_st.images.resize(icnt);
        m_st.p.getSwapImages(m_st.dev, m_st.swap, &icnt, m_st.images.data());
        return true;
    }

    bool createFramebuffers() {
        m_st.views.resize(m_st.images.size(), 0);
        m_st.framebuffers.resize(m_st.images.size(), 0);
        for (size_t i = 0; i < m_st.images.size(); ++i) {
            vk::VkImageViewCreateInfo iv{ vk::kSTypeImageViewCI, nullptr, 0, m_st.images[i], 1, m_st.swapFmt, { 0, 0, 0, 0 }, { vk::kImageAspectColor, 0, 1, 0, 1 } };
            if (m_st.p.createImageView(m_st.dev, &iv, nullptr, &m_st.views[i]) != vk::kSuccess) return false;
            vk::VkFramebufferCreateInfo fb{ vk::kSTypeFramebufferCI, nullptr, 0, m_st.renderPass, 1, &m_st.views[i], m_st.w, m_st.h, 1 };
            if (m_st.p.createFramebuffer(m_st.dev, &fb, nullptr, &m_st.framebuffers[i]) != vk::kSuccess) return false;
        }
        return true;
    }

    void destroySwapchain() {
        for (auto fb : m_st.framebuffers) if (fb) m_st.p.destroyFramebuffer(m_st.dev, fb, nullptr);
        m_st.framebuffers.clear();
        for (auto v : m_st.views) if (v) m_st.p.destroyImageView(m_st.dev, v, nullptr);
        m_st.views.clear();
        m_st.images.clear();
        if (m_st.swap) { m_st.p.destroySwap(m_st.dev, m_st.swap, nullptr); m_st.swap = 0; }
        m_hasFrame = false;
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_st.atlasTex.image || m_st.atlasTex.w != list.atlasW || m_st.atlasTex.h != list.atlasH) {
            vk::createGpuTex(m_st, m_st.atlasTex, list.atlasW, list.atlasH, vk::kFormatR8Unorm, list.atlasData, 1);
            return;
        }
        if (list.atlasDirty) {
            vk::uploadGpuTex(m_st, m_st.atlasTex, 0, 0, list.atlasW, list.atlasH, list.atlasData, list.atlasW);
        }
    }

#if defined(_WIN32)
    HMODULE m_lib = nullptr;
#else
    void* m_lib = nullptr;
#endif
    void* m_native = nullptr;
    vk::VkGpuState m_st{};
    DrawList m_list{};
    u32 m_imgIdx = 0;
    bool m_hasFrame = false;
    std::vector<vk::VkQuadVert> m_qVerts;
    std::vector<vk::VkGlyphVert> m_gVerts;
    std::vector<vk::VkTriVert> m_tVerts;
    std::vector<vk::VkFxVert> m_fVerts;
};

}

Renderer* createVulkanRenderer() {
    return new VulkanRenderer();
}

}
