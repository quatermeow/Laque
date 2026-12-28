#include "render/core/plan.h"
#include "render/vulkan/state.h"
#include <cmath>
#include <cstring>

namespace laque::vk {

void uploadVkVerts(VkGpuState& st, const DrawList& list,
    std::vector<VkQuadVert>& qVerts, std::vector<VkGlyphVert>& gVerts,
    std::vector<VkTriVert>& tVerts, std::vector<VkFxVert>& fVerts) {
    qVerts.clear();
    qVerts.reserve(static_cast<size_t>(list.quadCount) * 6u);
    for (u32 i = 0; i < list.quadCount; ++i) {
        const QuadInst& q = list.quads[i];
        f32 pad = rcore::quadBoundsPad(q);
        f32 x0 = q.x - pad, y0 = q.y - pad, x1 = q.x + q.w + pad, y1 = q.y + q.h + pad;
        f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
        rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
        rcore::unpackRgba(q.bg1, r1, g1, b1, a1);
        rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
        f32 ga = (q.gradMode > 0.5f && q.gradMode < 1.5f) ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
        auto push = [&](f32 px, f32 py) {
            qVerts.push_back({ px, py, r0, g0, b0, a0, q.x, q.y, q.w, q.h,
                q.radTL, q.radTR, q.radBR, q.radBL, q.bdrT, q.bdrR, q.bdrB, q.bdrL,
                r1, g1, b1, a1, q.clipX, q.clipY, q.clipW, q.clipH,
                q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL,
                q.u0, q.v0, q.u1, q.v1, static_cast<f32>(q.kind), q.opacity, q.gradMode, q.cornerSmooth,
                q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, ga, br, bg, bb, ba });
        };
        push(x0, y0); push(x1, y0); push(x1, y1);
        push(x0, y0); push(x1, y1); push(x0, y1);
    }
    if (!qVerts.empty()) {
        VkDeviceSize bytes = static_cast<VkDeviceSize>(qVerts.size() * sizeof(VkQuadVert));
        if (ensureHostBuf(st, st.qBuf, bytes, kBufferVertex)) std::memcpy(st.qBuf.mapped, qVerts.data(), static_cast<size_t>(bytes));
    }

    gVerts.clear();
    gVerts.reserve(static_cast<size_t>(list.glyphCount) * 6u);
    for (u32 i = 0; i < list.glyphCount; ++i) {
        const GlyphInst& g = list.glyphs[i];
        f32 r, gr, b, a; rcore::unpackRgba(g.color, r, gr, b, a);
        auto push = [&](f32 px, f32 py, f32 u, f32 v) {
            gVerts.push_back({ px, py, u, v, r, gr, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
        };
        push(g.x, g.y, g.u0, g.v0); push(g.x + g.w, g.y, g.u1, g.v0); push(g.x + g.w, g.y + g.h, g.u1, g.v1);
        push(g.x, g.y, g.u0, g.v0); push(g.x + g.w, g.y + g.h, g.u1, g.v1); push(g.x, g.y + g.h, g.u0, g.v1);
    }
    if (!gVerts.empty()) {
        VkDeviceSize bytes = static_cast<VkDeviceSize>(gVerts.size() * sizeof(VkGlyphVert));
        if (ensureHostBuf(st, st.gBuf, bytes, kBufferVertex)) std::memcpy(st.gBuf.mapped, gVerts.data(), static_cast<size_t>(bytes));
    }

    tVerts.clear();
    tVerts.reserve(list.triCount);
    for (u32 i = 0; i < list.triCount; ++i) {
        const TriVert& t = list.tris[i];
        f32 r, g, b, a; rcore::unpackRgba(t.color, r, g, b, a);
        tVerts.push_back({ t.x, t.y, r, g, b, a, t.clipX, t.clipY, t.clipW, t.clipH, t.clipRadTL, t.clipRadTR, t.clipRadBR, t.clipRadBL });
    }
    if (!tVerts.empty()) {
        VkDeviceSize bytes = static_cast<VkDeviceSize>(tVerts.size() * sizeof(VkTriVert));
        if (ensureHostBuf(st, st.tBuf, bytes, kBufferVertex)) std::memcpy(st.tBuf.mapped, tVerts.data(), static_cast<size_t>(bytes));
    }

    fVerts.clear();
    fVerts.reserve(static_cast<size_t>(list.shaderCallCount) * 6u);
    for (u32 i = 0; i < list.shaderCallCount; ++i) {
        const ShaderCall& sc = list.shaderCalls[i];
        f32 uv[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
        for (int k = 0; k < 6; ++k) {
            VkFxVert v{};
            v.x = sc.rect.x + uv[k][0] * sc.rect.w;
            v.y = sc.rect.y + uv[k][1] * sc.rect.h;
            v.u = uv[k][0]; v.v = uv[k][1];
            v.rx = sc.rect.x; v.ry = sc.rect.y; v.rw = sc.rect.w; v.rh = sc.rect.h;
            v.cx = sc.clip.x; v.cy = sc.clip.y; v.cw = sc.clip.w; v.ch = sc.clip.h;
            v.crTL = sc.clipRad.x; v.crTR = sc.clipRad.y; v.crBR = sc.clipRad.z; v.crBL = sc.clipRad.w;
            v.rTL = sc.radius.x; v.rTR = sc.radius.y; v.rBR = sc.radius.z; v.rBL = sc.radius.w;
            v.op = sc.opacity; v.em = sc.emissive; v.time = list.time; v.dpi = list.dpiScale;
            v.mx = list.mouse.x; v.my = list.mouse.y; v.vw = list.width; v.vh = list.height;
            v.p0[0] = sc.params.p0.x; v.p0[1] = sc.params.p0.y; v.p0[2] = sc.params.p0.z; v.p0[3] = sc.params.p0.w;
            v.p1[0] = sc.params.p1.x; v.p1[1] = sc.params.p1.y; v.p1[2] = sc.params.p1.z; v.p1[3] = sc.params.p1.w;
            v.p2[0] = sc.params.p2.x; v.p2[1] = sc.params.p2.y; v.p2[2] = sc.params.p2.z; v.p2[3] = sc.params.p2.w;
            v.p3[0] = sc.params.p3.x; v.p3[1] = sc.params.p3.y; v.p3[2] = sc.params.p3.z; v.p3[3] = sc.params.p3.w;
            fVerts.push_back(v);
        }
    }
    if (!fVerts.empty()) {
        VkDeviceSize bytes = static_cast<VkDeviceSize>(fVerts.size() * sizeof(VkFxVert));
        if (ensureHostBuf(st, st.fBuf, bytes, kBufferVertex)) std::memcpy(st.fBuf.mapped, fVerts.data(), static_cast<size_t>(bytes));
    }
}

}
