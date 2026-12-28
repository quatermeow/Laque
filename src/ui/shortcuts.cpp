#include "ui/internal.h"
#include <algorithm>
#include <cctype>

namespace laque {

namespace {

bool eqIgnoreCase(Str a, Str b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

Str trimView(Str s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

Key parseKeyToken(Str tok) {
    if (tok.size() == 1) {
        char ch = static_cast<char>(std::toupper(static_cast<unsigned char>(tok[0])));
        if (ch >= 'A' && ch <= 'Z') return static_cast<Key>(static_cast<u16>(Key::A) + (ch - 'A'));
        if (ch >= '0' && ch <= '9') return static_cast<Key>(static_cast<u16>(Key::D0) + (ch - '0'));
        if (ch == '\\') return Key::Backslash;
        if (ch == '/') return Key::Slash;
        if (ch == ',') return Key::Comma;
        if (ch == '.') return Key::Period;
        if (ch == '-') return Key::Minus;
        if (ch == '=') return Key::Equal;
    }
    if (eqIgnoreCase(tok, "Esc") || eqIgnoreCase(tok, "Escape")) return Key::Escape;
    if (eqIgnoreCase(tok, "Enter") || eqIgnoreCase(tok, "Return")) return Key::Enter;
    if (eqIgnoreCase(tok, "Tab")) return Key::Tab;
    if (eqIgnoreCase(tok, "Backspace") || eqIgnoreCase(tok, "BS")) return Key::Backspace;
    if (eqIgnoreCase(tok, "Del") || eqIgnoreCase(tok, "Delete")) return Key::Delete;
    if (eqIgnoreCase(tok, "Space")) return Key::Space;
    if (eqIgnoreCase(tok, "Left")) return Key::Left;
    if (eqIgnoreCase(tok, "Right")) return Key::Right;
    if (eqIgnoreCase(tok, "Up")) return Key::Up;
    if (eqIgnoreCase(tok, "Down")) return Key::Down;
    if (eqIgnoreCase(tok, "Home")) return Key::Home;
    if (eqIgnoreCase(tok, "End")) return Key::End;
    if (eqIgnoreCase(tok, "PgUp") || eqIgnoreCase(tok, "PageUp")) return Key::PageUp;
    if (eqIgnoreCase(tok, "PgDn") || eqIgnoreCase(tok, "PageDown")) return Key::PageDown;
    if (eqIgnoreCase(tok, "Ins") || eqIgnoreCase(tok, "Insert")) return Key::Insert;
    if (tok.size() >= 2 && (tok[0] == 'F' || tok[0] == 'f')) {
        int n = 0;
        for (size_t i = 1; i < tok.size(); ++i) {
            if (tok[i] < '0' || tok[i] > '9') { n = -1; break; }
            n = n * 10 + (tok[i] - '0');
        }
        if (n >= 1 && n <= 12) return static_cast<Key>(static_cast<u16>(Key::F1) + (n - 1));
    }
    return Key::None;
}

}

Str keyName(Key key) {
    if (key >= Key::A && key <= Key::Z) {
        static const char* kLetters[26] = {
            "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
            "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
        };
        return kLetters[static_cast<u32>(key) - static_cast<u32>(Key::A)];
    }
    if (key >= Key::D0 && key <= Key::D9) {
        static const char* kDigits[10] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
        return kDigits[static_cast<u32>(key) - static_cast<u32>(Key::D0)];
    }
    if (key >= Key::F1 && key <= Key::F12) {
        static const char* kFn[12] = { "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12" };
        return kFn[static_cast<u32>(key) - static_cast<u32>(Key::F1)];
    }
    switch (key) {
    case Key::Escape: return "Esc";
    case Key::Enter: return "Enter";
    case Key::Tab: return "Tab";
    case Key::Backspace: return "Backspace";
    case Key::Delete: return "Delete";
    case Key::Space: return "Space";
    case Key::Left: return "Left";
    case Key::Right: return "Right";
    case Key::Up: return "Up";
    case Key::Down: return "Down";
    case Key::Home: return "Home";
    case Key::End: return "End";
    case Key::PageUp: return "PgUp";
    case Key::PageDown: return "PgDn";
    case Key::Insert: return "Insert";
    case Key::Ctrl: return "Ctrl";
    case Key::Shift: return "Shift";
    case Key::Alt: return "Alt";
    case Key::Super: return "Super";
    case Key::Backslash: return "\\";
    case Key::Slash: return "/";
    case Key::Comma: return ",";
    case Key::Period: return ".";
    case Key::Minus: return "-";
    case Key::Equal: return "=";
    case Key::None: return {};
    default: break;
    }
    return {};
}

std::string formatShortcut(Key key, u8 mods) {
    if (key == Key::None) return {};
    std::string out;
    if (hasMod(mods, ModCtrl)) out += "Ctrl+";
    if (hasMod(mods, ModShift)) out += "Shift+";
    if (hasMod(mods, ModAlt)) out += "Alt+";
    if (hasMod(mods, ModSuper)) out += "Super+";
    Str kn = keyName(key);
    out.append(kn.data(), kn.size());
    return out;
}

Shortcut parseShortcut(Str spec) {
    Shortcut sc{};
    size_t pos = 0;
    while (pos <= spec.size()) {
        size_t plus = spec.find('+', pos);
        size_t end = plus == std::string_view::npos ? spec.size() : plus;
        Str tok = trimView(spec.substr(pos, end - pos));
        if (!tok.empty()) {
            if (eqIgnoreCase(tok, "Ctrl") || eqIgnoreCase(tok, "Control")) sc.mods |= ModCtrl;
            else if (eqIgnoreCase(tok, "Shift")) sc.mods |= ModShift;
            else if (eqIgnoreCase(tok, "Alt")) sc.mods |= ModAlt;
            else if (eqIgnoreCase(tok, "Super") || eqIgnoreCase(tok, "Meta") || eqIgnoreCase(tok, "Cmd") || eqIgnoreCase(tok, "Win")) sc.mods |= ModSuper;
            else {
                Key k = parseKeyToken(tok);
                if (k != Key::None) sc.key = k;
            }
        }
        if (plus == std::string_view::npos) break;
        pos = plus + 1;
    }
    return sc;
}

bool shortcutAllowedDuringText(Key key, u8 mods) {
    if (hasMod(mods, ModCtrl) || hasMod(mods, ModAlt) || hasMod(mods, ModSuper)) return true;
    if (key == Key::Escape || key == Key::Enter) return true;
    if (key >= Key::F1 && key <= Key::F12) return true;
    return false;
}

std::string Shortcut::toString() const {
    return formatShortcut(key, mods);
}

Shortcut Shortcut::fromString(Str spec) {
    return parseShortcut(spec);
}

void ShortcutMap::clear() {
    m_entries.clear();
}

void ShortcutMap::registerBinding(Id id, Shortcut chord, ShortcutScope scope, Str label, bool allowInText) {
    for (ShortcutEntry& e : m_entries) {
        if (e.id == id) {
            e.chord = chord;
            e.scope = scope;
            e.label.assign(label.data(), label.size());
            e.allowInText = allowInText;
            return;
        }
    }
    ShortcutEntry ne{};
    ne.id = id;
    ne.chord = chord;
    ne.scope = scope;
    ne.label.assign(label.data(), label.size());
    ne.allowInText = allowInText;
    m_entries.push_back(std::move(ne));
}

void ShortcutMap::removeBinding(Id id) {
    m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
        [id](const ShortcutEntry& e) { return e.id == id; }), m_entries.end());
}

const ShortcutEntry* ShortcutMap::find(Id id) const {
    for (const ShortcutEntry& e : m_entries) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

const ShortcutEntry* ShortcutMap::match(Key key, u8 mods, ShortcutScope activeScope, bool textFocused) const {
    const ShortcutEntry* best = nullptr;
    for (const ShortcutEntry& e : m_entries) {
        if (!e.chord.matches(key, mods)) continue;
        if (static_cast<u8>(e.scope) > static_cast<u8>(activeScope)) continue;
        if (textFocused && !e.allowInText && !shortcutAllowedDuringText(key, mods)) continue;
        if (!best || static_cast<u8>(e.scope) > static_cast<u8>(best->scope)) {
            best = &e;
        }
    }
    return best;
}

std::vector<ShortcutConflict> ShortcutMap::findConflicts() const {
    std::vector<ShortcutConflict> out;
    for (size_t i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].chord.empty()) continue;
        for (size_t j = i + 1; j < m_entries.size(); ++j) {
            if (m_entries[i].chord == m_entries[j].chord && m_entries[i].scope == m_entries[j].scope) {
                out.push_back({ m_entries[i].id, m_entries[j].id, m_entries[i].chord, m_entries[i].scope });
            }
        }
    }
    return out;
}

void Context::setShortcutScope(ShortcutScope scope) {
    m_impl->activeShortcutScope = scope;
}

ShortcutScope Context::shortcutScope() const {
    return m_impl->activeShortcutScope;
}

void Context::setTextInputFocused(bool focused) {
    m_impl->hasFocusedText = focused;
}

bool Context::isTextInputFocused() const {
    return m_impl->hasFocusedText;
}

void Context::consumeKey(Key key) {
    u32 idx = static_cast<u32>(key);
    if (idx < 128) m_impl->keyConsumedState[idx] = true;
}

bool Context::isKeyConsumed(Key key) const {
    u32 idx = static_cast<u32>(key);
    return idx < 128 ? m_impl->keyConsumedState[idx] : false;
}

bool Context::shortcut(Key key, u8 mods, ShortcutScope scope, bool allowInText) {
    ContextImpl& c = *m_impl;
    u32 idx = static_cast<u32>(key);
    if (idx >= 128 || !c.keyPressedState[idx] || c.keyConsumedState[idx]) return false;
    if (c.mods != mods) return false;
    if (static_cast<u8>(scope) > static_cast<u8>(c.activeShortcutScope)) return false;
    if (c.hasFocusedText && !allowInText && !shortcutAllowedDuringText(key, mods)) return false;
    c.keyConsumedState[idx] = true;
    return true;
}

bool Context::shortcut(const Shortcut& sc, ShortcutScope scope, bool allowInText) {
    return shortcut(sc.key, sc.mods, scope, allowInText);
}

bool Context::shortcut(Id id, const Shortcut& sc, ShortcutScope scope, bool allowInText) {
    m_impl->shortcutMap.registerBinding(id, sc, scope, {}, allowInText);
    return shortcutTriggered(id);
}

void Context::registerShortcut(Id id, const Shortcut& sc, ShortcutScope scope, Str label, bool allowInText) {
    m_impl->shortcutMap.registerBinding(id, sc, scope, label, allowInText);
}

bool Context::shortcutTriggered(Id id) {
    ContextImpl& c = *m_impl;
    const ShortcutEntry* e = c.shortcutMap.find(id);
    if (!e || e->chord.empty()) return false;
    u32 idx = static_cast<u32>(e->chord.key);
    if (idx >= 128 || !c.keyPressedState[idx] || c.keyConsumedState[idx]) return false;
    if (c.mods != e->chord.mods) return false;
    const ShortcutEntry* best = c.shortcutMap.match(e->chord.key, c.mods, c.activeShortcutScope, c.hasFocusedText);
    if (!best || best->id != id) return false;
    c.keyConsumedState[idx] = true;
    return true;
}

ShortcutMap& Context::shortcuts() {
    return m_impl->shortcutMap;
}

const ShortcutMap& Context::shortcuts() const {
    return m_impl->shortcutMap;
}

}
