#include "ui/internal.h"
#include "core/str.h"
#include "text/unicode.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace laque {

namespace {

void rescaleBucketGlyphs(ContextImpl& ctx, u32 oldW, u32 oldH, u32 newW, u32 newH) {
    if (oldW == 0 || oldH == 0 || newW == 0 || newH == 0 || (oldW == newW && oldH == newH)) return;
    f32 su = static_cast<f32>(oldW) / static_cast<f32>(newW);
    f32 sv = static_cast<f32>(oldH) / static_cast<f32>(newH);
    for (u8 l = 0; l < kMaxLayers; ++l) {
        for (GlyphInst& gi : ctx.buckets[l].glyphs) {
            gi.u0 *= su;
            gi.u1 *= su;
            gi.v0 *= sv;
            gi.v1 *= sv;
        }
    }
}

void emitGlyphInstance(ContextImpl& ctx, const GlyphInfo& g, f32 gx, f32 gy, u32 col, f32 boost,
    const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (!g.valid || g.w <= 0.0f || g.h <= 0.0f) return;
    if (gx + g.w < clip.x || gx > clip.right()) return;
    if (g.isColor) {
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

void patchEmojiTexIds(ContextImpl& ctx, TextureId tex) {
    if (tex == kNoTexture) return;
    for (u8 l = 0; l < kMaxLayers; ++l) {
        for (QuadInst& q : ctx.buckets[l].quads) {
            if (q.kind == QuadImage && q.texId == kNoTexture) q.texId = tex;
        }
    }
}

}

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
        patchEmojiTexIds(ctx, ctx.colorEmojiTex);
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
    FontFaceMetrics fm{};
    if (style.underline || style.strikethrough) {
        fm = ctx.text->faceMetrics(style.family, style.size, style.weight, style.italic);
    }
    f32 dpi = ctx.dpi > 0.25f ? ctx.dpi : 1.0f;
    f32 invDpi = 1.0f / dpi;
    auto snapPx = [dpi, invDpi](f32 v) { return std::floor(v * dpi + 0.5f) * invDpi; };
    auto snapGlyphX = [dpi, invDpi](f32 v) { return dpi < 1.75f ? std::floor(v * dpi + 0.5f) * invDpi : v; };

    f32 cx = snapPx(pos.x);
    f32 cy = snapPx(pos.y);
    f32 startX = cx;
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
        if (style.underline) decoLine(x0, x1, yBase + asc + fm.underlinePos, fm.underlineThick, col);
        if (style.strikethrough) decoLine(x0, x1, yBase + asc - fm.strikePos, fm.strikeThick, col);
    };

    std::vector<ShapedGlyph>& shaped = ctx.shapedScratch;
    u32 prevAtlasW = ctx.text->atlasWidth();
    u32 prevAtlasH = ctx.text->atlasHeight();

    auto checkAtlasGrew = [&]() {
        u32 nw = ctx.text->atlasWidth();
        u32 nh = ctx.text->atlasHeight();
        if (nw != prevAtlasW || nh != prevAtlasH) {
            rescaleBucketGlyphs(ctx, prevAtlasW, prevAtlasH, nw, nh);
            prevAtlasW = nw;
            prevAtlasH = nh;
        }
    };

    auto emitLineSlice = [&](Str line, Color textColor, Weight wt, f32 segBoost) {
        if (line.empty()) return;
        u32 col = textColor.pack();
        f32 segStart = cx;
        if (cy < clipTop || cy > clipBot) {
            return;
        }
        TextStyle runStyle = style;
        runStyle.color = textColor;
        runStyle.weight = wt;
        f32 runAdv = 0.0f;
        if (ctx.text->shapeLine(line, runStyle, cx, shaped, runAdv)) {
            checkAtlasGrew();
            for (const ShapedGlyph& sg : shaped) {
                f32 gx = snapGlyphX(sg.x + sg.glyph.bearingX);
                f32 gy = snapPx(cy + asc + sg.y - sg.glyph.bearingY);
                emitGlyphInstance(ctx, sg.glyph, gx, gy, col, segBoost, runStyle, clip, clipRad, layer);
            }
            cx += runAdv;
            flushDeco(segStart, cx, cy, col);
            return;
        }

        u32 prevCp = 0;
        size_t i = 0;
        while (i < line.size()) {
            u32 cp = utf8Decode(line, i);
            if (isZeroWidthCodepoint(cp)) continue;
            if (cp == '\t') {
                cx += ctx.text->glyphAdvanceOnly(' ', style.family, style.size, wt) * 4.0f;
                prevCp = 0;
                continue;
            }
            if (prevCp != 0 && !isCombiningMark(cp)) {
                cx += ctx.text->kerningPair(prevCp, cp, style.family, style.size, wt);
            }
            if (cx > clipRight && !style.underline && !style.strikethrough) {
                prevCp = cp;
                continue;
            }
            f32 subX = (cx * dpi) - std::floor(cx * dpi);
            GlyphInfo g = ctx.text->glyphSubpixel(cp, style.family, style.size, wt, style.italic, subX);
            checkAtlasGrew();
            f32 gx = isCombiningMark(cp) ? snapGlyphX(cx - g.w * 0.5f) : snapGlyphX(cx + g.bearingX);
            f32 gy = snapPx(cy + asc - g.bearingY);
            emitGlyphInstance(ctx, g, gx, gy, col, segBoost, runStyle, clip, clipRad, layer);
            if (!isCombiningMark(cp)) {
                cx += g.advance + style.tracking;
                prevCp = cp;
            }
        }
        flushDeco(segStart, cx, cy, col);
    };

    for (u32 si = 0; si < spans.count; ++si) {
        const TextSpan& sp = spans[si];
        Weight wt = sp.weight != Weight::Regular ? sp.weight : style.weight;
        f32 segBoost = computeTextGammaBoost(sp.color, ctx.theme.dark);
        size_t spPos = 0;
        size_t lineStart = 0;
        while (spPos < sp.text.size()) {
            char ch = sp.text[spPos];
            if (ch == '\r') {
                emitLineSlice(sp.text.substr(lineStart, spPos - lineStart), sp.color, wt, segBoost);
                ++spPos;
                lineStart = spPos;
                continue;
            }
            if (ch == '\n') {
                emitLineSlice(sp.text.substr(lineStart, spPos - lineStart), sp.color, wt, segBoost);
                cx = startX;
                cy += lineH;
                ++spPos;
                lineStart = spPos;
                continue;
            }
            ++spPos;
        }
        if (lineStart < sp.text.size()) {
            emitLineSlice(sp.text.substr(lineStart), sp.color, wt, segBoost);
        }
    }
}

void emitStyledText(ContextImpl& ctx, Str text, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (text.empty()) return;
    if (!style.wrap) {
        if (style.ellipsis && clip.w > 8.0f && ctx.text) {
            f32 avail = clip.right() - pos.x;
            TextMetrics m = ctx.text->measure(text, style, 0.0f);
            if (m.width > avail && avail > 12.0f) {
                GlyphInfo ellG = ctx.text->glyphStyled(0x2026u, style.family, style.size, style.weight, style.italic);
                bool useUnicodeEll = ellG.valid && ellG.w > 0.0f;
                const char* ellStr = useUnicodeEll ? "\xE2\x80\xA6" : "...";
                size_t ellBytes = useUnicodeEll ? 3u : 3u;
                f32 ellW = useUnicodeEll
                    ? ellG.advance
                    : ctx.text->glyphAdvanceOnly('.', style.family, style.size, style.weight) * 3.0f;
                size_t p = 0;
                f32 w = 0.0f;
                size_t cut = 0;
                u32 prevCp = 0;
                while (p < text.size()) {
                    size_t next = p;
                    u32 cp = utf8Decode(text, next);
                    if (cp == '\r' || cp == '\n') break;
                    f32 adv = (isZeroWidthCodepoint(cp) || isCombiningMark(cp))
                        ? 0.0f
                        : (ctx.text->glyphAdvanceOnly(cp, style.family, style.size, style.weight) + style.tracking);
                    if (prevCp != 0 && adv > 0.0f) adv += ctx.text->kerningPair(prevCp, cp, style.family, style.size, style.weight);
                    if (w + adv + ellW > avail) break;
                    w += adv;
                    cut = next;
                    p = next;
                    if (!isZeroWidthCodepoint(cp) && !isCombiningMark(cp)) prevCp = cp;
                }
                char* buf = static_cast<char*>(ctx.arena.alloc(cut + ellBytes, 1));
                if (cut > 0) std::memcpy(buf, text.data(), cut);
                std::memcpy(buf + cut, ellStr, ellBytes);
                TextSpan sp{ Str{ buf, cut + ellBytes }, style.color, style.weight };
                emitStyledTextSpans(ctx, { &sp, 1 }, pos, style, clip, clipRad, layer);
                return;
            }
        }
        TextSpan sp{ text, style.color, style.weight };
        emitStyledTextSpans(ctx, { &sp, 1 }, pos, style, clip, clipRad, layer);
        return;
    }

    f32 lineH = ctx.text ? ctx.text->lineHeight(style) : style.size * style.lineHeight;
    f32 maxW = style.align == TextAlign::Left ? (clip.right() - pos.x) : clip.w;
    if (maxW < 24.0f) maxW = 24.0f;
    f32 clipTop = clip.y - lineH;
    f32 clipBot = clip.bottom() + lineH;
    f32 spAdv = ctx.text ? ctx.text->glyphAdvanceOnly(' ', style.family, style.size, style.weight) : style.size * 0.3f;

    auto drawLine = [&](Str slice, f32 lineW, f32 y) {
        if (y < clipTop || y > clipBot || slice.empty()) return;
        f32 lx = pos.x;
        if (style.align == TextAlign::Center) lx = clip.x + (clip.w - lineW) * 0.5f;
        else if (style.align == TextAlign::Right) lx = clip.right() - lineW;
        TextSpan sp{ slice, style.color, style.weight };
        emitStyledTextSpans(ctx, { &sp, 1 }, { lx, y }, style, clip, clipRad, layer);
    };

    size_t i = 0;
    f32 cy = pos.y;
    while (i < text.size()) {
        size_t lineStart = i;
        size_t lastSpace = std::string_view::npos;
        f32 lastSpaceW = 0.0f;
        f32 w = 0.0f;
        u32 prevCp = 0;
        while (i < text.size()) {
            size_t next = i;
            u32 cp = utf8Decode(text, next);
            if (cp == '\r') {
                i = next;
                continue;
            }
            if (cp == '\n') {
                drawLine(text.substr(lineStart, i - lineStart), w, cy);
                i = next; cy += lineH; lineStart = i; w = 0.0f; lastSpace = std::string_view::npos; lastSpaceW = 0.0f; prevCp = 0;
                continue;
            }
            if (isZeroWidthCodepoint(cp) || isCombiningMark(cp)) {
                i = next;
                continue;
            }
            f32 adv = (cp == '\t')
                ? spAdv * 4.0f
                : ((ctx.text ? ctx.text->glyphAdvanceOnly(cp, style.family, style.size, style.weight) : style.size * 0.55f) + style.tracking);
            if (ctx.text && prevCp != 0 && cp != '\t') {
                adv += ctx.text->kerningPair(prevCp, cp, style.family, style.size, style.weight);
            }
            if (w > 0.0f && w + adv > maxW) {
                bool wordBreak = (lastSpace != std::string_view::npos) && !isCjkWide(cp);
                size_t end = wordBreak ? lastSpace : i;
                f32 lw = wordBreak ? lastSpaceW : w;
                drawLine(text.substr(lineStart, end - lineStart), lw, cy);
                i = wordBreak ? lastSpace + 1 : end;
                while (wordBreak && i < text.size() && text[i] == ' ') ++i;
                cy += lineH; lineStart = i; w = 0.0f; lastSpace = std::string_view::npos; lastSpaceW = 0.0f; prevCp = 0;
                continue;
            }
            if (cp == ' ') {
                lastSpace = i;
                lastSpaceW = w;
            }
            w += adv;
            prevCp = cp;
            i = next;
        }
        if (lineStart < text.size()) {
            drawLine(text.substr(lineStart, text.size() - lineStart), w, cy);
        }
    }
}

}
