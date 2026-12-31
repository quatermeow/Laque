#if defined(__APPLE__)

#include "platform/macos/objc.h"
#include "platform/macos/platform.h"
#include "render/core/plan.h"
#include "render/core/shaderx.h"
#include "render/metal/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <dlfcn.h>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <vector>

namespace laque {

namespace {

constexpr uint64_t kFmtR8Unorm = 10;
constexpr uint64_t kFmtRgba8Unorm = 70;
constexpr uint64_t kFmtRgba32Float = 125;
constexpr uint64_t kFmtBgra8Srgb = 81;
constexpr uint64_t kLoadClear = 2;
constexpr uint64_t kStoreStore = 1;
constexpr uint64_t kPrimTriangle = 3;
constexpr uint64_t kBlendOne = 1;
constexpr uint64_t kBlendOneMinusSrcA = 5;
constexpr uint64_t kFmtFloat2 = 29;
constexpr uint64_t kFmtFloat4 = 31;
constexpr uint64_t kUsageShaderRead = 1;
constexpr uint64_t kFilterLinear = 1;
constexpr uint64_t kAddrClamp = 0;

struct MTLRegion {
    struct { uint64_t x, y, z; } origin;
    struct { uint64_t w, h, d; } size;
};

struct FrameUni { f32 viewX, viewY, dpi, pad; };
struct FxUniforms {
    f32 viewDpiTime[4], mousePad[4], sRect[4], sClip[4], sClipRad[4], sRad[4], sMeta[4];
    f32 sP0[4], sP1[4], sP2[4], sP3[4];
};

struct MtlQuadV {
    f32 x, y, r, g, b, a, rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL, bdrT, bdrR, bdrB, bdrL;
    f32 c2r, c2g, c2b, c2a, cx, cy, cw, ch, crTL, crTR, crBR, crBL;
    f32 u0, v0, u1, v1, kind, op, gradMode, cornerSmooth;
    f32 shdOx, shdOy, shdBlur, shdSpread, rotRad, scaleX, scaleY, gradAng;
    f32 br, bg, bb, ba;
};
struct MtlGlyphV { f32 x, y, u, v, r, g, b, a, cx, cy, cw, ch, crTL, crTR, crBR, crBL; };
struct MtlTriV { f32 x, y, r, g, b, a, cx, cy, cw, ch, crTL, crTR, crBR, crBL; };
struct MtlTex { id tex = nullptr; u32 w = 0; u32 h = 0; };

using PfnCreateDevice = id (*)();

class MetalRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        m_mtlLib = dlopen("/System/Library/Frameworks/Metal.framework/Metal", RTLD_NOW | RTLD_GLOBAL);
        dlopen("/System/Library/Frameworks/QuartzCore.framework/QuartzCore", RTLD_NOW | RTLD_GLOBAL);
        if (!m_mtlLib) return false;
        auto createDev = reinterpret_cast<PfnCreateDevice>(dlsym(m_mtlLib, "MTLCreateSystemDefaultDevice"));
        if (!createDev) return false;
        m_dev = createDev();
        m_layer = static_cast<id>(macosMetalLayer(nativeWindow));
        if (!m_dev || !m_layer) return false;

        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;
        mac::send<void>(m_layer, "setDevice:", m_dev);
        mac::send<void>(m_layer, "setPixelFormat:", kFmtBgra8Srgb);
        mac::send<void>(m_layer, "setFramebufferOnly:", static_cast<signed char>(0));
        mac::NSSize ds{ static_cast<double>(m_w), static_cast<double>(m_h) };
        mac::send<void>(m_layer, "setDrawableSize:", ds);

        m_queue = mac::send<id>(m_dev, "newCommandQueue");
        if (!m_queue) return false;

        id src = mac::nsString(mtl::kMetalShaders);
        id err = nullptr;
        id lib = mac::send<id>(m_dev, "newLibraryWithSource:options:error:", src, static_cast<id>(nullptr), &err);
        if (!lib) return false;

        m_qPipe = makePipeline(lib, "quadVS", "quadFS", makeQuadDesc());
        m_gPipe = makePipeline(lib, "glyphVS", "glyphFS", makeGlyphDesc());
        m_tPipe = makePipeline(lib, "triVS", "triFS", makeTriDesc());
        mac::send<void>(lib, "release");
        if (!m_qPipe || !m_gPipe || !m_tPipe) return false;

        id sd = mac::send<id>(mac::send<id>(mac::cls("MTLSamplerDescriptor"), "alloc"), "init");
        mac::send<void>(sd, "setMinFilter:", kFilterLinear);
        mac::send<void>(sd, "setMagFilter:", kFilterLinear);
        mac::send<void>(sd, "setSAddressMode:", kAddrClamp);
        mac::send<void>(sd, "setTAddressMode:", kAddrClamp);
        m_sampler = mac::send<id>(m_dev, "newSamplerStateWithDescriptor:", sd);
        mac::send<void>(sd, "release");
        return m_sampler != nullptr;
    }

    void shutdown() override {
        for (auto& t : m_tex) if (t.tex) mac::send<void>(t.tex, "release");
        m_tex.clear();
        for (id p : m_fxPipes) if (p) mac::send<void>(p, "release");
        m_fxPipes.clear();
        if (m_atlas) { mac::send<void>(m_atlas, "release"); m_atlas = nullptr; }
        if (m_sampler) { mac::send<void>(m_sampler, "release"); m_sampler = nullptr; }
        if (m_qPipe) { mac::send<void>(m_qPipe, "release"); m_qPipe = nullptr; }
        if (m_gPipe) { mac::send<void>(m_gPipe, "release"); m_gPipe = nullptr; }
        if (m_tPipe) { mac::send<void>(m_tPipe, "release"); m_tPipe = nullptr; }
        if (m_queue) { mac::send<void>(m_queue, "release"); m_queue = nullptr; }
        if (m_dev) { mac::send<void>(m_dev, "release"); m_dev = nullptr; }
        if (m_mtlLib) { dlclose(m_mtlLib); m_mtlLib = nullptr; }
    }

    void resize(u32 width, u32 height) override {
        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;
        if (m_layer) {
            mac::NSSize ds{ static_cast<double>(m_w), static_cast<double>(m_h) };
            mac::send<void>(m_layer, "setDrawableSize:", ds);
        }
    }

    void render(const DrawList& list) override {
        if (!m_layer || !m_queue || !m_dev) return;
        uploadAtlas(list);
        pack(list);
        m_drawable = mac::send<id>(m_layer, "nextDrawable");
        if (!m_drawable) return;
        id dstTex = mac::send<id>(m_drawable, "texture");
        m_lastTex = dstTex;

        id rpd = mac::send<id>(mac::cls("MTLRenderPassDescriptor"), "renderPassDescriptor");
        id cas = mac::send<id>(rpd, "colorAttachments");
        id ca0 = mac::send<id>(cas, "objectAtIndexedSubscript:", static_cast<uint64_t>(0));
        mac::send<void>(ca0, "setTexture:", dstTex);
        mac::send<void>(ca0, "setLoadAction:", kLoadClear);
        mac::send<void>(ca0, "setStoreAction:", kStoreStore);

        id cmdBuf = mac::send<id>(m_queue, "commandBuffer");
        id enc = mac::send<id>(cmdBuf, "renderCommandEncoderWithDescriptor:", rpd);
        FrameUni uni{ list.width > 1.0f ? list.width : static_cast<f32>(m_w), list.height > 1.0f ? list.height : static_cast<f32>(m_h), list.dpiScale > 0.25f ? list.dpiScale : 1.0f, 0.0f };
        mac::send<void>(enc, "setVertexBytes:length:atIndex:", &uni, static_cast<uint64_t>(sizeof(uni)), static_cast<uint64_t>(1));
        mac::send<void>(enc, "setFragmentSamplerState:atIndex:", m_sampler, static_cast<uint64_t>(0));

        id qBuf = m_qV.empty() ? nullptr : mac::send<id>(m_dev, "newBufferWithBytes:length:options:", m_qV.data(), static_cast<uint64_t>(m_qV.size() * sizeof(MtlQuadV)), static_cast<uint64_t>(0));
        id gBuf = m_gV.empty() ? nullptr : mac::send<id>(m_dev, "newBufferWithBytes:length:options:", m_gV.data(), static_cast<uint64_t>(m_gV.size() * sizeof(MtlGlyphV)), static_cast<uint64_t>(0));
        id tBuf = m_tV.empty() ? nullptr : mac::send<id>(m_dev, "newBufferWithBytes:length:options:", m_tV.data(), static_cast<uint64_t>(m_tV.size() * sizeof(MtlTriV)), static_cast<uint64_t>(0));

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0 && qBuf) {
                mac::send<void>(enc, "setRenderPipelineState:", m_qPipe);
                mac::send<void>(enc, "setVertexBuffer:offset:atIndex:", qBuf, static_cast<uint64_t>(0), static_cast<uint64_t>(0));
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    id mt = (tex != kNoTexture && tex <= m_tex.size() && m_tex[tex - 1].tex) ? m_tex[tex - 1].tex : m_atlas;
                    if (mt) mac::send<void>(enc, "setFragmentTexture:atIndex:", mt, static_cast<uint64_t>(0));
                    mac::send<void>(enc, "drawPrimitives:vertexStart:vertexCount:", kPrimTriangle, static_cast<uint64_t>(cur * 6u), static_cast<uint64_t>((runEnd - cur) * 6u));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && gBuf && m_atlas) {
                mac::send<void>(enc, "setRenderPipelineState:", m_gPipe);
                mac::send<void>(enc, "setVertexBuffer:offset:atIndex:", gBuf, static_cast<uint64_t>(0), static_cast<uint64_t>(0));
                mac::send<void>(enc, "setFragmentTexture:atIndex:", m_atlas, static_cast<uint64_t>(0));
                mac::send<void>(enc, "drawPrimitives:vertexStart:vertexCount:", kPrimTriangle, static_cast<uint64_t>(cmd.offset * 6u), static_cast<uint64_t>(cmd.count * 6u));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0 && tBuf) {
                mac::send<void>(enc, "setRenderPipelineState:", m_tPipe);
                mac::send<void>(enc, "setVertexBuffer:offset:atIndex:", tBuf, static_cast<uint64_t>(0), static_cast<uint64_t>(0));
                mac::send<void>(enc, "drawPrimitives:vertexStart:vertexCount:", kPrimTriangle, static_cast<uint64_t>(cmd.offset), static_cast<uint64_t>(cmd.count));
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                drawFx(enc, list, list.shaderCalls[cmd.offset], uni);
            }
        }
        mac::send<void>(enc, "endEncoding");
        m_pendingCmd = cmdBuf;
        if (qBuf) mac::send<void>(qBuf, "release");
        if (gBuf) mac::send<void>(gBuf, "release");
        if (tBuf) mac::send<void>(tBuf, "release");
    }

    void present(bool vsync) override {
        if (m_layer) mac::send<void>(m_layer, "setDisplaySyncEnabled:", static_cast<signed char>(vsync ? 1 : 0));
        if (m_pendingCmd && m_drawable) {
            mac::send<void>(m_pendingCmd, "presentDrawable:", m_drawable);
            mac::send<void>(m_pendingCmd, "commit");
        }
        m_pendingCmd = nullptr; m_drawable = nullptr;
    }

    bool saveSnapshot(Str path) override {
        if (!m_lastTex || m_w == 0 || m_h == 0) return false;
        std::vector<u8> bgra(static_cast<size_t>(m_w) * m_h * 4u);
        MTLRegion reg{ { 0, 0, 0 }, { m_w, m_h, 1 } };
        mac::send<void>(m_lastTex, "getBytes:bytesPerRow:fromRegion:mipmapLevel:", bgra.data(), static_cast<uint64_t>(m_w * 4u), reg, static_cast<uint64_t>(0));
        return writePngBgra(path, m_w, m_h, bgra.data(), m_w * 4u);
    }

    TextureId createTextureRgba(u32 w, u32 h, const u8* rgba) override {
        if (!m_dev || !rgba || w == 0 || h == 0) return kNoTexture;
        id desc = mac::send<id>(mac::cls("MTLTextureDescriptor"), "texture2DDescriptorWithPixelFormat:width:height:mipmapped:", kFmtRgba8Unorm, static_cast<uint64_t>(w), static_cast<uint64_t>(h), static_cast<signed char>(0));
        mac::send<void>(desc, "setUsage:", kUsageShaderRead);
        id t = mac::send<id>(m_dev, "newTextureWithDescriptor:", desc);
        if (!t) return kNoTexture;
        MTLRegion reg{ { 0, 0, 0 }, { w, h, 1 } };
        mac::send<void>(t, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), rgba, static_cast<uint64_t>(w * 4u));
        m_tex.push_back({ t, w, h });
        return static_cast<TextureId>(m_tex.size());
    }
    bool updateTextureRgba(TextureId tex, u32 w, u32 h, const u8* rgba) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].tex || !rgba) return false;
        if (m_tex[tex - 1].w != w || m_tex[tex - 1].h != h) return false;
        MTLRegion reg{ { 0, 0, 0 }, { w, h, 1 } };
        mac::send<void>(m_tex[tex - 1].tex, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), rgba, static_cast<uint64_t>(w * 4u));
        return true;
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
        if (tex == kNoTexture || tex > m_tex.size()) return {};
        return { static_cast<f32>(m_tex[tex - 1].w), static_cast<f32>(m_tex[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].tex) return;
        mac::send<void>(m_tex[tex - 1].tex, "release"); m_tex[tex - 1] = {};
    }
    TextureId createTextureFloat(u32 w, u32 h, const f32* rgba) override {
        if (!m_dev || !rgba || w == 0 || h == 0) return kNoTexture;
        id desc = mac::send<id>(mac::cls("MTLTextureDescriptor"), "texture2DDescriptorWithPixelFormat:width:height:mipmapped:", kFmtRgba32Float, static_cast<uint64_t>(w), static_cast<uint64_t>(h), static_cast<signed char>(0));
        mac::send<void>(desc, "setUsage:", kUsageShaderRead);
        id t = mac::send<id>(m_dev, "newTextureWithDescriptor:", desc);
        if (!t) return kNoTexture;
        MTLRegion reg{ { 0, 0, 0 }, { w, h, 1 } };
        mac::send<void>(t, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), rgba, static_cast<uint64_t>(w * 16u));
        m_tex.push_back({ t, w, h }); return static_cast<TextureId>(m_tex.size());
    }
    bool updateTextureFloat(TextureId tex, u32 w, u32 h, const f32* rgba) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].tex || !rgba || m_tex[tex - 1].w != w || m_tex[tex - 1].h != h) return false;
        MTLRegion reg{ { 0, 0, 0 }, { w, h, 1 } };
        mac::send<void>(m_tex[tex - 1].tex, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), rgba, static_cast<uint64_t>(w * 16u));
        return true;
    }
    ShaderId createShader(Str src, Str) override { return createShaderGlsl(src); }
    ShaderId createShaderGlsl(Str src) override {
        if (!m_dev || src.empty()) return kNoShader;
        std::string msl = rcore::buildFxProgram(src, rcore::FxTarget::Msl);
        id err = nullptr;
        id lib = mac::send<id>(m_dev, "newLibraryWithSource:options:error:", mac::nsString(msl.c_str()), static_cast<id>(nullptr), &err);
        if (!lib) return kNoShader;
        id vd = mac::send<id>(mac::cls("MTLVertexDescriptor"), "vertexDescriptor");
        id pipe = makePipeline(lib, "fxVS", "fxFS", vd);
        mac::send<void>(lib, "release");
        if (!pipe) return kNoShader;
        m_fxPipes.push_back(pipe); return static_cast<ShaderId>(m_fxPipes.size());
    }
    void destroyShader(ShaderId sh) override {
        if (sh == kNoShader || sh > m_fxPipes.size() || !m_fxPipes[sh - 1]) return;
        mac::send<void>(m_fxPipes[sh - 1], "release"); m_fxPipes[sh - 1] = nullptr;
    }

private:
    void drawFx(id enc, const DrawList& list, const ShaderCall& sc, const FrameUni& uni) {
        if (sc.shader == kNoShader || sc.shader > m_fxPipes.size() || !m_fxPipes[sc.shader - 1]) return;
        FxUniforms fu{
            { uni.viewX, uni.viewY, uni.dpi, list.time }, { list.mouse.x, list.mouse.y, 0.0f, 0.0f },
            { sc.rect.x, sc.rect.y, sc.rect.w, sc.rect.h }, { sc.clip.x, sc.clip.y, sc.clip.w, sc.clip.h },
            { sc.clipRad.x, sc.clipRad.y, sc.clipRad.z, sc.clipRad.w }, { sc.radius.x, sc.radius.y, sc.radius.z, sc.radius.w },
            { sc.opacity, sc.emissive, 0.0f, 0.0f },
            { sc.params.p0.x, sc.params.p0.y, sc.params.p0.z, sc.params.p0.w },
            { sc.params.p1.x, sc.params.p1.y, sc.params.p1.z, sc.params.p1.w },
            { sc.params.p2.x, sc.params.p2.y, sc.params.p2.z, sc.params.p2.w },
            { sc.params.p3.x, sc.params.p3.y, sc.params.p3.z, sc.params.p3.w },
        };
        mac::send<void>(enc, "setRenderPipelineState:", m_fxPipes[sc.shader - 1]);
        mac::send<void>(enc, "setVertexBytes:length:atIndex:", &fu, static_cast<uint64_t>(sizeof(fu)), static_cast<uint64_t>(0));
        mac::send<void>(enc, "setFragmentBytes:length:atIndex:", &fu, static_cast<uint64_t>(sizeof(fu)), static_cast<uint64_t>(0));
        id it = (sc.texId != kNoTexture && sc.texId <= m_tex.size() && m_tex[sc.texId - 1].tex) ? m_tex[sc.texId - 1].tex : m_atlas;
        if (it) mac::send<void>(enc, "setFragmentTexture:atIndex:", it, static_cast<uint64_t>(2));
        mac::send<void>(enc, "drawPrimitives:vertexStart:vertexCount:", kPrimTriangle, static_cast<uint64_t>(0), static_cast<uint64_t>(6));
    }
    static void setAttr(id vd, uint64_t idx, uint64_t fmt, uint64_t off) {
        id attrs = mac::send<id>(vd, "attributes");
        id a = mac::send<id>(attrs, "objectAtIndexedSubscript:", idx);
        mac::send<void>(a, "setFormat:", fmt);
        mac::send<void>(a, "setOffset:", off);
        mac::send<void>(a, "setBufferIndex:", static_cast<uint64_t>(0));
    }
    static id makeQuadDesc() {
        id vd = mac::send<id>(mac::cls("MTLVertexDescriptor"), "vertexDescriptor");
        setAttr(vd, 0, kFmtFloat2, offsetof(MtlQuadV, x)); setAttr(vd, 1, kFmtFloat4, offsetof(MtlQuadV, r));
        setAttr(vd, 2, kFmtFloat4, offsetof(MtlQuadV, rx)); setAttr(vd, 3, kFmtFloat4, offsetof(MtlQuadV, radTL));
        setAttr(vd, 4, kFmtFloat4, offsetof(MtlQuadV, bdrT)); setAttr(vd, 5, kFmtFloat4, offsetof(MtlQuadV, c2r));
        setAttr(vd, 6, kFmtFloat4, offsetof(MtlQuadV, cx)); setAttr(vd, 7, kFmtFloat4, offsetof(MtlQuadV, crTL));
        setAttr(vd, 8, kFmtFloat4, offsetof(MtlQuadV, u0)); setAttr(vd, 9, kFmtFloat4, offsetof(MtlQuadV, kind));
        setAttr(vd, 10, kFmtFloat4, offsetof(MtlQuadV, shdOx)); setAttr(vd, 11, kFmtFloat4, offsetof(MtlQuadV, rotRad));
        setAttr(vd, 12, kFmtFloat4, offsetof(MtlQuadV, br));
        id l0 = mac::send<id>(mac::send<id>(vd, "layouts"), "objectAtIndexedSubscript:", static_cast<uint64_t>(0));
        mac::send<void>(l0, "setStride:", static_cast<uint64_t>(sizeof(MtlQuadV)));
        return vd;
    }
    static id makeGlyphDesc() {
        id vd = mac::send<id>(mac::cls("MTLVertexDescriptor"), "vertexDescriptor");
        setAttr(vd, 0, kFmtFloat2, offsetof(MtlGlyphV, x)); setAttr(vd, 1, kFmtFloat2, offsetof(MtlGlyphV, u));
        setAttr(vd, 2, kFmtFloat4, offsetof(MtlGlyphV, r)); setAttr(vd, 3, kFmtFloat4, offsetof(MtlGlyphV, cx));
        setAttr(vd, 4, kFmtFloat4, offsetof(MtlGlyphV, crTL));
        id l0 = mac::send<id>(mac::send<id>(vd, "layouts"), "objectAtIndexedSubscript:", static_cast<uint64_t>(0));
        mac::send<void>(l0, "setStride:", static_cast<uint64_t>(sizeof(MtlGlyphV)));
        return vd;
    }
    static id makeTriDesc() {
        id vd = mac::send<id>(mac::cls("MTLVertexDescriptor"), "vertexDescriptor");
        setAttr(vd, 0, kFmtFloat2, offsetof(MtlTriV, x)); setAttr(vd, 1, kFmtFloat4, offsetof(MtlTriV, r));
        setAttr(vd, 2, kFmtFloat4, offsetof(MtlTriV, cx)); setAttr(vd, 3, kFmtFloat4, offsetof(MtlTriV, crTL));
        id l0 = mac::send<id>(mac::send<id>(vd, "layouts"), "objectAtIndexedSubscript:", static_cast<uint64_t>(0));
        mac::send<void>(l0, "setStride:", static_cast<uint64_t>(sizeof(MtlTriV)));
        return vd;
    }
    id makePipeline(id lib, const char* vsName, const char* fsName, id vd) {
        id vs = mac::send<id>(lib, "newFunctionWithName:", mac::nsString(vsName));
        id fs = mac::send<id>(lib, "newFunctionWithName:", mac::nsString(fsName));
        if (!vs || !fs) return nullptr;
        id desc = mac::send<id>(mac::send<id>(mac::cls("MTLRenderPipelineDescriptor"), "alloc"), "init");
        mac::send<void>(desc, "setVertexFunction:", vs);
        mac::send<void>(desc, "setFragmentFunction:", fs);
        mac::send<void>(desc, "setVertexDescriptor:", vd);
        id ca0 = mac::send<id>(mac::send<id>(desc, "colorAttachments"), "objectAtIndexedSubscript:", static_cast<uint64_t>(0));
        mac::send<void>(ca0, "setPixelFormat:", kFmtBgra8Srgb);
        mac::send<void>(ca0, "setBlendingEnabled:", static_cast<signed char>(1));
        mac::send<void>(ca0, "setSourceRGBBlendFactor:", kBlendOne);
        mac::send<void>(ca0, "setDestinationRGBBlendFactor:", kBlendOneMinusSrcA);
        mac::send<void>(ca0, "setSourceAlphaBlendFactor:", kBlendOne);
        mac::send<void>(ca0, "setDestinationAlphaBlendFactor:", kBlendOneMinusSrcA);
        id err = nullptr;
        id pipe = mac::send<id>(m_dev, "newRenderPipelineStateWithDescriptor:error:", desc, &err);
        mac::send<void>(desc, "release"); mac::send<void>(vs, "release"); mac::send<void>(fs, "release");
        return pipe;
    }
    void pack(const DrawList& list) {
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        m_qV.clear(); m_gV.clear(); m_tV.clear();
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1); rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
            f32 pad = rcore::quadBoundsPad(q);
            f32 cx = q.x + q.w * 0.5f, cy = q.y + q.h * 0.5f, hx = q.w * 0.5f + pad, hy = q.h * 0.5f + pad;
            f32 ca = std::cos(q.rotRad), sa = std::sin(q.rotRad);
            f32 ga = q.gradMode > 0.5f ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
            f32 crn[6][2] = { {-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1} };
            for (int k = 0; k < 6; ++k) {
                f32 lx = crn[k][0] * hx * q.scaleX, ly = crn[k][1] * hy * q.scaleY;
                m_qV.push_back({ cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, r0, g0, b0, a0, q.x, q.y, q.w, q.h,
                    q.radTL, q.radTR, q.radBR, q.radBL, q.bdrT, q.bdrR, q.bdrB, q.bdrL, r1, g1, b1, a1,
                    q.clipX, q.clipY, q.clipW, q.clipH, q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL,
                    q.u0, q.v0, q.u1, q.v1, static_cast<f32>(q.kind), q.opacity * ops.quadOp[i], q.gradMode, q.cornerSmooth,
                    q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, ga, br, bg, bb, ba });
            }
        }
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gg, b, a; rcore::unpackRgba(g.color, r, gg, b, a); a *= ops.glyphOp[i];
            f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
            for (int k = 0; k < 6; ++k) m_gV.push_back({ g.x + uvs[k][0] * g.w, g.y + uvs[k][1] * g.h, lerpf(g.u0, g.u1, uvs[k][0]), lerpf(g.v0, g.v1, uvs[k][1]), r, gg, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a); a *= ops.triOp[i];
            m_tV.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
    }
    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (m_atlas) mac::send<void>(m_atlas, "release");
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            id desc = mac::send<id>(mac::cls("MTLTextureDescriptor"), "texture2DDescriptorWithPixelFormat:width:height:mipmapped:", kFmtR8Unorm, static_cast<uint64_t>(m_atlasW), static_cast<uint64_t>(m_atlasH), static_cast<signed char>(0));
            mac::send<void>(desc, "setUsage:", kUsageShaderRead);
            m_atlas = mac::send<id>(m_dev, "newTextureWithDescriptor:", desc);
            if (!m_atlas) return;
            MTLRegion reg{ { 0, 0, 0 }, { m_atlasW, m_atlasH, 1 } };
            mac::send<void>(m_atlas, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), list.atlasData, static_cast<uint64_t>(m_atlasW));
            return;
        }
        if (list.atlasDirty) {
            MTLRegion reg{ { 0, 0, 0 }, { m_atlasW, m_atlasH, 1 } };
            mac::send<void>(m_atlas, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", reg, static_cast<uint64_t>(0), list.atlasData, static_cast<uint64_t>(m_atlasW));
        }
    }

    void* m_mtlLib = nullptr;
    id m_dev = nullptr, m_layer = nullptr, m_queue = nullptr, m_sampler = nullptr;
    id m_qPipe = nullptr, m_gPipe = nullptr, m_tPipe = nullptr, m_atlas = nullptr;
    id m_drawable = nullptr, m_pendingCmd = nullptr, m_lastTex = nullptr;
    u32 m_w = 1280, m_h = 800, m_atlasW = 0, m_atlasH = 0;
    std::vector<MtlTex> m_tex;
    std::vector<id> m_fxPipes;
    std::vector<MtlQuadV> m_qV;
    std::vector<MtlGlyphV> m_gV;
    std::vector<MtlTriV> m_tV;
};

}

Renderer* createMetalRenderer() { return new MetalRenderer(); }

}

#endif
