#pragma once

#include "input.h"
#include "types.h"
#include <string>
#include <vector>

namespace laque {

enum class ShortcutScope : u8 {
    Global = 0,
    Window = 1,
    Panel = 2,
    Focused = 3,
};

struct Shortcut {
    Key key = Key::None;
    u8 mods = ModNone;

    constexpr bool empty() const { return key == Key::None; }
    constexpr bool operator==(const Shortcut& o) const { return key == o.key && mods == o.mods; }
    constexpr bool operator!=(const Shortcut& o) const { return !(*this == o); }
    constexpr bool matches(Key k, u8 m) const { return key != Key::None && key == k && mods == m; }
    std::string toString() const;
    static Shortcut fromString(Str spec);
};

struct ShortcutEntry {
    Id id = kNoId;
    Shortcut chord = {};
    ShortcutScope scope = ShortcutScope::Global;
    std::string label;
    bool allowInText = false;
};

struct ShortcutConflict {
    Id first = kNoId;
    Id second = kNoId;
    Shortcut chord = {};
    ShortcutScope scope = ShortcutScope::Global;
};

Str keyName(Key key);
std::string formatShortcut(Key key, u8 mods);
Shortcut parseShortcut(Str spec);
bool shortcutAllowedDuringText(Key key, u8 mods);

class ShortcutMap {
public:
    void clear();
    void registerBinding(Id id, Shortcut chord, ShortcutScope scope = ShortcutScope::Global,
        Str label = {}, bool allowInText = false);
    void removeBinding(Id id);
    const ShortcutEntry* find(Id id) const;
    const ShortcutEntry* match(Key key, u8 mods, ShortcutScope activeScope, bool textFocused) const;
    std::vector<ShortcutConflict> findConflicts() const;
    const std::vector<ShortcutEntry>& entries() const { return m_entries; }

private:
    std::vector<ShortcutEntry> m_entries;
};

}
