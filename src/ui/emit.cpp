#include "ui/internal.h"

namespace laque {

namespace {

Rect xformRect(const ContextImpl& ctx, Rect r) {
    Vec2 p = applyTransformStack(ctx, { r.x, r.y });
    return { p.x, p.y, r.w, r.h };
}

}

void Context::emitQuad(const QuadInst& q, u8 layer) {
    QuadInst out = q;
    if (out.clipW <= 0.0f || out.clipH <= 0.0f) {
        Rect cl = currentClip();
        Vec4 cr = currentClipRad();
        out.clipX = cl.x; out.clipY = cl.y; out.clipW = cl.w; out.clipH = cl.h;
        out.clipRadTL = cr.x; out.clipRadTR = cr.y; out.clipRadBR = cr.z; out.clipRadBL = cr.w;
    } else if (!m_impl->clipStack.empty()) {
        Rect cl = currentClip();
        Vec4 cr = currentClipRad();
        bool hasOutRad = out.clipRadTL > 0.0f || out.clipRadTR > 0.0f || out.clipRadBR > 0.0f || out.clipRadBL > 0.0f;
        bool hasStackRad = cr.x > 0.0f || cr.y > 0.0f || cr.z > 0.0f || cr.w > 0.0f;
        if (!hasOutRad && hasStackRad) {
            Rect inter = intersectRect({ out.clipX, out.clipY, out.clipW, out.clipH }, cl);
            out.clipX = inter.x; out.clipY = inter.y; out.clipW = inter.w; out.clipH = inter.h;
            out.clipRadTL = cr.x; out.clipRadTR = cr.y; out.clipRadBR = cr.z; out.clipRadBL = cr.w;
        }
    }
    out.opacity *= currentOpacity();
    emitQuadRaw(*m_impl, out, layer);
}

void Context::emitRect(Rect r, Color bg, Radius rad, Border bdr, u8 layer) {
    r = xformRect(*m_impl, r);
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.bdrT = bdr.t; q.bdrR = bdr.r; q.bdrB = bdr.b; q.bdrL = bdr.l;
    q.bg0 = bg.pack(); q.bg1 = q.bg0;
    q.borderColor = bdr.color.pack();
    q.opacity = currentOpacity();
    q.kind = QuadSolid;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitBorderRect(Rect r, Border bdr, Radius rad, u8 layer) {
    emitRect(r, Color::transparent(), rad, bdr, layer);
}

void Context::emitShadow(Rect r, Shadow shd, Radius rad, bool inset, u8 layer) {
    r = xformRect(*m_impl, r);
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.shadowColor = shd.color.pack();
    q.shdOx = shd.ox; q.shdOy = shd.oy; q.shdBlur = shd.blur; q.shdSpread = shd.spread;
    q.opacity = currentOpacity();
    q.kind = inset ? QuadInsetShadow : QuadShadow;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : Vec4{ clipRad, clipRad, clipRad, clipRad };
    emitText(text, pos, style, cl, cr, layer);
}

void Context::emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    TextStyle ts = style;
    ts.color = ts.color.mulAlpha(currentOpacity());
    emitStyledText(*m_impl, text, applyTransformStack(*m_impl, pos), ts, cl, cr, layer);
}

void Context::emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : Vec4{ clipRad, clipRad, clipRad, clipRad };
    emitTextSpans(spans, pos, style, cl, cr, layer);
}

void Context::emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    f32 op = currentOpacity();
    if (op >= 0.999f || spans.count == 0) {
        emitStyledTextSpans(*m_impl, spans, applyTransformStack(*m_impl, pos), style, cl, cr, layer);
        return;
    }
    TextSpan* tmp = m_impl->arena.allocArray<TextSpan>(spans.count);
    for (u32 i = 0; i < spans.count; ++i) {
        tmp[i] = { spans[i].text, spans[i].color.mulAlpha(op), spans[i].weight };
    }
    emitStyledTextSpans(*m_impl, { tmp, spans.count }, applyTransformStack(*m_impl, pos), style, cl, cr, layer);
}

void Context::emitIcon(Icon icon, Rect r, Color color, Rect clip, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : Vec4{};
    emitIcon(icon, r, color, cl, cr, layer);
}

void Context::emitIcon(Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, u8 layer) {
    r = xformRect(*m_impl, r);
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    emitIconGeometry(*m_impl, icon, r, color.mulAlpha(currentOpacity()), cl, cr, layer);
}

void Context::emitIconTransformed(Icon icon, Rect r, Color color, f32 rotDeg, Vec2 scale, f32 strokeMul, f32 emissive, u8 layer) {
    r = xformRect(*m_impl, r);
    emitIconGeometryXform(*m_impl, icon, r, color.mulAlpha(currentOpacity()), currentClip(), currentClipRad(), rotDeg, scale, strokeMul, emissive, layer);
}

void Context::emitTri(const TriVert& a, const TriVert& b, const TriVert& c, u8 layer) {
    emitTriRaw(*m_impl, a, b, c, layer);
}

void Context::emitBlur(Rect r, f32 radius, u8 layer) {
    emitBlurRaw(*m_impl, xformRect(*m_impl, r), radius, layer);
}

void Context::emitImage(TextureId tex, Rect r, Radius rad, Color tint, ImageFit fit, u8 layer) {
    emitImage(tex, r, currentClip(), currentClipRad(), rad, fit, tint, 0.0f, layer);
}

void Context::emitImage(TextureId tex, Rect r, Rect clip, Vec4 clipRad, Radius rad, ImageFit fit, Color tint, f32 emissive, u8 layer) {
    if (tex == kNoTexture || r.empty()) return;
    r = xformRect(*m_impl, r);
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.bg0 = tint.pack(); q.bg1 = q.bg0;
    q.opacity = currentOpacity();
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
                q.u0 = (1.0f - frac) * 0.5f; q.u1 = 1.0f - q.u0;
            } else {
                f32 frac = texAspect / boxAspect;
                q.v0 = (1.0f - frac) * 0.5f; q.v1 = 1.0f - q.v0;
            }
        } else if (fit == ImageFit::Contain) {
            if (texAspect > boxAspect) {
                f32 nh = r.w / texAspect;
                q.y += (r.h - nh) * 0.5f; q.h = nh;
            } else {
                f32 nw = r.h * texAspect;
                q.x += (r.w - nw) * 0.5f; q.w = nw;
            }
        }
    }
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitShader(ShaderId shader, Rect r, Rect clip, Vec4 clipRad, Radius rad, const ShaderParams& params, f32 opacity, f32 emissive, u8 layer, TextureId tex) {
    if (shader == kNoShader || r.empty()) return;
    r = xformRect(*m_impl, r);
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    ShaderCall call{};
    call.shader = shader; call.texId = tex;
    call.rect = r; call.clip = cl; call.clipRad = cr;
    call.radius = rad.vec4();
    call.opacity = opacity * currentOpacity();
    call.emissive = emissive;
    call.params = params;
    emitShaderRaw(*m_impl, call, layer);
}

}
