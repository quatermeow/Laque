#include "ui/internal.h"
#include "core/str.h"
#include "layout/common.h"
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
    q.cornerSmooth = st.cornerSmooth;
    return q;
}

f32 blurFracForRadius(f32 radius) {
    f32 r = radius < 2.0f ? 2.0f : radius;
    f32 lvl = clampf(std::log2(r) - 1.5f, 0.0f, 4.0f);
    return lvl - std::floor(lvl);
}

}

void ContextImpl::emitTree(u32 idx, Rect clip, Vec4 clipRad, f32 parentOpacity, Rect stickyView, Rect parentFlowRect, bool inScroll, Id scrollParentId) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    if (n.style.display == Display::None) return;
    if (inScroll && n.style.pos == Position::Sticky) {
        f32 dx = 0.0f, dy = 0.0f;
        if (n.style.hasStickyTop) {
            f32 lim = parentFlowRect.bottom() - n.rectH;
            f32 target = clampf(stickyView.y + n.style.stickyTop, n.rectY, lim > n.rectY ? lim : n.rectY);
            dy = target - n.rectY;
        } else if (n.style.hasStickyBottom) {
            f32 lim = parentFlowRect.y;
            f32 target = clampf(stickyView.bottom() - n.style.stickyBottom - n.rectH, lim < n.rectY ? lim : n.rectY, n.rectY);
            dy = target - n.rectY;
        }
        if (n.style.hasStickyLeft) {
            f32 lim = parentFlowRect.right() - n.rectW;
            f32 target = clampf(stickyView.x + n.style.stickyLeft, n.rectX, lim > n.rectX ? lim : n.rectX);
            dx = target - n.rectX;
        } else if (n.style.hasStickyRight) {
            f32 lim = parentFlowRect.x;
            f32 target = clampf(stickyView.right() - n.style.stickyRight - n.rectW, lim < n.rectX ? lim : n.rectX, n.rectX);
            dx = target - n.rectX;
        }
        if (dx != 0.0f) shiftSubtreeX(tree, idx, dx);
        if (dy != 0.0f) shiftSubtreeY(tree, idx, dy);
        if ((dx != 0.0f || dy != 0.0f) && n.id != kNoId) {
            Rect moved{ n.rectX, n.rectY, n.rectW, n.rectH };
            if (WidgetState* sws = states.find(n.id)) sws->rect = moved;
            for (DebugNodeInfo& di : debugNodes) {
                if (di.id == n.id) { di.rect = moved; break; }
            }
        }
    }
    Rect r = { n.rectX, n.rectY, n.rectW, n.rectH };
    if (n.id != kNoId) {
        if (WidgetState* sws = states.find(n.id)) sws->scrollParent = scrollParentId;
    }
    f32 op = parentOpacity * n.style.opacity;
    u8 layer = n.layer;

    bool isHidden = (n.style.visibility == Visibility::Hidden);
    if (!isHidden && n.style.pointer != PointerEvents::None && n.id != kNoId && (n.style.interactive || n.style.caption || n.style.scrollX || n.style.scrollY)) {
        if (!intersectRect(r, clip).empty()) {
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
    }

    if (op <= 0.002f || isHidden) return;

    if (n.kind == NodeKind::Icon) {
        if (intersectRect(r, clip).empty()) return;
        emitIconGeometry(*this, n.icon, r, n.iconColor.mulAlpha(op), clip, clipRad, layer);
        return;
    }

    if (n.kind == NodeKind::Text) {
        if (intersectRect(r, clip).empty()) return;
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

    bool useGroupLayer = (n.style.groupLayer && n.style.opacity < 0.999f) || n.style.blend != BlendMode::Normal;
    f32 drawOp = useGroupLayer ? 1.0f : op;
    if (useGroupLayer) emitPushLayerRaw(*this, op, layer, static_cast<u8>(n.style.blend));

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

        if (n.style.outlineWidth > 0.001f && n.style.outlineColor.visible()) {
            f32 expand = n.style.outlineOffset + n.style.outlineWidth;
            Rect oRect{ r.x - expand, r.y - expand, r.w + expand * 2.0f, r.h + expand * 2.0f };
            Style ost = n.style;
            ost.radius = Radius::trbl(
                n.style.radius.tl > 0.0f ? n.style.radius.tl + expand : 0.0f,
                n.style.radius.tr > 0.0f ? n.style.radius.tr + expand : 0.0f,
                n.style.radius.br > 0.0f ? n.style.radius.br + expand : 0.0f,
                n.style.radius.bl > 0.0f ? n.style.radius.bl + expand : 0.0f);
            QuadInst oq = makeBaseQuad(oRect, clip, clipRad, ost, drawOp, dpi);
            oq.kind = QuadSolid;
            oq.bg0 = 0u; oq.bg1 = 0u;
            oq.bdrT = oq.bdrR = oq.bdrB = oq.bdrL = n.style.outlineWidth;
            oq.borderColor = n.style.outlineColor.pack();
            oq.emissive = 0.0f;
            emitQuadRaw(*this, oq, layer);
        }
    }

    Rect childClip = clip;
    Vec4 childClipRad = clipRad;
    bool clipsChildren = n.style.clip || n.style.scrollX || n.style.scrollY;
    if (clipsChildren) {
        childClip = intersectRect(clip, r);
        if (n.style.radius.any()) childClipRad = n.style.radius.vec4();
        else childClipRad = {};
        if (childClip.empty()) {
            if (useGroupLayer) emitPopLayerRaw(*this, layer);
            return;
        }
    }

    if (n.customDrawIdx != kInvalidIndex && n.customDrawIdx < customDraws.size() && owner) {
        clipStack.push_back({ childClip, childClipRad });
        customDraws[n.customDrawIdx](*owner, r, childClip, childClipRad, layer);
        clipStack.pop_back();
    }

    bool isScroll = n.style.scrollX || n.style.scrollY;
    Rect nextSticky = isScroll ? r : stickyView;
    bool nextInScroll = inScroll || isScroll;
    Id nextScrollParent = (isScroll && n.id != kNoId) ? n.id : scrollParentId;
    bool hasStickyChild = false;
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        if (tree.get(c).style.pos == Position::Sticky) { hasStickyChild = true; continue; }
        emitTree(c, childClip, childClipRad, useGroupLayer ? 1.0f : op, nextSticky, r, nextInScroll, nextScrollParent);
    }
    if (hasStickyChild) {
        for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
            if (tree.get(c).style.pos == Position::Sticky) {
                emitTree(c, childClip, childClipRad, useGroupLayer ? 1.0f : op, nextSticky, r, nextInScroll, nextScrollParent);
            }
        }
    }

    bool hasVBar = n.style.scrollY && n.contentH > r.h + 1.0f && r.h > 24.0f;
    bool hasHBar = n.style.scrollX && n.contentW > r.w + 1.0f && r.w > 24.0f;
    WidgetState* barWs = (hasVBar || hasHBar) && n.id != kNoId ? states.find(n.id) : nullptr;
    auto drawBar = [&](Rect tr, f32 hot) {
        Style tst{}; tst.radius = Radius::pill();
        QuadInst sq = makeBaseQuad(tr, childClip, Vec4{}, tst, drawOp, dpi);
        u8 alpha = static_cast<u8>(lerpf(42.0f, 118.0f, hot));
        sq.bg0 = (theme.dark ? Color::rgba(255, 255, 255, alpha) : Color::rgba(15, 23, 42, alpha)).pack();
        emitQuadRaw(*this, sq, layer);
    };
    if (hasVBar) {
        f32 hot = barWs ? barWs->barAnimV : 0.0f;
        f32 trackH = r.h - 8.0f - (hasHBar ? 8.0f : 0.0f);
        if (trackH > 12.0f) {
            f32 thick = lerpf(4.0f, 7.0f, hot);
            f32 thumbH = clampf((r.h / n.contentH) * trackH, 24.0f, trackH);
            f32 maxS = n.contentH - r.h;
            f32 thumbY = r.y + 4.0f + (maxS > 0.0f ? n.scrollY / maxS : 0.0f) * (trackH - thumbH);
            drawBar({ r.right() - thick - 3.0f, thumbY, thick, thumbH }, hot);
        }
    }
    if (hasHBar) {
        f32 hot = barWs ? barWs->barAnimH : 0.0f;
        f32 trackW = r.w - 8.0f - (hasVBar ? 8.0f : 0.0f);
        if (trackW > 12.0f) {
            f32 thick = lerpf(4.0f, 7.0f, hot);
            f32 thumbW = clampf((r.w / n.contentW) * trackW, 24.0f, trackW);
            f32 maxS = n.contentW - r.w;
            f32 thumbX = r.x + 4.0f + (maxS > 0.0f ? n.scrollX / maxS : 0.0f) * (trackW - thumbW);
            drawBar({ thumbX, r.bottom() - thick - 3.0f, thumbW, thick }, hot);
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
