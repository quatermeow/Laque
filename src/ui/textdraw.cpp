#include "ui/internal.h"
#include "core/str.h"
#if !defined(_WIN32)
#include "text/ttf/fallback.h"
#endif
#include <cmath>
#include <cstring>
#include <vector>

namespace laque {

void syncColorEmojiAtlas(ContextImpl& ctx) {
    if (!ctx.text || !ctx.renderer) return;
    const u8* data = ctx.text->colorAtlasData();
    u32 w = ctx.text->colorAtlasWidth();
    u32 h = ctx.text->colorAtlasHeight();
    if (!data || w == 0 || h == 0) return;
    if (ctx.colorEmojiTex == kNoTexture || ctx.colorEmojiW != w || ctx.colorEmojiH != h) {
        if (ctx.colorEmojiTex != kNoTexture) ctx.renderer->destroyTexture(ctx.colorEmojiTex);
        ctx.colorEmojiTex = ctx.renderer->createTextureRgba(w, h, data);
        ctx.colorEmojiW = w;
        ctx.colorEmojiH = h;
        ctx.text->clearColorAtlasDirty();
        ctx.text->clearColorAtlasReset();
        return;
    }
    if (ctx.text->colorAtlasDirty() || ctx.text->colorAtlasWasReset()) {
        ctx.renderer->updateTextureRgba(ctx.colorEmojiTex, w, h, data);
        ctx.text->clearColorAtlasDirty();
        ctx.text->clearColorAtlasReset();
    }
}

void emitStyledTextSpans(ContextImpl& ctx, Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (!ctx.text || spans.count == 0) return;
    f32 asc = ctx.text->ascent(style);
    f32 lineH = ctx.text->lineHeight(style);
    f32 dpi = ctx.dpi > 0.25f ? ctx.dpi : 1.0f;
    f32 invDpi = 1.0f / dpi;
    auto snapPx = [dpi, invDpi](f32 v) { return std::floor(v * dpi + 0.5f) * invDpi; };
    f32 cx = snapPx(pos.x);
    f32 cy = snapPx(pos.y);
    f32 startX = cx;
    f32 boost = ctx.theme.dark ? 1.02f : 0.88f;
    f32 clipTop = clip.y - lineH;
    f32 clipBot = clip.bottom() + lineH;
    f32 clipRight = clip.right() + style.size * 2.0f;

    auto decoLine = [&](f32 x0, f32 x1, f32 y, f32 th, u32 col) {
        if (x1 <= x0 + 0.5f) return;
        QuadInst q{};
        q.x = x0; q.y = std::floor(y); q.w = x1 - x0; q.h = th;
        q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
        q.clipRadTL = clipRad.x; q.clipRadTR = clipRad.y; q.clipRadBR = clipRad.z; q.clipRadBL = clipRad.w;
        q.bg0 = col; q.bg1 = col; q.opacity = 1.0f; q.kind = QuadSolid;
        emitQuadRaw(ctx, q, layer);
    };
    auto flushDeco = [&](f32 x0, f32 x1, f32 yBase, u32 col) {
        f32 th = style.size >= 18.0f ? 1.5f : 1.0f;
        if (style.underline) decoLine(x0, x1, yBase + asc + 2.0f, th, col);
        if (style.strikethrough) decoLine(x0, x1, yBase + asc - style.size * 0.28f, th, col);
    };

    u32 prevCp = 0;
    auto drawCp = [&](u32 cp, u32 col, Weight wt) {
        if (prevCp != 0) {
            cx += ctx.text->kerningPair(prevCp, cp, style.family, style.size, wt);
        }
        if (cx > clipRight && !style.underline && !style.strikethrough) {
            prevCp = cp;
            return;
        }
        GlyphInfo g = ctx.text->glyphStyled(cp, style.family, style.size, wt, style.italic);
        if (g.valid && g.w > 0.0f && g.h > 0.0f) {
            f32 gx = snapPx(cx + g.bearingX);
            f32 gy = snapPx(cy + asc - g.bearingY);
            if (gx + g.w >= clip.x && gx <= clip.right()) {
                if (g.isColor) {
                    syncColorEmojiAtlas(ctx);
                    if (ctx.colorEmojiTex != kNoTexture) {
                        QuadInst q{};
                        q.x = gx; q.y = gy; q.w = g.w; q.h = g.h;
                        q.u0 = g.u0; q.v0 = g.v0; q.u1 = g.u1; q.v1 = g.v1;
                        q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
                        q.clipRadTL = clipRad.x; q.clipRadTR = clipRad.y; q.clipRadBR = clipRad.z; q.clipRadBL = clipRad.w;
                        q.bg0 = Color::white().pack(); q.bg1 = q.bg0;
                        q.opacity = static_cast<f32>((col >> 24) & 0xFFu) / 255.0f;
                        q.kind = QuadImage;
                        q.texId = ctx.colorEmojiTex;
                        emitQuadRaw(ctx, q, layer);
                    }
                    cx += g.advance + style.tracking;
                    prevCp = cp;
                    return;
                }
                if (style.shadowColor.visible()) {
                    GlyphInst sg{};
                    sg.x = gx + style.shadowOx;
                    sg.y = gy + style.shadowOy;
                    sg.w = g.w; sg.h = g.h;
                    sg.u0 = g.u0; sg.v0 = g.v0; sg.u1 = g.u1; sg.v1 = g.v1;
                    sg.clipX = clip.x; sg.clipY = clip.y; sg.clipW = clip.w; sg.clipH = clip.h;
                    sg.clipRadTL = clipRad.x; sg.clipRadTR = clipRad.y; sg.clipRadBR = clipRad.z; sg.clipRadBL = clipRad.w;
                    sg.color = style.shadowColor.pack(); sg.gammaBoost = boost; sg.emissive = 0.0f;
                    emitGlyphRaw(ctx, sg, layer);
                }
                GlyphInst gi{};
                gi.x = gx;
                gi.y = gy;
                gi.w = g.w; gi.h = g.h;
                gi.u0 = g.u0; gi.v0 = g.v0; gi.u1 = g.u1; gi.v1 = g.v1;
                gi.clipX = clip.x; gi.clipY = clip.y; gi.clipW = clip.w; gi.clipH = clip.h;
                gi.clipRadTL = clipRad.x; gi.clipRadTR = clipRad.y; gi.clipRadBR = clipRad.z; gi.clipRadBL = clipRad.w;
                gi.color = col; gi.gammaBoost = boost; gi.emissive = style.emissive;
                emitGlyphRaw(ctx, gi, layer);
            }
        }
        cx += g.advance + style.tracking;
        prevCp = cp;
    };

    for (u32 si = 0; si < spans.count; ++si) {
        const TextSpan& sp = spans[si];
        u32 col = sp.color.pack();
        Weight wt = sp.weight != Weight::Regular ? sp.weight : style.weight;
        f32 segStart = cx;
#if !defined(_WIN32)
        if (ttf::hasRtlText(sp.text)) {
            std::vector<u32> lineCps;
            std::vector<u32> visCps;
            auto emitRtlLine = [&]() {
                if (lineCps.empty()) return;
                if (cy >= clipTop && cy <= clipBot) {
                    ttf::reorderBidiLine(lineCps.data(), static_cast<u32>(lineCps.size()), visCps);
                    for (u32 rcp : visCps) {
                        if (rcp == '\t') {
                            cx += ctx.text->glyphAdvanceOnly(' ', style.family, style.size, wt) * 4.0f;
                            prevCp = 0;
                        } else {
                            drawCp(rcp, col, wt);
                        }
                    }
                }
                lineCps.clear();
            };
            size_t ri = 0;
            while (ri < sp.text.size()) {
                u32 cp = utf8Decode(sp.text, ri);
                if (cp == '\r') continue;
                if (cp == '\n') {
                    emitRtlLine();
                    flushDeco(segStart, cx, cy, col);
                    cx = startX; segStart = startX; cy += lineH;
                    prevCp = 0;
                    continue;
                }
                lineCps.push_back(cp);
            }
            emitRtlLine();
            flushDeco(segStart, cx, cy, col);
            continue;
        }
#endif
        size_t i = 0;
        while (i < sp.text.size()) {
            u32 cp = utf8Decode(sp.text, i);
            if (cp == '\r') continue;
            if (cp == '\n') {
                flushDeco(segStart, cx, cy, col);
                cx = startX; segStart = startX; cy += lineH;
                prevCp = 0;
                continue;
            }
            if (cy < clipTop || cy > clipBot) {
                prevCp = 0;
                continue;
            }
            if (cp == '\t') {
                cx += ctx.text->glyphAdvanceOnly(' ', style.family, style.size, wt) * 4.0f;
                prevCp = 0;
                continue;
            }
            drawCp(cp, col, wt);
        }
        flushDeco(segStart, cx, cy, col);
    }
}

void emitStyledText(ContextImpl& ctx, Str text, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (text.empty()) return;
    if (!style.wrap) {
        if (style.ellipsis && clip.w > 8.0f && ctx.text) {
            f32 avail = clip.right() - pos.x;
            TextMetrics m = ctx.text->measure(text, style, 0.0f);
            if (m.width > avail && avail > 12.0f) {
                f32 ellW = ctx.text->glyphAdvanceOnly('.', style.family, style.size, style.weight) * 3.0f;
                size_t p = 0;
                f32 w = 0.0f;
                size_t cut = 0;
                u32 prevCp = 0;
                while (p < text.size()) {
                    size_t next = p;
                    u32 cp = utf8Decode(text, next);
                    f32 adv = ctx.text->glyphAdvanceOnly(cp, style.family, style.size, style.weight) + style.tracking;
                    if (prevCp != 0) adv += ctx.text->kerningPair(prevCp, cp, style.family, style.size, style.weight);
                    if (w + adv + ellW > avail) break;
                    w += adv;
                    cut = next;
                    p = next;
                    prevCp = cp;
                }
                char* buf = static_cast<char*>(ctx.arena.alloc(cut + 3, 1));
                if (cut > 0) std::memcpy(buf, text.data(), cut);
                buf[cut] = '.'; buf[cut + 1] = '.'; buf[cut + 2] = '.';
                TextSpan sp{ Str{ buf, cut + 3 }, style.color, style.weight };
                emitStyledTextSpans(ctx, { &sp, 1 }, pos, style, clip, clipRad, layer);
                return;
            }
        }
        TextSpan sp{ text, style.color, style.weight };
        emitStyledTextSpans(ctx, { &sp, 1 }, pos, style, clip, clipRad, layer);
        return;
    }

    f32 lineH = ctx.text ? ctx.text->lineHeight(style) : style.size * style.lineHeight;
    f32 maxW = clip.right() - pos.x;
    if (maxW < 24.0f) maxW = 24.0f;
    f32 clipTop = clip.y - lineH;
    f32 clipBot = clip.bottom() + lineH;
    size_t i = 0;
    f32 cy = pos.y;
    while (i < text.size()) {
        size_t lineStart = i;
        size_t lastSpace = std::string_view::npos;
        f32 w = 0.0f;
        u32 prevCp = 0;
        while (i < text.size()) {
            size_t next = i;
            u32 cp = utf8Decode(text, next);
            if (cp == '\n') {
                if (cy >= clipTop && cy <= clipBot) {
                    TextSpan sp{ text.substr(lineStart, i - lineStart), style.color, style.weight };
                    emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
                }
                i = next; cy += lineH; lineStart = i; w = 0.0f; lastSpace = std::string_view::npos; prevCp = 0;
                continue;
            }
            if (cp == ' ') lastSpace = i;
            f32 adv = ctx.text ? ctx.text->glyphAdvanceOnly(cp, style.family, style.size, style.weight) : style.size * 0.55f;
            if (ctx.text && prevCp != 0) adv += ctx.text->kerningPair(prevCp, cp, style.family, style.size, style.weight);
            if (w > 0.0f && w + adv > maxW) {
                size_t end = lastSpace != std::string_view::npos ? lastSpace : i;
                if (cy >= clipTop && cy <= clipBot) {
                    TextSpan sp{ text.substr(lineStart, end - lineStart), style.color, style.weight };
                    emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
                }
                i = (lastSpace != std::string_view::npos) ? lastSpace + 1 : end;
                cy += lineH; lineStart = i; w = 0.0f; lastSpace = std::string_view::npos; prevCp = 0;
                continue;
            }
            w += adv + style.tracking;
            prevCp = cp;
            i = next;
        }
        if (lineStart < text.size() && cy >= clipTop && cy <= clipBot) {
            TextSpan sp{ text.substr(lineStart, text.size() - lineStart), style.color, style.weight };
            emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
        }
    }
}

}
