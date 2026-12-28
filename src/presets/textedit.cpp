#include "core/str.h"
#include <textedit.h>

namespace laque {

f32 editorMeasureColX(Context& ui, Str line, i32 col, const TextStyle& ts);
void drawEditorView(Context& dui, EditorState& state, const EditorStyle& style,
                    const TextStyle& ts, f32 lineH, bool foc,
                    Rect drawRect, Rect drawClip, u8 drawLayer);

namespace {

i32 hitCol(Context& ui, Str line, f32 targetX, const TextStyle& ts) {
    if (targetX <= 0.0f) return 0;
    f32 x = 0.0f;
    size_t i = 0;
    TextEngine& te = ui.textEngine();
    f32 spAdv = te.glyphAdvanceOnly(' ', ts.family, ts.size, ts.weight);
    while (i < line.size()) {
        size_t prev = i;
        u32 cp = utf8Decode(line, i);
        f32 adv = (cp == '\t') ? spAdv * 4.0f : te.glyphAdvanceOnly(cp, ts.family, ts.size, ts.weight);
        if (targetX < x + adv * 0.5f) return static_cast<i32>(prev);
        x += adv;
    }
    return static_cast<i32>(line.size());
}

void applyEdit(EditorState& state, TextPos delA, TextPos delB, Str ins, bool allowCoalesce, f64 now) {
    if (delB < delA) std::swap(delA, delB);
    UndoEntry e{};
    e.caretBefore = state.caret;
    e.start = delA;
    e.endBefore = delB;
    if (delA != delB) {
        e.removed = state.buf.slice(delA, delB);
        TextPos out{};
        state.buf.erase(delA, delB, out);
    }
    if (!ins.empty()) {
        e.inserted.assign(ins.data(), ins.size());
        TextPos end{};
        state.buf.insert(delA, ins, end);
        e.endAfter = end;
        state.caret = end;
    } else {
        e.endAfter = delA;
        state.caret = delA;
    }
    state.anchor = state.caret;
    e.caretAfter = state.caret;
    e.canCoalesce = allowCoalesce && (now - state.lastEditTime < 0.75);
    state.lastEditTime = now;
    state.buf.pushDelta(std::move(e));
}

}

Response editor(Context& ui, Id id, EditorState& state, const EditorStyle& style) {
    const Theme& t = ui.theme();
    state.clampCaret();

    TextStyle ts{};
    ts.family = TextFamily::Mono;
    ts.size = style.fontSize;
    ts.lineHeight = style.lineHeight;
    ts.color = t.text;

    f32 lineH = ui.textEngine().lineHeight(ts);
    if (lineH < 12.0f) lineH = style.fontSize * style.lineHeight;

    Response r = ui.queryResponse(id);
    Rect rect = ui.prevRect(id);
    f32 gutterW = style.showGutter ? style.gutterWidth : 12.0f;
    f32 miniW = style.showMinimap && rect.w > 460.0f ? style.minimapWidth : 0.0f;
    f32 textAreaX = rect.x + gutterW + 10.0f;
    f32 topPad = 10.0f;

    f32 contentH = static_cast<f32>(state.buf.lineCount()) * lineH + rect.h * 0.4f;
    f32 maxScrollY = contentH > rect.h ? contentH - rect.h : 0.0f;

    if (!rect.empty() && r.hovered && std::fabs(ui.wheelDelta().y) > 0.001f) {
        state.targetScrollY = clampf(state.targetScrollY - ui.wheelDelta().y * lineH * 3.0f, 0.0f, maxScrollY);
        ui.requestRedraw();
    }
    state.targetScrollY = clampf(state.targetScrollY, 0.0f, maxScrollY);
    state.scrollY = ui.anim(hashCombine(id, hashId("scy")), state.targetScrollY, AnimSpec::timed(0.08f, Ease::OutCubic));

    auto posFromMouse = [&](Vec2 m) -> TextPos {
        i32 line = static_cast<i32>((m.y - rect.y - topPad + state.scrollY) / lineH);
        line = std::clamp(line, 0, state.buf.lineCount() - 1);
        i32 col = hitCol(ui, state.buf.lines[line], m.x - textAreaX + state.scrollX, ts);
        return { line, col };
    };

    if (!rect.empty() && r.hovered && ui.mouseClicked(MouseBtn::Left)) {
        TextPos hit = posFromMouse(ui.mousePos());
        state.caret = hit;
        if (ui.mouseDoubleClicked()) {
            const std::string& ln = state.buf.lines[hit.line];
            state.anchor.line = hit.line;
            state.anchor.col = static_cast<i32>(utf8WordLeft(ln, static_cast<size_t>(hit.col)));
            state.caret.col = static_cast<i32>(utf8WordRight(ln, static_cast<size_t>(hit.col)));
            state.dragging = false;
        } else {
            if (!hasMod(ui.modifiers(), ModShift)) state.anchor = hit;
            state.dragging = true;
        }
        state.blinkTime = 0.0f;
        ui.setFocus(id);
        ui.requestRedraw();
    }

    if (state.dragging) {
        if (ui.mouseDown(MouseBtn::Left)) {
            TextPos hit = posFromMouse(ui.mousePos());
            if (hit != state.caret) {
                state.caret = hit;
                ui.requestRedraw();
            }
        } else {
            state.dragging = false;
        }
    }

    bool changed = false;
    bool foc = ui.focused(id);
    if (foc) {
        ui.setTextInputFocused(true);
        ui.setA11y(id, A11yRole::TextInput, "Editor", {});
        f32 prevHalf = std::floor(state.blinkTime * 2.0f);
        state.blinkTime += ui.deltaTime();
        f32 curHalf = std::floor(state.blinkTime * 2.0f);
        f32 rem = 0.52f - (state.blinkTime - curHalf * 0.5f);
        if (curHalf != prevHalf) ui.requestRedraw();
        ui.requestRedrawAfter(rem > 0.02f ? rem : 0.02f);

        auto keepVisible = [&] {
            f32 cy = topPad + static_cast<f32>(state.caret.line) * lineH;
            if (cy < state.targetScrollY + lineH) state.targetScrollY = clampf(cy - lineH, 0.0f, maxScrollY);
            if (cy + lineH * 2.0f > state.targetScrollY + rect.h) {
                state.targetScrollY = clampf(cy + lineH * 2.0f - rect.h, 0.0f, maxScrollY);
            }
            state.blinkTime = 0.0f;
        };

        auto moveKey = [&](Key k, bool shift, bool ctrl, auto&& fn) {
            u8 mods = static_cast<u8>((shift ? ModShift : 0) | (ctrl ? ModCtrl : 0));
            if (ui.keyPressed(k, mods)) {
                fn();
                if (!shift) state.clearSelection();
                keepVisible();
                ui.requestRedraw();
            }
        };

        for (int s = 0; s < 2; ++s) {
            bool sh = (s == 1);
            moveKey(Key::Left, sh, false, [&] {
                if (state.caret.col > 0) {
                    state.caret.col = static_cast<i32>(utf8Prev(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                } else if (state.caret.line > 0) {
                    --state.caret.line;
                    state.caret.col = static_cast<i32>(state.buf.lines[state.caret.line].size());
                }
            });
            moveKey(Key::Right, sh, false, [&] {
                if (state.caret.col < static_cast<i32>(state.buf.lines[state.caret.line].size())) {
                    state.caret.col = static_cast<i32>(utf8Next(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                } else if (state.caret.line + 1 < state.buf.lineCount()) {
                    ++state.caret.line;
                    state.caret.col = 0;
                }
            });
            moveKey(Key::Left, sh, true, [&] {
                if (state.caret.col > 0) {
                    state.caret.col = static_cast<i32>(utf8WordLeft(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                } else if (state.caret.line > 0) {
                    --state.caret.line;
                    state.caret.col = static_cast<i32>(state.buf.lines[state.caret.line].size());
                }
            });
            moveKey(Key::Right, sh, true, [&] {
                if (state.caret.col < static_cast<i32>(state.buf.lines[state.caret.line].size())) {
                    state.caret.col = static_cast<i32>(utf8WordRight(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                } else if (state.caret.line + 1 < state.buf.lineCount()) {
                    ++state.caret.line;
                    state.caret.col = 0;
                }
            });
            moveKey(Key::Up, sh, false, [&] {
                if (state.caret.line > 0) {
                    --state.caret.line;
                    state.caret.col = std::min(state.caret.col, static_cast<i32>(state.buf.lines[state.caret.line].size()));
                }
            });
            moveKey(Key::Down, sh, false, [&] {
                if (state.caret.line + 1 < state.buf.lineCount()) {
                    ++state.caret.line;
                    state.caret.col = std::min(state.caret.col, static_cast<i32>(state.buf.lines[state.caret.line].size()));
                }
            });
            moveKey(Key::Home, sh, false, [&] { state.caret.col = 0; });
            moveKey(Key::End, sh, false, [&] { state.caret.col = static_cast<i32>(state.buf.lines[state.caret.line].size()); });
            moveKey(Key::PageUp, sh, false, [&] {
                state.caret.line = std::max(0, state.caret.line - 18);
                state.caret.col = std::min(state.caret.col, static_cast<i32>(state.buf.lines[state.caret.line].size()));
            });
            moveKey(Key::PageDown, sh, false, [&] {
                state.caret.line = std::min(state.buf.lineCount() - 1, state.caret.line + 18);
                state.caret.col = std::min(state.caret.col, static_cast<i32>(state.buf.lines[state.caret.line].size()));
            });
        }

        if (ui.keyPressed(Key::A, ModCtrl)) {
            state.anchor = { 0, 0 };
            state.caret = { state.buf.lineCount() - 1, static_cast<i32>(state.buf.lines.back().size()) };
            ui.requestRedraw();
        }
        if (ui.keyPressed(Key::C, ModCtrl) && state.hasSelection()) {
            ui.setClipboard(state.buf.slice(state.selStart(), state.selEnd()));
        }

        if (!style.readOnly) {
            f64 now = ui.time();
            if (ui.keyPressed(Key::Z, ModCtrl) && state.buf.performUndo(state.caret)) {
                state.clearSelection();
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
            if ((ui.keyPressed(Key::Y, ModCtrl) || ui.keyPressed(Key::Z, static_cast<u8>(ModCtrl | ModShift))) && state.buf.performRedo(state.caret)) {
                state.clearSelection();
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
            if (ui.keyPressed(Key::X, ModCtrl) && state.hasSelection()) {
                ui.setClipboard(state.buf.slice(state.selStart(), state.selEnd()));
                applyEdit(state, state.selStart(), state.selEnd(), {}, false, now);
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
            if (ui.keyPressed(Key::V, ModCtrl)) {
                Str clip = ui.clipboard();
                if (!clip.empty()) {
                    TextPos a = state.hasSelection() ? state.selStart() : state.caret;
                    TextPos b = state.hasSelection() ? state.selEnd() : state.caret;
                    applyEdit(state, a, b, clip, false, now);
                    changed = true;
                    keepVisible();
                    ui.requestRedraw();
                }
            }
            if (ui.keyPressed(Key::Enter, ModNone)) {
                TextPos a = state.hasSelection() ? state.selStart() : state.caret;
                TextPos b = state.hasSelection() ? state.selEnd() : state.caret;
                std::string indent;
                for (char ch : state.buf.lines[a.line]) {
                    if (ch == ' ' || ch == '\t') indent.push_back(ch);
                    else break;
                }
                applyEdit(state, a, b, "\n" + indent, false, now);
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
            if (ui.keyPressed(Key::Tab, ModNone)) {
                TextPos a = state.hasSelection() ? state.selStart() : state.caret;
                TextPos b = state.hasSelection() ? state.selEnd() : state.caret;
                applyEdit(state, a, b, "    ", false, now);
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
            if (ui.keyPressed(Key::Backspace, ModNone)) {
                if (state.hasSelection()) {
                    applyEdit(state, state.selStart(), state.selEnd(), {}, false, now);
                    changed = true;
                } else if (state.caret.col > 0) {
                    i32 p = static_cast<i32>(utf8Prev(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                    applyEdit(state, { state.caret.line, p }, state.caret, {}, false, now);
                    changed = true;
                } else if (state.caret.line > 0) {
                    i32 prevLen = static_cast<i32>(state.buf.lines[state.caret.line - 1].size());
                    applyEdit(state, { state.caret.line - 1, prevLen }, { state.caret.line, 0 }, {}, false, now);
                    changed = true;
                }
                keepVisible();
                ui.requestRedraw();
            }
            if (ui.keyPressed(Key::Delete, ModNone)) {
                if (state.hasSelection()) {
                    applyEdit(state, state.selStart(), state.selEnd(), {}, false, now);
                    changed = true;
                } else if (state.caret.col < static_cast<i32>(state.buf.lines[state.caret.line].size())) {
                    i32 nx = static_cast<i32>(utf8Next(state.buf.lines[state.caret.line], static_cast<size_t>(state.caret.col)));
                    applyEdit(state, state.caret, { state.caret.line, nx }, {}, false, now);
                    changed = true;
                } else if (state.caret.line + 1 < state.buf.lineCount()) {
                    applyEdit(state, state.caret, { state.caret.line + 1, 0 }, {}, false, now);
                    changed = true;
                }
                keepVisible();
                ui.requestRedraw();
            }
            auto chars = ui.textInputs();
            if (chars.count > 0) {
                std::string ins;
                for (u32 i = 0; i < chars.count; ++i) {
                    char tmp[4];
                    u32 n = utf8Encode(chars[i], tmp);
                    ins.append(tmp, n);
                }
                TextPos a = state.hasSelection() ? state.selStart() : state.caret;
                TextPos b = state.hasSelection() ? state.selEnd() : state.caret;
                bool coal = !state.hasSelection() && chars.count == 1 && chars[0] != ' ';
                applyEdit(state, a, b, ins, coal, now);
                changed = true;
                keepVisible();
                ui.requestRedraw();
            }
        }
    }

    (void)miniW;
    EditorState* stPtr = &state;
    ui.addCustomNode(id, Style{
        .w = Size::grow(),
        .h = Size::grow(),
        .minW = 0.0f,
        .minH = 0.0f,
        .bg = t.codeBg,
        .clip = true,
        .interactive = true,
        .focusable = true,
        .cursor = Cursor::IBeam,
    }, [stPtr, style, ts, lineH, foc](Context& dui, Rect drawRect, Rect drawClip, Vec4, u8 drawLayer) {
        drawEditorView(dui, *stPtr, style, ts, lineH, foc, drawRect, drawClip, drawLayer);
    });
    ui.endNode();

    r.changed = changed;
    return r;
}

}
