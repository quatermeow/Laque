#pragma once

#include "context.h"
#include <string>

namespace laque {

enum class BtnVariant : u8 {
    Ghost,
    Secondary,
    Primary,
    Danger,
    Outline,
};

struct ButtonStyle {
    BtnVariant variant = BtnVariant::Secondary;
    Icon icon = Icon::None;
    Icon trailingIcon = Icon::None;
    f32 h = 32.0f;
    f32 fontSize = 13.0f;
    f32 iconSize = 15.0f;
    f32 padX = 12.0f;
    f32 gap = 6.0f;
    f32 radius = 7.0f;
    Size w = Size::fit();
    Align align = Align::Center;
    Justify justify = Justify::Center;
    Weight weight = Weight::Medium;
    bool active = false;
    bool disabled = false;
    Color customBg = Color::transparent();
    Color customFg = Color::transparent();
};

struct BadgeStyle {
    Color bg = Color::transparent();
    Color fg = Color::transparent();
    Color border = Color::transparent();
    f32 fontSize = 11.0f;
    f32 padX = 7.0f;
    f32 padY = 2.0f;
    f32 radius = 999.0f;
};

struct TabStyle {
    Icon icon = Icon::None;
    Color iconColor = Color::transparent();
    bool active = false;
    bool modified = false;
    bool closable = true;
    f32 h = 34.0f;
    f32 fontSize = 12.5f;
};

struct TabResult {
    bool clicked = false;
    bool closed = false;
};

struct TreeRowStyle {
    i32 depth = 0;
    bool isDir = false;
    bool expanded = false;
    bool selected = false;
    Icon icon = Icon::File;
    Color iconColor = Color::transparent();
    Str badge = {};
    Color badgeColor = Color::transparent();
    f32 h = 24.0f;
};

struct InputStyle {
    Str placeholder = {};
    Icon icon = Icon::None;
    f32 h = 32.0f;
    f32 fontSize = 13.0f;
    f32 radius = 7.0f;
    f32 padX = 10.0f;
    Size w = Size::grow();
    Color bg = Color::transparent();
    Color border = Color::transparent();
    bool focusOnMount = false;
};

struct ToastStyle {
    Icon icon = Icon::Check;
    Color accent = Color::transparent();
    f32 progress = 1.0f;
};

struct ToggleStyle {
    f32 w = 34.0f;
    f32 h = 18.0f;
    f32 knobPad = 2.0f;
    Color activeBg = Color::transparent();
    Color trackBg = Color::transparent();
    Color activeKnob = Color::transparent();
    Color idleKnob = Color::transparent();
    Color border = Color::transparent();
    bool showBorder = true;
};

struct SliderStyle {
    f32 w = 180.0f;
    f32 trackH = 4.0f;
    f32 knobSize = 14.0f;
    Color fill = Color::transparent();
    Color track = Color::transparent();
    Color knob = Color::transparent();
    bool knobBorder = true;
};

struct ComboStyle {
    f32 h = 26.0f;
    f32 radius = 5.0f;
    f32 padX = 9.0f;
    f32 fontSize = 12.0f;
    Weight weight = Weight::Regular;
    Color bg = Color::transparent();
    Color hoverBg = Color::transparent();
    Color border = Color::transparent();
    Color text = Color::transparent();
    Color caretColor = Color::transparent();
    Color popBg = Color::transparent();
    Icon closedIcon = Icon::ChevronRight;
    Icon openIcon = Icon::ChevronDown;
    f32 iconSize = 11.0f;
    bool showBorder = true;

    ComboStyle& height(f32 v) { h = v; return *this; }
    ComboStyle& round(f32 v) { radius = v; return *this; }
    ComboStyle& fill(Color c) { bg = c; return *this; }
    ComboStyle& hover(Color c) { hoverBg = c; return *this; }
    ComboStyle& bdr(Color c) { border = c; showBorder = c.visible(); return *this; }
    ComboStyle& fg(Color c) { text = c; return *this; }
    ComboStyle& caret(Color c, Icon closed = Icon::CaretLeft, Icon open = Icon::CaretDown, f32 sz = 10.0f) {
        caretColor = c; closedIcon = closed; openIcon = open; iconSize = sz; return *this;
    }
    ComboStyle& popupBg(Color c) { popBg = c; return *this; }
    ComboStyle& wt(Weight w) { weight = w; return *this; }
    ComboStyle& sz(f32 v) { fontSize = v; return *this; }
};

struct DragStyle {
    f32 h = 24.0f;
    f32 radius = 5.0f;
    f32 padX = 7.0f;
    f32 fontSize = 11.5f;
    Weight weight = Weight::Regular;
    Color bg = Color::transparent();
    Color border = Color::transparent();
    Color text = Color::transparent();
    bool centered = false;
    bool mono = true;
    bool showBorder = true;

    DragStyle& height(f32 v) { h = v; return *this; }
    DragStyle& round(f32 v) { radius = v; return *this; }
    DragStyle& fill(Color c) { bg = c; return *this; }
    DragStyle& bdr(Color c) { border = c; showBorder = c.visible(); return *this; }
    DragStyle& fg(Color c) { text = c; return *this; }
    DragStyle& center(bool v = true) { centered = v; return *this; }
    DragStyle& wt(Weight w) { weight = w; return *this; }
    DragStyle& sz(f32 v) { fontSize = v; return *this; }
    DragStyle& useMono(bool v) { mono = v; return *this; }
};

struct BannerStyle {
    f32 h = 28.0f;
    f32 radius = 6.0f;
    f32 padX = 12.0f;
    f32 gap = 3.0f;
    f32 fontSize = 12.5f;
    Color activeBg = Color::transparent();
    Color idleBg = Color::transparent();
    Color activeFg = Color::transparent();
    Color idleFg = Color::transparent();
    Icon openIcon = Icon::CaretDown;
    Icon closedIcon = Icon::CaretLeft;
    f32 iconSize = 10.0f;
};

Response button(Context& ui, Id id, Str label, const ButtonStyle& style = {});
Response button(Context& ui, Str label, const ButtonStyle& style = {});
Response iconButton(Context& ui, Id id, Icon glyph, f32 size = 28.0f, f32 iconSize = 15.0f, bool active = false, Color fg = Color::transparent(), f32 radius = 6.0f);
Response iconButton(Context& ui, Str key, Icon glyph, f32 size = 28.0f, f32 iconSize = 15.0f, bool active = false, Color fg = Color::transparent(), f32 radius = 6.0f);

void badge(Context& ui, Str label, const BadgeStyle& style = {});
void kbd(Context& ui, Str shortcut);

bool toggle(Context& ui, Id id, bool& value, Str label = {}, const ToggleStyle& style = {});
bool checkbox(Context& ui, Id id, bool& value, Str label = {});
bool slider(Context& ui, Id id, f32& value, f32 minV, f32 maxV, f32 width = 180.0f, const SliderStyle& style = {});
void progressBar(Context& ui, f32 value, f32 height = 6.0f, Color fill = Color::transparent());

TabResult tab(Context& ui, Id id, Str label, const TabStyle& style = {});
Response treeRow(Context& ui, Id id, Str label, const TreeRowStyle& style = {});
bool splitPane(Context& ui, Id id, bool vertical, f32& value, f32 minV, f32 maxV, f32 thickness = 5.0f);

bool input(Context& ui, Id id, std::string& text, const InputStyle& style = {});
void tooltip(Context& ui, Str text, Rect anchor);
void toast(Context& ui, Str title, Str detail, const ToastStyle& style = {});

bool toggle(Context& ui, Str label, bool& value);
bool toggle(Context& ui, Str label, bool& value, const ToggleStyle& style);
bool checkbox(Context& ui, Str label, bool& value);
bool slider(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 width = 180.0f);
bool slider(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 width, const SliderStyle& style);
bool input(Context& ui, Str key, std::string& text, const InputStyle& style = {});

bool section(Context& ui, Id id, Str title, bool& open, const Context::Fn& body, const Context::Fn& trailing = {});
bool section(Context& ui, Str title, bool& open, const Context::Fn& body, const Context::Fn& trailing = {});
void prop(Context& ui, Str label, const Context::Fn& control, f32 labelW = 86.0f);
void separatorText(Context& ui, Str label);

bool dragFloat(Context& ui, Id id, f32& value, f32 speed = 0.05f, f32 minV = 0.0f, f32 maxV = 0.0f, const char* fmt = "%.2f", Str prefix = {}, Color prefixColor = Color::transparent());
bool dragFloat(Context& ui, Id id, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt, const DragStyle& style);
bool dragFloat(Context& ui, Str key, f32& value, f32 speed = 0.05f, f32 minV = 0.0f, f32 maxV = 0.0f, const char* fmt = "%.2f");
bool dragInt(Context& ui, Id id, i32& value, f32 speed = 0.25f, i32 minV = 0, i32 maxV = 0, Str prefix = {}, Color prefixColor = Color::transparent());
bool dragVec3(Context& ui, Id id, Vec3& value, f32 speed = 0.05f, const char* fmt = "%.2f", bool colorAxes = false);
bool dragVec3(Context& ui, Str key, Vec3& value, f32 speed = 0.05f, const char* fmt = "%.2f", bool colorAxes = false);

bool segmented(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height = 26.0f);
bool segmented(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height = 26.0f);

bool combo(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height = 26.0f);
bool combo(Context& ui, Id id, i32& selected, Span<const Str> items, const ComboStyle& style);
bool combo(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height = 26.0f);
bool multiCombo(Context& ui, Id id, bool* selected, Span<const Str> items, f32 height = 26.0f);
bool multiCombo(Context& ui, Id id, bool* selected, Span<const Str> items, const ComboStyle& style);
bool bannerSection(Context& ui, Id id, Str title, bool& open, Color activeBg, Color idleBg, Color fg, const Context::Fn& body, f32 h = 28.0f, f32 radius = 6.0f);
bool bannerSection(Context& ui, Id id, Str title, bool& open, const BannerStyle& style, const Context::Fn& body);
bool colorPicker(Context& ui, Id id, Color& color, bool showAlpha = false);
bool colorPicker(Context& ui, Str key, Color& color, bool showAlpha = false);
bool colorEdit(Context& ui, Id id, Color& color, bool showAlpha = false);
bool colorEdit(Context& ui, Str key, Color& color, bool showAlpha = false);

void menuBar(Context& ui, const Context::Fn& items);
void menuTrigger(Context& ui, Id id, Str label, bool& open, const Context::Fn& items);
bool menuItem(Context& ui, Str label, Str shortcut = {}, Icon icon = Icon::None, bool danger = false);
void menuSeparator(Context& ui);
void contextMenu(Context& ui, Id id, bool& open, Vec2 pos, const Context::Fn& items);

void sparkline(Context& ui, Span<const f32> values, f32 minV, f32 maxV, f32 height = 42.0f, Color stroke = Color::transparent(), Color fill = Color::transparent());

struct ToastItem {
    Str title = {};
    Str detail = {};
    Icon icon = Icon::Check;
    Color accent = Color::transparent();
    f32 progress = 1.0f;
};

bool combo(Context& ui, Str key, i32& selected, Span<const Str> items, const ComboStyle& style);
bool multiCombo(Context& ui, Str key, bool* selected, Span<const Str> items, const ComboStyle& style);
bool bannerSection(Context& ui, Str title, bool& open, const BannerStyle& style, const Context::Fn& body);
bool dragFloat(Context& ui, Str key, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt, const DragStyle& style);
bool modal(Context& ui, Str title, bool& open, const Context::Fn& body, f32 width = 440.0f);
bool drawer(Context& ui, Str title, bool& open, bool rightSide, const Context::Fn& body, f32 width = 320.0f);
bool keybind(Context& ui, Id id, Key& key, u8& mods, Str label = {});
bool keybind(Context& ui, Str label, Key& key, u8& mods);
void toastStack(Context& ui, Span<const ToastItem> items);

}
