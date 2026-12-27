#include "ui/internal.h"
#include "core/str.h"
#include <cmath>

namespace laque {

void emitQuadRaw(ContextImpl& ctx, const QuadInst& q, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& b = ctx.buckets[layer];
    u32 offset = static_cast<u32>(b.quads.size());
    b.quads.push_back(q);
    if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Quads && b.cmds.back().layer == layer) {
        ++b.cmds.back().count;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Quads;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 1;
        b.cmds.push_back(cmd);
    }
}

void emitGlyphRaw(ContextImpl& ctx, const GlyphInst& g, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& b = ctx.buckets[layer];
    u32 offset = static_cast<u32>(b.glyphs.size());
    b.glyphs.push_back(g);
    if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Glyphs && b.cmds.back().layer == layer) {
        ++b.cmds.back().count;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Glyphs;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 1;
        b.cmds.push_back(cmd);
    }
}

void emitTriRaw(ContextImpl& ctx, const TriVert& a, const TriVert& b, const TriVert& c, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    u32 offset = static_cast<u32>(bk.tris.size());
    bk.tris.push_back(a);
    bk.tris.push_back(b);
    bk.tris.push_back(c);
    if (!bk.cmds.empty() && bk.cmds.back().kind == CmdKind::Tris && bk.cmds.back().layer == layer) {
        bk.cmds.back().count += 3;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Tris;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 3;
        bk.cmds.push_back(cmd);
    }
}

void emitBlurRaw(ContextImpl& ctx, Rect r, f32 radius, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    DrawCmd cmd{};
    cmd.kind = CmdKind::Blur;
    cmd.layer = layer;
    cmd.blurRadius = radius;
    cmd.blurRect = r;
    bk.cmds.push_back(cmd);
    ++ctx.blurPasses;
}

void emitShaderRaw(ContextImpl& ctx, const ShaderCall& call, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    u32 offset = static_cast<u32>(bk.shaderCalls.size());
    bk.shaderCalls.push_back(call);
    DrawCmd cmd{};
    cmd.kind = CmdKind::Shader;
    cmd.layer = layer;
    cmd.offset = offset;
    cmd.count = 1;
    bk.cmds.push_back(cmd);
}

void emitStyledTextSpans(ContextImpl& ctx, Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (!ctx.text || spans.count == 0) return;
    f32 asc = ctx.text->ascent(style);
    f32 lineH = ctx.text->lineHeight(style);
    f32 cx = std::floor(pos.x + 0.5f);
    f32 cy = std::floor(pos.y + 0.5f);
    f32 startX = cx;
    f32 boost = ctx.theme.dark ? 1.02f : 0.88f;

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

    for (u32 si = 0; si < spans.count; ++si) {
        const TextSpan& sp = spans[si];
        u32 col = sp.color.pack();
        Weight wt = sp.weight != Weight::Regular ? sp.weight : style.weight;
        f32 segStart = cx;
        size_t i = 0;
        while (i < sp.text.size()) {
            u32 cp = utf8Decode(sp.text, i);
            if (cp == '\r') continue;
            if (cp == '\n') {
                flushDeco(segStart, cx, cy, col);
                cx = startX; segStart = startX; cy += lineH;
                continue;
            }
            if (cp == '\t') {
                cx += ctx.text->glyphAdvance(' ', style.family, style.size, wt) * 4.0f;
                continue;
            }
            GlyphInfo g = ctx.text->glyphStyled(cp, style.family, style.size, wt, style.italic);
            if (g.valid && g.w > 0.0f && g.h > 0.0f) {
                GlyphInst gi{};
                gi.x = std::floor(cx + g.bearingX + 0.5f);
                gi.y = std::floor(cy + asc - g.bearingY + 0.5f);
                gi.w = g.w; gi.h = g.h;
                gi.u0 = g.u0; gi.v0 = g.v0; gi.u1 = g.u1; gi.v1 = g.v1;
                gi.clipX = clip.x; gi.clipY = clip.y; gi.clipW = clip.w; gi.clipH = clip.h;
                gi.clipRadTL = clipRad.x; gi.clipRadTR = clipRad.y; gi.clipRadBR = clipRad.z; gi.clipRadBL = clipRad.w;
                gi.color = col; gi.gammaBoost = boost; gi.emissive = style.emissive;
                emitGlyphRaw(ctx, gi, layer);
            }
            cx += g.advance + style.tracking;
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
                f32 ellW = ctx.text->measure("...", style, 0.0f).width;
                size_t p = 0;
                f32 w = 0.0f;
                size_t cut = 0;
                while (p < text.size()) {
                    size_t next = p;
                    u32 cp = utf8Decode(text, next);
                    f32 adv = ctx.text->glyphAdvance(cp, style.family, style.size, style.weight) + style.tracking;
                    if (w + adv + ellW > avail) break;
                    w += adv;
                    cut = next;
                    p = next;
                }
                std::string tmp(text.substr(0, cut));
                tmp.append("...");
                TextSpan sp{ tmp, style.color, style.weight };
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
    size_t i = 0;
    f32 cy = pos.y;
    while (i < text.size()) {
        size_t lineStart = i;
        size_t lastSpace = std::string_view::npos;
        f32 w = 0.0f;
        while (i < text.size()) {
            size_t next = i;
            u32 cp = utf8Decode(text, next);
            if (cp == '\n') {
                TextSpan sp{ text.substr(lineStart, i - lineStart), style.color, style.weight };
                emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
                i = next;
                cy += lineH;
                lineStart = i;
                w = 0.0f;
                lastSpace = std::string_view::npos;
                continue;
            }
            if (cp == ' ') lastSpace = i;
            f32 adv = ctx.text ? ctx.text->glyphAdvance(cp, style.family, style.size, style.weight) : style.size * 0.55f;
            if (w > 0.0f && w + adv > maxW) {
                size_t end = lastSpace != std::string_view::npos ? lastSpace : i;
                TextSpan sp{ text.substr(lineStart, end - lineStart), style.color, style.weight };
                emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
                i = (lastSpace != std::string_view::npos) ? lastSpace + 1 : end;
                cy += lineH;
                lineStart = i;
                w = 0.0f;
                lastSpace = std::string_view::npos;
                continue;
            }
            w += adv + style.tracking;
            i = next;
        }
        if (lineStart < text.size()) {
            TextSpan sp{ text.substr(lineStart, text.size() - lineStart), style.color, style.weight };
            emitStyledTextSpans(ctx, { &sp, 1 }, { pos.x, cy }, style, clip, clipRad, layer);
        }
    }
}

namespace {

QuadInst makeBaseQuad(Rect r, Rect clip, Vec4 clipRad, const Style& st, f32 opacity, f32 dpi) {
    f32 s = dpi > 0.25f ? dpi : 1.0f;
    f32 x0 = std::floor(r.x * s + 0.5f) / s;
    f32 y0 = std::floor(r.y * s + 0.5f) / s;
    f32 x1 = std::floor((r.x + r.w) * s + 0.5f) / s;
    f32 y1 = std::floor((r.y + r.h) * s + 0.5f) / s;
    QuadInst q{};
    q.x = x0; q.y = y0; q.w = x1 > x0 ? x1 - x0 : r.w; q.h = y1 > y0 ? y1 - y0 : r.h;
    q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
    q.clipRadTL = clipRad.x; q.clipRadTR = clipRad.y; q.clipRadBR = clipRad.z; q.clipRadBL = clipRad.w;
    q.radTL = st.radius.tl; q.radTR = st.radius.tr; q.radBR = st.radius.br; q.radBL = st.radius.bl;
    q.opacity = opacity; q.rotRad = st.rotDeg * 0.0174532925f;
    q.scaleX = st.scaleX; q.scaleY = st.scaleY; q.emissive = st.emissive;
    q.blurSat = st.blurSat; q.blurGrain = st.blurGrain;
    q.blurBright = st.blurBright; q.blurContrast = st.blurContrast;
    q.blurVibrancy = st.blurVibrancy; q.blurTintMix = st.blurTintMix;
    return q;
}

f32 blurFracForRadius(f32 radius) {
    f32 r = radius < 2.0f ? 2.0f : radius;
    f32 lvl = clampf(std::log2(r) - 1.5f, 0.0f, 4.0f);
    return lvl - std::floor(lvl);
}

}

void ContextImpl::emitTree(u32 idx, Rect clip, Vec4 clipRad, f32 parentOpacity) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    Rect r = { n.rectX, n.rectY, n.rectW, n.rectH };
    f32 op = parentOpacity * n.style.opacity;
    u8 layer = n.layer;

    if (n.id != kNoId && (n.style.interactive || n.style.caption || n.style.scrollX || n.style.scrollY)) {
        HitEntry h{};
        h.id = n.id;
        h.rect = r;
        h.clip = clip;
        h.clipRad = clipRad;
        h.layer = layer;
        h.interactive = n.style.interactive;
        h.focusable = n.style.focusable;
        h.caption = n.style.caption;
        h.scrollX = n.style.scrollX;
        h.scrollY = n.style.scrollY;
        h.cursor = n.style.cursor;
        hits.push_back(h);
    }

    if (op <= 0.002f) return;

    if (n.kind == NodeKind::Icon) {
        emitIconGeometry(*this, n.icon, r, n.iconColor.mulAlpha(op), clip, clipRad, layer);
        return;
    }

    if (n.kind == NodeKind::Text) {
        Vec2 tp = { r.x, r.y };
        if (n.textStyle.align == TextAlign::Center) {
            tp.x = r.x + (r.w - n.fitW) * 0.5f;
        } else if (n.textStyle.align == TextAlign::Right) {
            tp.x = r.right() - n.fitW;
        }
        TextStyle ts = n.textStyle;
        ts.color = ts.color.mulAlpha(op);
        Rect textClip = ts.wrap ? intersectRect(clip, r) : clip;
        if (n.spans.count > 0) {
            emitStyledTextSpans(*this, n.spans, tp, ts, textClip, clipRad, layer);
        } else {
            emitStyledText(*this, n.text, tp, ts, textClip, clipRad, layer);
        }
        return;
    }

    bool useGroupLayer = n.style.groupLayer && n.style.opacity < 0.999f;
    f32 drawOp = useGroupLayer ? 1.0f : op;
    if (useGroupLayer) emitPushLayerRaw(*this, op, layer);

    bool visible = !intersectRect(r, clip).empty() || n.style.shadow.visible();
    if (visible && !r.empty()) {
        if (n.style.shadow.visible()) {
            QuadInst sq = makeBaseQuad(r, clip, clipRad, n.style, drawOp, dpi);
            sq.kind = QuadShadow;
            sq.shadowColor = n.style.shadow.color.pack();
            sq.shdOx = n.style.shadow.ox;
            sq.shdOy = n.style.shadow.oy;
            sq.shdBlur = n.style.shadow.blur;
            sq.shdSpread = n.style.shadow.spread;
            sq.emissive = n.style.emissive;
            emitQuadRaw(*this, sq, layer);
        }

        if (n.style.blur > 0.5f) {
            if (!blurBuiltForLayer[layer] || n.style.blurPerElement) {
                emitBlurRaw(*this, r, n.style.blur, layer);
                blurBuiltForLayer[layer] = true;
            }
            QuadInst bq = makeBaseQuad(r, clip, clipRad, n.style, drawOp, dpi);
            bq.kind = QuadBackdrop;
            bq.bg0 = n.style.bg.pack();
            bq.shdBlur = n.style.blur;
            bq.shdSpread = blurFracForRadius(n.style.blur);
            bq.emissive = 0.0f;
            bq.u0 = r.x / viewW;
            bq.v0 = r.y / viewH;
            bq.u1 = r.right() / viewW;
            bq.v1 = r.bottom() / viewH;
            emitQuadRaw(*this, bq, layer);
        }

        bool hasImg = n.style.imageTex != kNoTexture;
        bool hasBg = n.style.bg.visible() && n.style.blur <= 0.5f;
        bool hasGrad = n.style.grad.kind != GradKind::None;
        bool hasBdr = n.style.border.any();
        if (hasImg) {
            QuadInst iq = makeBaseQuad(r, clip, clipRad, n.style, drawOp, dpi);
            iq.kind = QuadImage;
            iq.texId = n.style.imageTex;
            iq.bg0 = n.style.imageTint.pack();
            iq.bg1 = iq.bg0;
            if (renderer && n.style.imageFit != ImageFit::Fill) {
                Vec2 ts = renderer->textureSize(n.style.imageTex);
                if (ts.x > 0.5f && ts.y > 0.5f) {
                    f32 ba = r.w / r.h;
                    f32 ta = ts.x / ts.y;
                    if (n.style.imageFit == ImageFit::Cover) {
                        if (ta > ba) {
                            f32 f = ba / ta;
                            iq.u0 = (1.0f - f) * 0.5f;
                            iq.u1 = 1.0f - iq.u0;
                        } else {
                            f32 f = ta / ba;
                            iq.v0 = (1.0f - f) * 0.5f;
                            iq.v1 = 1.0f - iq.v0;
                        }
                    } else {
                        if (ta > ba) {
                            f32 nh = r.w / ta;
                            iq.y += (r.h - nh) * 0.5f;
                            iq.h = nh;
                        } else {
                            f32 nw = r.h * ta;
                            iq.x += (r.w - nw) * 0.5f;
                            iq.w = nw;
                        }
                    }
                }
            }
            if (hasBdr && !hasGrad && !hasBg) {
                iq.bdrT = n.style.border.t;
                iq.bdrR = n.style.border.r;
                iq.bdrB = n.style.border.b;
                iq.bdrL = n.style.border.l;
                iq.borderColor = n.style.border.color.pack();
            }
            emitQuadRaw(*this, iq, layer);
        }
        if (hasBg || hasGrad || (hasBdr && (!hasImg || hasGrad || hasBg))) {
            QuadInst q = makeBaseQuad(r, clip, clipRad, n.style, drawOp, dpi);
            q.kind = QuadSolid;
            if (hasGrad) {
                q.bg0 = n.style.grad.from.pack();
                q.bg1 = n.style.grad.to.pack();
                f32 radAngle = n.style.grad.angleDeg * 0.0174532925f;
                q.gradX = std::cos(radAngle);
                q.gradY = std::sin(radAngle);
                q.gradMode = n.style.grad.kind == GradKind::Linear ? 1.0f : 2.0f;
            } else if (hasBg) {
                q.bg0 = n.style.bg.pack();
                q.bg1 = q.bg0;
            } else {
                q.bg0 = 0u;
                q.bg1 = 0u;
            }
            if (hasBdr) {
                q.bdrT = n.style.border.t;
                q.bdrR = n.style.border.r;
                q.bdrB = n.style.border.b;
                q.bdrL = n.style.border.l;
                q.borderColor = n.style.border.color.pack();
            }
            emitQuadRaw(*this, q, layer);
        }

        if (n.style.insetShadow.visible()) {
            QuadInst iq = makeBaseQuad(r, clip, clipRad, n.style, drawOp, dpi);
            iq.kind = QuadInsetShadow;
            iq.shadowColor = n.style.insetShadow.color.pack();
            iq.shdOx = n.style.insetShadow.ox;
            iq.shdOy = n.style.insetShadow.oy;
            iq.shdBlur = n.style.insetShadow.blur;
            iq.shdSpread = n.style.insetShadow.spread;
            iq.emissive = 0.0f;
            emitQuadRaw(*this, iq, layer);
        }
    }

    Rect childClip = clip;
    Vec4 childClipRad = clipRad;
    if (n.style.clip || n.style.scrollX || n.style.scrollY) {
        childClip = intersectRect(clip, r);
        if (n.style.radius.any()) childClipRad = n.style.radius.vec4();
        else childClipRad = {};
    }

    if (n.customDrawIdx != kInvalidIndex && n.customDrawIdx < customDraws.size() && owner) {
        clipStack.push_back({ childClip, childClipRad });
        customDraws[n.customDrawIdx](*owner, r, childClip, childClipRad, layer);
        clipStack.pop_back();
    }

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        emitTree(c, childClip, childClipRad, useGroupLayer ? 1.0f : op);
    }

    bool hasVBar = n.style.scrollY && n.contentH > r.h + 1.0f && r.h > 24.0f;
    bool hasHBar = n.style.scrollX && n.contentW > r.w + 1.0f && r.w > 24.0f;
    u32 barCol = (theme.dark ? Color::rgba(255, 255, 255, 42) : Color::rgba(15, 23, 42, 42)).pack();
    auto drawBar = [&](Rect tr) {
        Style tst{}; tst.radius = Radius::pill();
        QuadInst sq = makeBaseQuad(tr, childClip, Vec4{}, tst, drawOp, dpi);
        sq.bg0 = barCol; emitQuadRaw(*this, sq, layer);
    };
    if (hasVBar) {
        f32 trackH = r.h - 8.0f - (hasHBar ? 8.0f : 0.0f);
        if (trackH > 12.0f) {
            f32 thumbH = clampf((r.h / n.contentH) * trackH, 24.0f, trackH);
            f32 maxS = n.contentH - r.h;
            f32 thumbY = r.y + 4.0f + (maxS > 0.0f ? n.scrollY / maxS : 0.0f) * (trackH - thumbH);
            drawBar({ r.right() - 7.0f, thumbY, 4.0f, thumbH });
        }
    }
    if (hasHBar) {
        f32 trackW = r.w - 8.0f - (hasVBar ? 8.0f : 0.0f);
        if (trackW > 12.0f) {
            f32 thumbW = clampf((r.w / n.contentW) * trackW, 24.0f, trackW);
            f32 maxS = n.contentW - r.w;
            f32 thumbX = r.x + 4.0f + (maxS > 0.0f ? n.scrollX / maxS : 0.0f) * (trackW - thumbW);
            drawBar({ thumbX, r.bottom() - 7.0f, thumbW, 4.0f });
        }
    }
    if (useGroupLayer) emitPopLayerRaw(*this, layer);
}

void ContextImpl::flushBuckets() {
    for (u8 l = 0; l < kMaxLayers; ++l) {
        LayerBuckets& bk = buckets[l];
        if (bk.cmds.empty()) continue;
        u32 qBase = static_cast<u32>(outQuads.size());
        u32 gBase = static_cast<u32>(outGlyphs.size());
        u32 tBase = static_cast<u32>(outTris.size());
        u32 sBase = static_cast<u32>(outShaderCalls.size());

        outQuads.insert(outQuads.end(), bk.quads.begin(), bk.quads.end());
        outGlyphs.insert(outGlyphs.end(), bk.glyphs.begin(), bk.glyphs.end());
        outTris.insert(outTris.end(), bk.tris.begin(), bk.tris.end());
        outShaderCalls.insert(outShaderCalls.end(), bk.shaderCalls.begin(), bk.shaderCalls.end());

        for (DrawCmd cmd : bk.cmds) {
            if (cmd.kind == CmdKind::Quads) cmd.offset += qBase;
            else if (cmd.kind == CmdKind::Glyphs) cmd.offset += gBase;
            else if (cmd.kind == CmdKind::Tris) cmd.offset += tBase;
            else if (cmd.kind == CmdKind::Shader) cmd.offset += sBase;
            outCmds.push_back(cmd);
        }
    }
}

}
