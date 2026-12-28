#pragma once

#include "context.h"
#include <string>
#include <vector>

namespace laque {

struct TextPos {
    i32 line = 0;
    i32 col = 0;

    bool operator==(TextPos b) const { return line == b.line && col == b.col; }
    bool operator!=(TextPos b) const { return !(*this == b); }
    bool operator<(TextPos b) const { return line < b.line || (line == b.line && col < b.col); }
    bool operator<=(TextPos b) const { return *this < b || *this == b; }
};

struct UndoEntry {
    TextPos start = {};
    TextPos endBefore = {};
    TextPos endAfter = {};
    std::string removed;
    std::string inserted;
    TextPos caretBefore = {};
    TextPos caretAfter = {};
    bool canCoalesce = false;
};

struct TextBuffer {
    std::vector<std::string> lines;
    std::vector<UndoEntry> undo;
    std::vector<UndoEntry> redo;
    bool modified = false;
    u32 revision = 1;

    TextBuffer();
    void load(Str text);
    std::string dump() const;
    i32 lineCount() const { return static_cast<i32>(lines.size()); }
    void insert(TextPos pos, Str text, TextPos& outEnd);
    void erase(TextPos a, TextPos b, TextPos& outPos);
    std::string slice(TextPos a, TextPos b) const;
    void pushDelta(UndoEntry entry);
    void pushUndo(const std::string& before, TextPos cb, const std::string& after, TextPos ca);
    bool performUndo(TextPos& caret);
    bool performRedo(TextPos& caret);
};

struct SyntaxSpan {
    i32 start = 0;
    i32 len = 0;
    Color color = Color::white();
};

using SyntaxFn = void (*)(Str line, i32 lineIdx, const Theme& theme, std::vector<SyntaxSpan>& out);

struct EditorState {
    TextBuffer buf;
    TextPos caret = { 0, 0 };
    TextPos anchor = { 0, 0 };
    f32 scrollX = 0.0f;
    f32 scrollY = 0.0f;
    f32 targetScrollY = 0.0f;
    f32 blinkTime = 0.0f;
    f64 lastEditTime = -10.0;
    bool dragging = false;

    bool hasSelection() const { return caret != anchor; }
    TextPos selStart() const { return caret < anchor ? caret : anchor; }
    TextPos selEnd() const { return caret < anchor ? anchor : caret; }
    void clearSelection() { anchor = caret; }
    void clampCaret();
    void jumpToLine(i32 line);
};

struct EditorStyle {
    f32 fontSize = 13.0f;
    f32 lineHeight = 1.54f;
    f32 gutterWidth = 54.0f;
    f32 minimapWidth = 88.0f;
    bool showGutter = true;
    bool showMinimap = true;
    bool readOnly = false;
    SyntaxFn syntax = nullptr;
};

Response editor(Context& ui, Id id, EditorState& state, const EditorStyle& style = {});

}
