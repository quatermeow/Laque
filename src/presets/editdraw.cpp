#include "core/str.h"
#include <textedit.h>
#include <cstdio>

namespace laque {

f32 editorMeasureColX(Context& ui, Str line, i32 col, const TextStyle& ts) {
    f32 x = 0.0f;
    size_t limit = static_cast<size_t>(col < 0 ? 0 : col);
    if (limit > line.size()) limit = line.size();
    size_t i = 0;
    TextEngine& te = ui.textEngine();
    f32 spAdv = te.glyphAdvanceOnly(' ', ts.family, ts.size, ts.weight);
    while (i < limit) {
        u32 cp = utf8Decode(line, i);
        if (cp == '\t') x += spAdv * 4.0f;
        else x += te.glyphAdvanceOnly(cp, ts.family, ts.size, ts.weight);
    }
    return x;
}

void drawEditorView(Context& dui, EditorState& state, const EditorStyle& style,
                    const TextStyle& ts, f32 lineH, bool foc,
                    Rect drawRect, Rect drawClip, u8 drawLayer) {
    if (drawRect.empty() || intersectRect(drawRect, drawClip).empty()) return;
    const Theme& dt = dui.theme();
    f32 gw = style.showGutter ? style.gutterWidth : 12.0f;
    f32 mw = style.showMinimap && drawRect.w > 460.0f ? style.minimapWidth : 0.0f;
    f32 tax = drawRect.x + gw + 10.0f;
    f32 taw = drawRect.w - gw - mw - 18.0f;
    if (taw < 40.0f) taw = 40.0f;
    f32 tp = 10.0f;

    f32 ch = static_cast<f32>(state.buf.lineCount()) * lineH + drawRect.h * 0.4f;
    f32 maxSY = ch > drawRect.h ? ch - drawRect.h : 0.0f;

    auto emitClipRect = [&](Rect rr, Color bg, Radius rad = {}) {
        QuadInst q{};
        q.x = rr.x;
        q.y = rr.y;
        q.w = rr.w;
        q.h = rr.h;
        q.clipX = drawClip.x;
        q.clipY = drawClip.y;
        q.clipW = drawClip.w;
        q.clipH = drawClip.h;
        q.radTL = rad.tl;
        q.radTR = rad.tr;
        q.radBR = rad.br;
        q.radBL = rad.bl;
        q.bg0 = bg.pack();
        q.bg1 = q.bg0;
        q.opacity = 1.0f;
        q.kind = QuadSolid;
        dui.emitQuad(q, drawLayer);
    };

    emitClipRect(drawRect, dt.codeBg);
    if (style.showGutter) {
        emitClipRect({ drawRect.x, drawRect.y, gw, drawRect.h }, dt.codeBg);
        emitClipRect({ drawRect.x + gw, drawRect.y, 1.0f, drawRect.h }, dt.border.mulAlpha(0.55f));
    }

    i32 first = std::max(0, static_cast<i32>((state.scrollY - tp) / lineH) - 1);
    i32 last = std::min(state.buf.lineCount() - 1, static_cast<i32>((state.scrollY + drawRect.h) / lineH) + 2);
    Rect tClip = intersectRect(drawClip, { tax - 4.0f, drawRect.y, taw + 8.0f, drawRect.h });
    Rect gClip = intersectRect(drawClip, { drawRect.x, drawRect.y, gw, drawRect.h });

    std::vector<SyntaxSpan> synSpans;
    std::vector<TextSpan> renderSpans;

    for (i32 li = first; li <= last; ++li) {
        f32 ly = drawRect.y + tp + static_cast<f32>(li) * lineH - state.scrollY;
        const std::string& line = state.buf.lines[li];

        if (li == state.caret.line) {
            emitClipRect({ drawRect.x, ly, drawRect.w - mw, lineH }, dt.codeLine);
        }

        if (state.hasSelection()) {
            TextPos ss = state.selStart();
            TextPos se = state.selEnd();
            if (li >= ss.line && li <= se.line) {
                i32 c0 = (li == ss.line) ? ss.col : 0;
                i32 c1 = (li == se.line) ? se.col : static_cast<i32>(line.size());
                f32 sx0 = tax + editorMeasureColX(dui, line, c0, ts) - state.scrollX;
                f32 sx1 = tax + editorMeasureColX(dui, line, c1, ts) - state.scrollX;
                if (li < se.line && c1 == static_cast<i32>(line.size())) sx1 += 7.0f;
                if (sx1 > sx0) {
                    emitClipRect({ sx0, ly, sx1 - sx0, lineH }, dt.selection, Radius::all(2.0f));
                }
            }
        }

        if (style.showGutter) {
            char num[16];
            int n = std::snprintf(num, sizeof(num), "%d", li + 1);
            TextStyle gs{};
            gs.family = TextFamily::Mono;
            gs.size = style.fontSize - 1.0f;
            gs.color = (li == state.caret.line) ? dt.text : dt.codeGutter;
            f32 nw = dui.textEngine().measure(Str(num, static_cast<size_t>(n)), gs, 0.0f).width;
            dui.emitText(Str(num, static_cast<size_t>(n)), { drawRect.x + gw - nw - 12.0f, ly + 1.0f }, gs, gClip, 0.0f, drawLayer);
        }

        if (!line.empty()) {
            if (style.syntax) {
                synSpans.clear();
                renderSpans.clear();
                style.syntax(line, li, dt, synSpans);
                i32 cursor = 0;
                for (const SyntaxSpan& sp : synSpans) {
                    if (sp.start > cursor) {
                        renderSpans.push_back({ Str(line).substr(static_cast<size_t>(cursor), static_cast<size_t>(sp.start - cursor)), dt.text, Weight::Regular });
                    }
                    i32 end = std::min(sp.start + sp.len, static_cast<i32>(line.size()));
                    if (end > sp.start) {
                        renderSpans.push_back({ Str(line).substr(static_cast<size_t>(sp.start), static_cast<size_t>(end - sp.start)), sp.color, Weight::Regular });
                        cursor = end;
                    }
                }
                if (cursor < static_cast<i32>(line.size())) {
                    renderSpans.push_back({ Str(line).substr(static_cast<size_t>(cursor)), dt.text, Weight::Regular });
                }
                dui.emitTextSpans({ renderSpans.data(), static_cast<u32>(renderSpans.size()) }, { tax - state.scrollX, ly }, ts, tClip, 0.0f, drawLayer);
            } else {
                dui.emitText(line, { tax - state.scrollX, ly }, ts, tClip, 0.0f, drawLayer);
            }
        }
    }

    if (foc) {
        f32 cy = drawRect.y + tp + static_cast<f32>(state.caret.line) * lineH - state.scrollY;
        f32 cx = tax + editorMeasureColX(dui, state.buf.lines[state.caret.line], state.caret.col, ts) - state.scrollX;
        dui.setImeRect({ cx, cy + lineH, 2.0f, lineH });
        Str ime = dui.imeText();
        if (!ime.empty()) {
            TextMetrics im = dui.measureText(ime, ts, 0.0f);
            emitClipRect({ cx, cy, im.width + 2.0f, lineH }, dt.surface);
            TextStyle its = ts;
            its.underline = true;
            dui.emitText(ime, { cx, cy }, its, tClip, 0.0f, drawLayer);
        }
        if (std::fmod(state.blinkTime, 1.05f) < 0.62f && tClip.contains({ cx, cy + 4.0f })) {
            emitClipRect({ cx, cy + 2.0f, 1.8f, lineH - 4.0f }, dt.accent, Radius::all(1.0f));
        }
    }

    if (mw > 0.0f) {
        f32 mx = drawRect.right() - mw;
        emitClipRect({ mx, drawRect.y, 1.0f, drawRect.h }, dt.border.mulAlpha(0.55f));
        f32 miniScale = 0.16f;
        f32 stepY = 3.2f;
        i32 maxMini = std::min(state.buf.lineCount(), static_cast<i32>((drawRect.h - 16.0f) / stepY));
        f32 totalMiniH = static_cast<f32>(state.buf.lineCount()) * stepY;
        f32 viewFrac = ch > 1.0f ? drawRect.h / ch : 1.0f;
        f32 lensH = clampf(std::min(drawRect.h, totalMiniH) * viewFrac, 22.0f, drawRect.h);
        f32 scrollFrac = maxSY > 0.0f ? state.scrollY / maxSY : 0.0f;
        f32 lensY = drawRect.y + scrollFrac * (std::min(drawRect.h, std::max(lensH, totalMiniH)) - lensH);
        emitClipRect({ mx + 1.0f, lensY, mw - 1.0f, lensH }, dt.dark ? Color::rgba(255, 255, 255, 16) : Color::rgba(15, 23, 42, 14));

        for (i32 i = 0; i < maxMini; ++i) {
            const std::string& ln = state.buf.lines[i];
            if (ln.empty()) continue;
            size_t lead = 0;
            while (lead < ln.size() && (ln[lead] == ' ' || ln[lead] == '\t')) ++lead;
            if (lead >= ln.size()) continue;
            f32 bx = mx + 10.0f + static_cast<f32>(lead) * 1.4f;
            f32 bw = clampf(static_cast<f32>(ln.size() - lead) * miniScale * 5.2f, 4.0f, mw - 18.0f - static_cast<f32>(lead) * 1.4f);
            Color mc = (ln[lead] == '#') ? dt.synPreproc.mulAlpha(0.5f) :
                       (ln.find("return") != std::string::npos || ln.find("if ") != std::string::npos) ? dt.synKeyword.mulAlpha(0.45f) :
                       dt.muted.mulAlpha(0.32f);
            emitClipRect({ bx, drawRect.y + 8.0f + static_cast<f32>(i) * stepY, bw, 1.8f }, mc, Radius::all(0.9f));
        }
    }

    if (ch > drawRect.h + 1.0f) {
        f32 trackH = drawRect.h - 8.0f;
        f32 ratio = drawRect.h / ch;
        f32 thumbH = clampf(ratio * trackH, 26.0f, trackH);
        f32 frac = maxSY > 0.0f ? state.scrollY / maxSY : 0.0f;
        f32 thumbY = drawRect.y + 4.0f + frac * (trackH - thumbH);
        emitClipRect({ drawRect.right() - 7.0f, thumbY, 4.0f, thumbH },
            dt.dark ? Color::rgba(255, 255, 255, 44) : Color::rgba(15, 23, 42, 42), Radius::pill());
    }
}

}
