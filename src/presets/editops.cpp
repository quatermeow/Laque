#include "core/str.h"
#include <textedit.h>

namespace laque {

TextBuffer::TextBuffer() {
    lines.emplace_back();
}

void TextBuffer::load(Str text) {
    lines.clear();
    undo.clear();
    redo.clear();
    modified = false;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            lines.emplace_back(text.substr(start, i - start));
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            start = i + 1;
        } else if (text[i] == '\n') {
            lines.emplace_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    lines.emplace_back(text.substr(start));
    if (lines.empty()) lines.emplace_back();
    ++revision;
}

std::string TextBuffer::dump() const {
    std::string out;
    size_t total = lines.size();
    for (const std::string& ln : lines) total += ln.size();
    out.reserve(total);
    for (size_t i = 0; i < lines.size(); ++i) {
        out.append(lines[i]);
        if (i + 1 < lines.size()) out.push_back('\n');
    }
    return out;
}

std::string TextBuffer::slice(TextPos a, TextPos b) const {
    if (b < a) std::swap(a, b);
    if (lines.empty()) return {};
    a.line = std::clamp(a.line, 0, lineCount() - 1);
    b.line = std::clamp(b.line, 0, lineCount() - 1);
    a.col = std::clamp(a.col, 0, static_cast<i32>(lines[a.line].size()));
    b.col = std::clamp(b.col, 0, static_cast<i32>(lines[b.line].size()));
    if (a.line == b.line) {
        return lines[a.line].substr(static_cast<size_t>(a.col), static_cast<size_t>(b.col - a.col));
    }
    std::string out = lines[a.line].substr(static_cast<size_t>(a.col));
    out.push_back('\n');
    for (i32 l = a.line + 1; l < b.line; ++l) {
        out.append(lines[l]);
        out.push_back('\n');
    }
    out.append(lines[b.line].substr(0, static_cast<size_t>(b.col)));
    return out;
}

void TextBuffer::insert(TextPos pos, Str text, TextPos& outEnd) {
    if (lines.empty()) lines.emplace_back();
    pos.line = std::clamp(pos.line, 0, lineCount() - 1);
    pos.col = std::clamp(pos.col, 0, static_cast<i32>(lines[pos.line].size()));

    std::string tail = lines[pos.line].substr(static_cast<size_t>(pos.col));
    lines[pos.line].resize(static_cast<size_t>(pos.col));

    i32 curLine = pos.line;
    size_t segStart = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            lines[curLine].append(text.substr(segStart, i - segStart));
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            ++curLine;
            lines.insert(lines.begin() + curLine, std::string());
            segStart = i + 1;
        } else if (text[i] == '\n') {
            lines[curLine].append(text.substr(segStart, i - segStart));
            ++curLine;
            lines.insert(lines.begin() + curLine, std::string());
            segStart = i + 1;
        }
    }
    lines[curLine].append(text.substr(segStart));
    i32 endCol = static_cast<i32>(lines[curLine].size());
    lines[curLine].append(tail);
    outEnd = { curLine, endCol };
    modified = true;
    ++revision;
}

void TextBuffer::erase(TextPos a, TextPos b, TextPos& outPos) {
    if (lines.empty()) {
        outPos = { 0, 0 };
        return;
    }
    if (b < a) std::swap(a, b);
    a.line = std::clamp(a.line, 0, lineCount() - 1);
    b.line = std::clamp(b.line, 0, lineCount() - 1);
    a.col = std::clamp(a.col, 0, static_cast<i32>(lines[a.line].size()));
    b.col = std::clamp(b.col, 0, static_cast<i32>(lines[b.line].size()));
    if (a == b) {
        outPos = a;
        return;
    }
    if (a.line == b.line) {
        lines[a.line].erase(static_cast<size_t>(a.col), static_cast<size_t>(b.col - a.col));
    } else {
        std::string head = lines[a.line].substr(0, static_cast<size_t>(a.col));
        std::string tail = lines[b.line].substr(static_cast<size_t>(b.col));
        lines[a.line] = head + tail;
        lines.erase(lines.begin() + a.line + 1, lines.begin() + b.line + 1);
    }
    outPos = a;
    modified = true;
    ++revision;
}

void TextBuffer::pushDelta(UndoEntry entry) {
    if (entry.canCoalesce && !undo.empty()) {
        UndoEntry& top = undo.back();
        if (top.canCoalesce && top.removed.empty() && entry.removed.empty() &&
            top.endAfter == entry.start && top.inserted.size() + entry.inserted.size() <= 128) {
            top.inserted.append(entry.inserted);
            top.endAfter = entry.endAfter;
            top.caretAfter = entry.caretAfter;
            redo.clear();
            return;
        }
    }
    if (undo.size() >= 256) undo.erase(undo.begin());
    undo.push_back(std::move(entry));
    redo.clear();
}

void TextBuffer::pushUndo(const std::string& before, TextPos cb, const std::string& after, TextPos ca) {
    size_t minLen = before.size() < after.size() ? before.size() : after.size();
    size_t pref = 0;
    while (pref < minLen && before[pref] == after[pref]) ++pref;
    size_t suf = 0;
    while (suf < minLen - pref && before[before.size() - 1 - suf] == after[after.size() - 1 - suf]) ++suf;

    auto posAt = [](const std::string& s, size_t off) -> TextPos {
        i32 ln = 0, col = 0;
        for (size_t i = 0; i < off && i < s.size(); ++i) {
            if (s[i] == '\n') { ++ln; col = 0; }
            else ++col;
        }
        return { ln, col };
    };

    UndoEntry e{};
    e.start = posAt(before, pref);
    e.endBefore = posAt(before, before.size() - suf);
    e.endAfter = posAt(after, after.size() - suf);
    e.removed = before.substr(pref, before.size() - pref - suf);
    e.inserted = after.substr(pref, after.size() - pref - suf);
    e.caretBefore = cb;
    e.caretAfter = ca;
    e.canCoalesce = false;
    pushDelta(std::move(e));
}

bool TextBuffer::performUndo(TextPos& caret) {
    if (undo.empty()) return false;
    UndoEntry e = std::move(undo.back());
    undo.pop_back();
    if (!e.inserted.empty() && e.start != e.endAfter) {
        TextPos tmp{};
        erase(e.start, e.endAfter, tmp);
    }
    if (!e.removed.empty()) {
        TextPos tmp{};
        insert(e.start, e.removed, tmp);
    }
    caret = e.caretBefore;
    modified = true;
    redo.push_back(std::move(e));
    return true;
}

bool TextBuffer::performRedo(TextPos& caret) {
    if (redo.empty()) return false;
    UndoEntry e = std::move(redo.back());
    redo.pop_back();
    if (!e.removed.empty() && e.start != e.endBefore) {
        TextPos tmp{};
        erase(e.start, e.endBefore, tmp);
    }
    if (!e.inserted.empty()) {
        TextPos tmp{};
        insert(e.start, e.inserted, tmp);
    }
    caret = e.caretAfter;
    modified = true;
    undo.push_back(std::move(e));
    return true;
}

void EditorState::clampCaret() {
    if (buf.lines.empty()) buf.lines.emplace_back();
    caret.line = std::clamp(caret.line, 0, buf.lineCount() - 1);
    caret.col = std::clamp(caret.col, 0, static_cast<i32>(buf.lines[caret.line].size()));
    anchor.line = std::clamp(anchor.line, 0, buf.lineCount() - 1);
    anchor.col = std::clamp(anchor.col, 0, static_cast<i32>(buf.lines[anchor.line].size()));
}

void EditorState::jumpToLine(i32 line) {
    caret.line = std::clamp(line, 0, buf.lineCount() - 1);
    caret.col = 0;
    anchor = caret;
    targetScrollY = static_cast<f32>(caret.line > 3 ? caret.line - 3 : 0) * 20.0f;
    scrollY = targetScrollY;
}

}
