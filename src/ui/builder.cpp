#include "ui/internal.h"

namespace laque {

u32 Context::beginNode(Id id, const Style& style) {
    ContextImpl& c = *m_impl;
    Style st = style;
    u8 curLayer = c.layerStack.empty() ? 0 : static_cast<u8>(c.layerStack.back());
    if (st.layer < curLayer) st.layer = curLayer;
    u32 idx = c.tree.push(id, NodeKind::Box, st);
    c.layerStack.push_back(st.layer);
    if (idx != kInvalidIndex && (st.scrollX || st.scrollY) && id != kNoId) {
        WidgetState* ws = c.states.find(id);
        if (ws) {
            c.tree.get(idx).scrollX = ws->sx;
            c.tree.get(idx).scrollY = ws->sy;
        }
    }
    return idx;
}

void Context::endNode() {
    ContextImpl& c = *m_impl;
    c.tree.pop();
    if (c.layerStack.size() > 1) c.layerStack.pop_back();
}

u32 Context::addTextNode(Id id, Str text, const TextStyle& style, Span<const TextSpan> spans) {
    ContextImpl& c = *m_impl;
    Style st{};
    st.layer = c.layerStack.empty() ? 0 : static_cast<u8>(c.layerStack.back());
    if (style.wrap) {
        st.w = Size::grow();
        st.shrink = 1.0f;
    }
    u32 idx = c.tree.allocNode(id, NodeKind::Text, st);
    if (idx == kInvalidIndex) return idx;
    LayoutNode& n = c.tree.get(idx);
    n.textStyle = style;
    if (spans.count > 0) {
        TextSpan* dst = c.arena.allocArray<TextSpan>(spans.count);
        for (u32 i = 0; i < spans.count; ++i) {
            dst[i].text = c.arena.copyStr(spans[i].text);
            dst[i].color = spans[i].color;
            dst[i].weight = spans[i].weight;
        }
        n.spans = { dst, spans.count };
    } else {
        n.text = c.arena.copyStr(text);
    }
    return idx;
}

u32 Context::addIconNode(Id id, Icon icon, f32 size, Color color) {
    ContextImpl& c = *m_impl;
    Style st{};
    st.w = Size::px(size);
    st.h = Size::px(size);
    st.shrink = 0.0f;
    st.layer = c.layerStack.empty() ? 0 : static_cast<u8>(c.layerStack.back());
    u32 idx = c.tree.allocNode(id, NodeKind::Icon, st);
    if (idx == kInvalidIndex) return idx;
    LayoutNode& n = c.tree.get(idx);
    n.icon = icon;
    n.iconSize = size;
    n.iconColor = color;
    return idx;
}

u32 Context::addCustomNode(Id id, const Style& style, std::function<void(Context&, Rect, Rect, Vec4, u8)> drawFn) {
    u32 idx = beginNode(id, style);
    if (idx != kInvalidIndex && drawFn) {
        u32 dIdx = static_cast<u32>(m_impl->customDraws.size());
        m_impl->customDraws.push_back(std::move(drawFn));
        m_impl->tree.get(idx).customDrawIdx = dIdx;
    }
    return idx;
}

void Context::emitQuad(const QuadInst& q, u8 layer) {
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitRect(Rect r, Color bg, Radius rad, Border bdr, u8 layer) {
    QuadInst q{};
    q.x = r.x;
    q.y = r.y;
    q.w = r.w;
    q.h = r.h;
    q.clipW = m_impl->viewW;
    q.clipH = m_impl->viewH;
    q.radTL = rad.tl;
    q.radTR = rad.tr;
    q.radBR = rad.br;
    q.radBL = rad.bl;
    q.bdrT = bdr.t;
    q.bdrR = bdr.r;
    q.bdrB = bdr.b;
    q.bdrL = bdr.l;
    q.bg0 = bg.pack();
    q.bg1 = q.bg0;
    q.borderColor = bdr.color.pack();
    q.opacity = 1.0f;
    q.kind = QuadSolid;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitBorderRect(Rect r, Border bdr, Radius rad, u8 layer) {
    emitRect(r, Color::transparent(), rad, bdr, layer);
}

void Context::emitShadow(Rect r, Shadow shd, Radius rad, bool inset, u8 layer) {
    QuadInst q{};
    q.x = r.x;
    q.y = r.y;
    q.w = r.w;
    q.h = r.h;
    q.clipW = m_impl->viewW;
    q.clipH = m_impl->viewH;
    q.radTL = rad.tl;
    q.radTR = rad.tr;
    q.radBR = rad.br;
    q.radBL = rad.bl;
    q.shadowColor = shd.color.pack();
    q.shdOx = shd.ox;
    q.shdOy = shd.oy;
    q.shdBlur = shd.blur;
    q.shdSpread = shd.spread;
    q.opacity = 1.0f;
    q.kind = inset ? QuadInsetShadow : QuadShadow;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad, u8 layer) {
    emitStyledText(*m_impl, text, pos, style, clip, clipRad, layer);
}

void Context::emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad, u8 layer) {
    emitStyledTextSpans(*m_impl, spans, pos, style, clip, clipRad, layer);
}

void Context::emitIcon(Icon icon, Rect r, Color color, Rect clip, u8 layer) {
    emitIconGeometry(*m_impl, icon, r, color, clip, layer);
}

void Context::emitTri(const TriVert& a, const TriVert& b, const TriVert& c, u8 layer) {
    emitTriRaw(*m_impl, a, b, c, layer);
}

void Context::emitBlur(Rect r, f32 radius, u8 layer) {
    emitBlurRaw(*m_impl, r, radius, layer);
}

void Context::emitImage(TextureId tex, Rect r, Rect clip, Vec4 clipRad, Radius rad, ImageFit fit, Color tint, f32 emissive, u8 layer) {
    if (tex == kNoTexture || r.empty()) return;
    QuadInst q{};
    q.x = r.x;
    q.y = r.y;
    q.w = r.w;
    q.h = r.h;
    q.clipX = clip.x;
    q.clipY = clip.y;
    q.clipW = clip.w;
    q.clipH = clip.h;
    q.clipRadTL = clipRad.x;
    q.clipRadTR = clipRad.y;
    q.clipRadBR = clipRad.z;
    q.clipRadBL = clipRad.w;
    q.radTL = rad.tl;
    q.radTR = rad.tr;
    q.radBR = rad.br;
    q.radBL = rad.bl;
    q.bg0 = tint.pack();
    q.bg1 = q.bg0;
    q.opacity = 1.0f;
    q.kind = QuadImage;
    q.texId = tex;
    q.emissive = emissive;
    Vec2 ts = textureSize(tex);
    if (ts.x > 0.5f && ts.y > 0.5f && fit != ImageFit::Fill) {
        f32 boxAspect = r.w / r.h;
        f32 texAspect = ts.x / ts.y;
        if (fit == ImageFit::Cover) {
            if (texAspect > boxAspect) {
                f32 frac = boxAspect / texAspect;
                q.u0 = (1.0f - frac) * 0.5f;
                q.u1 = 1.0f - q.u0;
            } else {
                f32 frac = texAspect / boxAspect;
                q.v0 = (1.0f - frac) * 0.5f;
                q.v1 = 1.0f - q.v0;
            }
        } else if (fit == ImageFit::Contain) {
            if (texAspect > boxAspect) {
                f32 nh = r.w / texAspect;
                q.y += (r.h - nh) * 0.5f;
                q.h = nh;
            } else {
                f32 nw = r.h * texAspect;
                q.x += (r.w - nw) * 0.5f;
                q.w = nw;
            }
        }
    }
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitShader(ShaderId shader, Rect r, Rect clip, Vec4 clipRad, Radius rad, const ShaderParams& params, f32 opacity, f32 emissive, u8 layer, TextureId tex) {
    if (shader == kNoShader || r.empty()) return;
    ShaderCall call{};
    call.shader = shader;
    call.texId = tex;
    call.rect = r;
    call.clip = clip;
    call.clipRad = clipRad;
    call.radius = rad.vec4();
    call.opacity = opacity;
    call.emissive = emissive;
    call.params = params;
    emitShaderRaw(*m_impl, call, layer);
}

Response Context::box(Id id, const Style& style, const Fn& children) {
    beginNode(id, style);
    if (children) children();
    endNode();
    return queryResponse(id);
}

Response Context::box(Str key, const Style& style, const Fn& children) {
    return box(makeId(key), style, children);
}

Response Context::box(const Style& style, const Fn& children) {
    return box(kNoId, style, children);
}

Response Context::row(Id id, const Style& style, const Fn& children) {
    Style s = style;
    s.dir = Dir::Row;
    return box(id, s, children);
}

Response Context::row(Str key, const Style& style, const Fn& children) {
    return row(makeId(key), style, children);
}

Response Context::row(const Style& style, const Fn& children) {
    return row(kNoId, style, children);
}

Response Context::col(Id id, const Style& style, const Fn& children) {
    Style s = style;
    s.dir = Dir::Col;
    return box(id, s, children);
}

Response Context::col(Str key, const Style& style, const Fn& children) {
    return col(makeId(key), style, children);
}

Response Context::col(const Style& style, const Fn& children) {
    return col(kNoId, style, children);
}

Response Context::scroll(Id id, const Style& style, const Fn& children) {
    Style s = style;
    s.scrollY = true;
    s.clip = true;
    return box(id, s, children);
}

Response Context::scroll(Str key, const Style& style, const Fn& children) {
    return scroll(makeId(key), style, children);
}

Response Context::canvas(Id id, const Style& style, CanvasFn drawFn) {
    addCustomNode(id, style, std::move(drawFn));
    endNode();
    return queryResponse(id);
}

Response Context::canvas(Str key, const Style& style, CanvasFn drawFn) {
    return canvas(makeId(key), style, std::move(drawFn));
}

Response Context::canvas(const Style& style, CanvasFn drawFn) {
    return canvas(kNoId, style, std::move(drawFn));
}

void Context::virtualList(Id id, i32 count, f32 itemH, const Style& style, const std::function<void(i32)>& rowFn) {
    if (count <= 0 || itemH <= 1.0f || !rowFn) {
        scroll(id, style, {});
        return;
    }
    ScrollState ss = scrollState(id);
    f32 viewH = ss.viewH > 1.0f ? ss.viewH : m_impl->viewH;
    f32 gap = style.gap;
    f32 stride = itemH + gap;
    i32 first = static_cast<i32>(ss.y / stride) - 2;
    if (first < 0) first = 0;
    i32 visCount = static_cast<i32>(viewH / stride) + 5;
    i32 last = first + visCount;
    if (last > count) last = count;

    f32 topPad = static_cast<f32>(first) * stride;
    f32 botPad = static_cast<f32>(count - last) * stride;
    if (last == count && botPad > 0.0f) botPad = 0.0f;

    Style s = style;
    s.dir = Dir::Col;
    s.scrollY = true;
    s.clip = true;
    scroll(id, s, [&] {
        if (topPad > 0.5f) {
            box(Style{}.wPct(1.0f).height(topPad).fixed());
        }
        pushId(id);
        for (i32 i = first; i < last; ++i) {
            pushId(i);
            rowFn(i);
            popId();
        }
        popId();
        if (botPad > 0.5f) {
            box(Style{}.wPct(1.0f).height(botPad).fixed());
        }
    });
}

void Context::virtualList(Str key, i32 count, f32 itemH, const Style& style, const std::function<void(i32)>& rowFn) {
    virtualList(makeId(key), count, itemH, style, rowFn);
}

void Context::overlay(u8 layer, Color backdrop, const Fn& children, bool* dismiss) {
    Id id = autoId();
    Style s{};
    s.pos = Position::Absolute;
    s.x = 0.0f;
    s.y = 0.0f;
    s.w = Size::px(m_impl->viewW);
    s.h = Size::px(m_impl->viewH);
    s.layer = layer;
    s.bg = backdrop;
    s.justify = Justify::Start;
    s.align = Align::Center;
    s.interactive = true;
    Response r = box(id, s, children);
    if (dismiss && r.clicked) *dismiss = true;
}

void Context::spacer(f32 weight) {
    Style s{};
    s.w = Size::grow(weight);
    s.h = Size::grow(weight);
    box(kNoId, s);
}

void Context::divider(bool vertical, f32 thickness, Color color) {
    Color c = color.visible() ? color : m_impl->theme.border;
    Style s{};
    if (vertical) {
        s.w = Size::px(thickness);
        s.h = Size::grow();
    } else {
        s.w = Size::grow();
        s.h = Size::px(thickness);
    }
    s.shrink = 0.0f;
    s.bg = c;
    box(kNoId, s);
}

void Context::text(Str value, const TextStyle& style) {
    TextStyle ts = style;
    if (!ts.color.visible()) ts.color = m_impl->theme.text;
    addTextNode(kNoId, value, ts);
}

void Context::richText(Span<const TextSpan> spans, const TextStyle& style) {
    addTextNode(kNoId, {}, style, spans);
}

void Context::icon(Icon glyph, f32 size, Color color) {
    Color c = color.visible() ? color : m_impl->theme.muted;
    addIconNode(kNoId, glyph, size, c);
}

Response Context::image(Id id, TextureId tex, const Style& style, ImageFit fit, Color tint) {
    Style s = style;
    s.imageTex = tex;
    s.imageFit = fit;
    s.imageTint = tint;
    return box(id, s);
}

Response Context::image(Str key, TextureId tex, const Style& style, ImageFit fit, Color tint) {
    return image(makeId(key), tex, style, fit, tint);
}

Response Context::image(TextureId tex, const Style& style, ImageFit fit, Color tint) {
    return image(kNoId, tex, style, fit, tint);
}

Response Context::shaderSurface(Id id, ShaderId shader, const Style& style, const ShaderParams& params, TextureId tex) {
    Style s = style;
    Radius rad = s.radius;
    f32 op = s.opacity;
    f32 em = s.emissive;
    return canvas(id, s, [shader, tex, rad, params, op, em](Context& ui, Rect r, Rect clip, Vec4 clipRad, u8 layer) {
        ui.emitShader(shader, r, clip, clipRad, rad, params, op, em, layer, tex);
    });
}

Response Context::shaderSurface(Str key, ShaderId shader, const Style& style, const ShaderParams& params, TextureId tex) {
    return shaderSurface(makeId(key), shader, style, params, tex);
}

Response Context::shaderSurface(ShaderId shader, const Style& style, const ShaderParams& params, TextureId tex) {
    return shaderSurface(kNoId, shader, style, params, tex);
}

}
