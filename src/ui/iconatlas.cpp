#include "ui/iconpen.h"
#include <cstring>

namespace laque {

namespace {

constexpr u32 kIconAtlasCols = 8;
constexpr u32 kIconAtlasRows = 8;
constexpr u32 kIconCellSize = 64;
constexpr u32 kIconPad = 4;
constexpr u32 kIconInnerSize = kIconCellSize - kIconPad * 2;
constexpr u32 kIconAtlasW = kIconAtlasCols * kIconCellSize;
constexpr u32 kIconAtlasH = kIconAtlasRows * kIconCellSize;
constexpr u32 kIconMaxSlots = kIconAtlasCols * kIconAtlasRows;
constexpr u32 kIconPlaceholderTex = 0xFFFFFFFEu;

void rasterizeIconSlot(ContextImpl& ctx, Icon icon, u32 slot) {
    if (ctx.iconAtlasRgba.size() != static_cast<size_t>(kIconAtlasW) * kIconAtlasH * 4u) {
        ctx.iconAtlasRgba.assign(static_cast<size_t>(kIconAtlasW) * kIconAtlasH * 4u, 0);
    }
    u8 alphaBuf[kIconCellSize * kIconCellSize] = {};
    Rect innerRect{ static_cast<f32>(kIconPad), static_cast<f32>(kIconPad),
        static_cast<f32>(kIconInnerSize), static_cast<f32>(kIconInnerSize) };
    IconPen p{ ctx, innerRect, { 0, 0, static_cast<f32>(kIconCellSize), static_cast<f32>(kIconCellSize) },
        Vec4{}, 0, Color::white(), 0xFFFFFFFFu, 0x00FFFFFFu,
        static_cast<f32>(kIconInnerSize) / 24.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
        alphaBuf, kIconCellSize, kIconCellSize, kIconCellSize };
    emitIconShapes(p, icon);

    u32 sx = (slot % kIconAtlasCols) * kIconCellSize;
    u32 sy = (slot / kIconAtlasCols) * kIconCellSize;
    for (u32 y = 0; y < kIconCellSize; ++y) {
        u8* dst = ctx.iconAtlasRgba.data() + (static_cast<size_t>(sy + y) * kIconAtlasW + sx) * 4u;
        const u8* src = alphaBuf + static_cast<size_t>(y) * kIconCellSize;
        for (u32 x = 0; x < kIconCellSize; ++x) {
            dst[x * 4u + 0u] = 255u;
            dst[x * 4u + 1u] = 255u;
            dst[x * 4u + 2u] = 255u;
            dst[x * 4u + 3u] = src[x];
        }
    }
    ctx.iconCached[slot] = 1u;
    ctx.iconAtlasDirty = true;
}

void patchIconTexIds(ContextImpl& ctx, TextureId tex) {
    if (tex == kNoTexture) return;
    for (u8 l = 0; l < kMaxLayers; ++l) {
        for (QuadInst& q : ctx.buckets[l].quads) {
            if (q.kind == QuadImage && q.texId == kIconPlaceholderTex) q.texId = tex;
        }
    }
}

}

bool tryEmitIconFromAtlas(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, f32 rotDeg, Vec2 scale, f32 emissive, u8 layer) {
    if (ctx.iconAtlasDisabled || !ctx.renderer) return false;
    u32 slot = static_cast<u32>(icon);
    if (slot == 0 || slot >= kIconMaxSlots) return false;

    if (!ctx.iconCached[slot]) {
        if (ctx.iconTex == kNoTexture) {
            u8 probe[4] = { 255, 255, 255, 0 };
            TextureId probeId = ctx.renderer->createTextureRgba(1, 1, probe);
            if (probeId == kNoTexture) {
                ctx.iconAtlasDisabled = true;
                return false;
            }
            ctx.renderer->destroyTexture(probeId);
        }
        rasterizeIconSlot(ctx, icon, slot);
    }

    u32 sx = (slot % kIconAtlasCols) * kIconCellSize + kIconPad;
    u32 sy = (slot / kIconAtlasCols) * kIconCellSize + kIconPad;
    f32 side = r.w < r.h ? r.w : r.h;
    f32 ox = r.x + (r.w - side) * 0.5f;
    f32 oy = r.y + (r.h - side) * 0.5f;

    QuadInst q{};
    q.x = ox; q.y = oy; q.w = side; q.h = side;
    q.u0 = static_cast<f32>(sx) / static_cast<f32>(kIconAtlasW);
    q.v0 = static_cast<f32>(sy) / static_cast<f32>(kIconAtlasH);
    q.u1 = static_cast<f32>(sx + kIconInnerSize) / static_cast<f32>(kIconAtlasW);
    q.v1 = static_cast<f32>(sy + kIconInnerSize) / static_cast<f32>(kIconAtlasH);
    q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
    q.clipRadTL = clipRad.x; q.clipRadTR = clipRad.y; q.clipRadBR = clipRad.z; q.clipRadBL = clipRad.w;
    q.bg0 = color.pack();
    q.bg1 = q.bg0;
    q.opacity = 1.0f;
    q.kind = QuadImage;
    q.texId = ctx.iconAtlasDirty ? kIconPlaceholderTex : (ctx.iconTex != kNoTexture ? ctx.iconTex : kIconPlaceholderTex);
    q.rotRad = rotDeg * 0.0174532925f;
    q.scaleX = scale.x;
    q.scaleY = scale.y;
    q.emissive = emissive;
    if (q.texId == kIconPlaceholderTex) ctx.iconAtlasNeedsPatch = true;
    emitQuadRaw(ctx, q, layer);
    return true;
}

void syncIconAtlas(ContextImpl& ctx) {
    if (!ctx.renderer || ctx.iconAtlasDisabled || ctx.iconAtlasRgba.empty()) return;
    if (ctx.iconAtlasDirty || ctx.iconTex == kNoTexture) {
        if (ctx.iconTex != kNoTexture) ctx.renderer->destroyTexture(ctx.iconTex);
        ctx.iconTex = ctx.renderer->createTextureRgba(kIconAtlasW, kIconAtlasH, ctx.iconAtlasRgba.data());
        ctx.iconAtlasDirty = false;
        if (ctx.iconTex == kNoTexture) {
            ctx.iconAtlasDisabled = true;
            return;
        }
        ctx.iconAtlasNeedsPatch = true;
    }
    if (ctx.iconAtlasNeedsPatch) {
        patchIconTexIds(ctx, ctx.iconTex);
        ctx.iconAtlasNeedsPatch = false;
    }
}

}
