#include "ui/internal.h"
#include <cstdarg>
#include <cstdio>

namespace laque {

u32 Context::beginNode(Id id, const Style& style) {
    ContextImpl& c = *m_impl;
    u32 idx = c.tree.push(id, NodeKind::Box, style);
    if (idx == kInvalidIndex) return idx;
    LayoutNode& n = c.tree.get(idx);
    Style& st = n.style;
    if (!c.opacityStack.empty()) st.opacity *= c.opacityStack.back();
    if (!c.disabledStack.empty() && c.disabledStack.back()) {
        st.interactive = false;
        st.focusable = false;
        st.opacity *= 0.5f;
    }
    u8 curLayer = c.layerStack.empty() ? 0 : static_cast<u8>(c.layerStack.back());
    if (st.layer < curLayer) st.layer = curLayer;
    if (n.layer < st.layer) n.layer = st.layer;
    c.layerStack.push_back(st.layer);
    if ((st.scrollX || st.scrollY) && id != kNoId) {
        WidgetState* ws = c.states.find(id);
        if (ws) {
            n.scrollX = ws->sx;
            n.scrollY = ws->sy;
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
    u32 idx = beginNode(id, style);
    if (idx != kInvalidIndex) m_impl->tree.get(idx).style.dir = Dir::Row;
    if (children) children();
    endNode();
    return queryResponse(id);
}

Response Context::row(Str key, const Style& style, const Fn& children) {
    return row(makeId(key), style, children);
}

Response Context::row(const Style& style, const Fn& children) {
    return row(kNoId, style, children);
}

Response Context::col(Id id, const Style& style, const Fn& children) {
    u32 idx = beginNode(id, style);
    if (idx != kInvalidIndex) m_impl->tree.get(idx).style.dir = Dir::Col;
    if (children) children();
    endNode();
    return queryResponse(id);
}

Response Context::col(Str key, const Style& style, const Fn& children) {
    return col(makeId(key), style, children);
}

Response Context::col(const Style& style, const Fn& children) {
    return col(kNoId, style, children);
}

Response Context::gridBox(Id id, const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children) {
    Style s = style;
    s.layout = LayoutMode::Grid;
    if (cols.count > 0 && cols.ptr) {
        u8 n = cols.count > 255 ? 255 : static_cast<u8>(cols.count);
        GridTrack* cp = m_impl->arena.allocArray<GridTrack>(n);
        for (u8 i = 0; i < n; ++i) cp[i] = cols.ptr[i];
        s.colTracks = cp;
        s.colTrackCount = n;
    }
    if (rows.count > 0 && rows.ptr) {
        u8 n = rows.count > 255 ? 255 : static_cast<u8>(rows.count);
        GridTrack* rp = m_impl->arena.allocArray<GridTrack>(n);
        for (u8 i = 0; i < n; ++i) rp[i] = rows.ptr[i];
        s.rowTracks = rp;
        s.rowTrackCount = n;
    }
    return box(id, s, children);
}

Response Context::gridBox(Str key, const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children) {
    return gridBox(makeId(key), style, cols, rows, children);
}

Response Context::gridBox(const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children) {
    return gridBox(kNoId, style, cols, rows, children);
}

Response Context::scroll(Id id, const Style& style, const Fn& children) {
    u32 idx = beginNode(id, style);
    if (idx != kInvalidIndex) {
        Style& st = m_impl->tree.get(idx).style;
        st.scrollY = true;
        st.clip = true;
        if (id != kNoId) {
            if (WidgetState* ws = m_impl->states.find(id)) {
                m_impl->tree.get(idx).scrollY = ws->sy;
            }
        }
    }
    if (children) children();
    endNode();
    return queryResponse(id);
}

Response Context::scroll(Str key, const Style& style, const Fn& children) {
    return scroll(makeId(key), style, children);
}

Response Context::scrollX(Id id, const Style& style, const Fn& children) {
    Style s = style;
    s.scrollX = true;
    s.clip = true;
    return box(id, s, children);
}

Response Context::scrollX(Str key, const Style& style, const Fn& children) {
    return scrollX(makeId(key), style, children);
}

Response Context::scrollXY(Id id, const Style& style, const Fn& children) {
    Style s = style;
    s.scrollX = true;
    s.scrollY = true;
    s.clip = true;
    return box(id, s, children);
}

Response Context::scrollXY(Str key, const Style& style, const Fn& children) {
    return scrollXY(makeId(key), style, children);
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
    f32 viewH = ss.viewH > 1.0f ? ss.viewH : (style.h.kind == SizeKind::Px && style.h.value > 1.0f ? style.h.value : m_impl->viewH);
    f32 gap = style.rGap >= 0.0f ? style.rGap : style.gap;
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
        if (topPad > 0.5f) box(Style{}.wPct(1.0f).height(topPad).fixed());
        pushId(id);
        for (i32 i = first; i < last; ++i) {
            pushId(i);
            rowFn(i);
            popId();
        }
        popId();
        if (botPad > 0.5f) box(Style{}.wPct(1.0f).height(botPad).fixed());
    });
}

void Context::virtualList(Str key, i32 count, f32 itemH, const Style& style, const std::function<void(i32)>& rowFn) {
    virtualList(makeId(key), count, itemH, style, rowFn);
}

void Context::virtualListVar(Id id, i32 count, f32 estItemH, const Style& style,
    const std::function<f32(i32)>& heightFn, const std::function<void(i32)>& rowFn) {
    if (count <= 0 || !rowFn) {
        scroll(id, style, {});
        return;
    }
    ScrollState ss = scrollState(id);
    f32 viewH = ss.viewH > 1.0f ? ss.viewH : (style.h.kind == SizeKind::Px && style.h.value > 1.0f ? style.h.value : m_impl->viewH);
    f32 gap = style.rGap >= 0.0f ? style.rGap : style.gap;
    f32 y = 0.0f;
    f32 topPad = 0.0f;
    f32 botPad = 0.0f;
    i32 first = count;
    i32 last = 0;
    f32 visStart = ss.y - estItemH * 2.0f;
    f32 visEnd = ss.y + viewH + estItemH * 2.0f;
    for (i32 i = 0; i < count; ++i) {
        f32 ih = heightFn ? heightFn(i) : estItemH;
        if (ih < 1.0f) ih = estItemH > 1.0f ? estItemH : 24.0f;
        f32 stride = ih + (i + 1 < count ? gap : 0.0f);
        if (y + stride < visStart) {
            topPad += stride;
        } else if (y > visEnd) {
            botPad += stride;
        } else {
            if (i < first) first = i;
            last = i + 1;
        }
        y += stride;
    }
    Style s = style;
    s.dir = Dir::Col;
    s.scrollY = true;
    s.clip = true;
    scroll(id, s, [&] {
        if (topPad > 0.5f) box(Style{}.wPct(1.0f).height(topPad).fixed());
        if (first < last) {
            pushId(id);
            for (i32 i = first; i < last; ++i) {
                pushId(i);
                rowFn(i);
                popId();
            }
            popId();
        }
        if (botPad > 0.5f) box(Style{}.wPct(1.0f).height(botPad).fixed());
    });
}

void Context::virtualListVar(Str key, i32 count, f32 estItemH, const Style& style,
    const std::function<f32(i32)>& heightFn, const std::function<void(i32)>& rowFn) {
    virtualListVar(makeId(key), count, estItemH, style, heightFn, rowFn);
}

void Context::overlay(u8 layer, Color backdrop, const Fn& children, bool* dismiss) {
    Id id = autoId();
    Style s{};
    s.insetAll(0.0f, layer);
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

void Context::textf(const TextStyle& style, const char* fmt, ...) {
    if (!fmt) return;
    char stackBuf[256];
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    int need = std::vsnprintf(stackBuf, sizeof(stackBuf), fmt, args);
    va_end(args);
    if (need < 0) { va_end(copy); return; }
    if (static_cast<size_t>(need) < sizeof(stackBuf)) {
        va_end(copy);
        text(Str(stackBuf, static_cast<size_t>(need)), style);
        return;
    }
    char* dst = static_cast<char*>(m_impl->arena.alloc(static_cast<size_t>(need) + 1, 1));
    std::vsnprintf(dst, static_cast<size_t>(need) + 1, fmt, copy);
    va_end(copy);
    text(Str(dst, static_cast<size_t>(need)), style);
}

void Context::textf(const char* fmt, ...) {
    if (!fmt) return;
    char stackBuf[256];
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    int need = std::vsnprintf(stackBuf, sizeof(stackBuf), fmt, args);
    va_end(args);
    if (need < 0) { va_end(copy); return; }
    if (static_cast<size_t>(need) < sizeof(stackBuf)) {
        va_end(copy);
        text(Str(stackBuf, static_cast<size_t>(need)), TextStyle{});
        return;
    }
    char* dst = static_cast<char*>(m_impl->arena.alloc(static_cast<size_t>(need) + 1, 1));
    std::vsnprintf(dst, static_cast<size_t>(need) + 1, fmt, copy);
    va_end(copy);
    text(Str(dst, static_cast<size_t>(need)), TextStyle{});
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
