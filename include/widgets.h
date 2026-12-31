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
    f32 radius = -1.0f;
    f32 knobRadius = -1.0f;
    f32 knobRingWidth = 0.0f;
    Color activeBg = Color::transparent();
    Color trackBg = Color::transparent();
    Color activeKnob = Color::transparent();
    Color idleKnob = Color::transparent();
    Color knobRingColor = Color::transparent();
    Color border = Color::transparent();
    bool showBorder = true;
};

struct SliderStyle {
    f32 w = 180.0f;
    f32 trackH = 4.0f;
    f32 knobSize = 14.0f;
    f32 radius = -1.0f;
    i32 steps = 0;
    bool dotMode = false;
    f32 dotSize = 5.0f;
    bool showFill = true;
    Color fill = Color::transparent();
    Color track = Color::transparent();
    Color knob = Color::transparent();
    Color activeDotColor = Color::transparent();
    Color idleDotColor = Color::transparent();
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
bool splitPane(Context& ui, Id id, bool vertical, f32& value, f32 minV, f32 maxV, f32 thickness = 5.0f, bool invert = false);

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
struct PopupOpts {
    f32 width = 220.0f;
    f32 estHeight = 180.0f;
    f32 gap = 6.0f;
    u8 layer = 4;
    bool flipUp = true;
    bool closeOnOutside = true;
    bool closeOnEsc = true;
    Color bg = Color::transparent();
    Color border = Color::transparent();
    f32 radius = 8.0f;
    f32 pad = 8.0f;
};

void popup(Context& ui, Id id, Rect anchor, bool& open, const PopupOpts& opts, const Context::Fn& body);
void popup(Context& ui, Str key, Rect anchor, bool& open, const PopupOpts& opts, const Context::Fn& body);

struct ColorPickerStyle {
    f32 width = 228.0f;
    f32 svHeight = 0.0f;
    f32 barThickness = 18.0f;
    f32 gap = 8.0f;
    f32 radius = 6.0f;
    f32 cursorRadius = 6.0f;
    f32 cursorThickness = 2.0f;
    bool showAlpha = false;
    bool showHue = true;
    bool showModes = true;
    bool showInputs = true;
    bool showCompare = false;
    bool showSwatches = false;
    Span<const Color> swatches = {};
    bool compact = false;
    bool verticalHue = true;
    Color border = Color::transparent();
    Color cursorOuter = Color::white();
    Color cursorInner = Color::black(0.75f);
    Color bg = Color::transparent();
};

bool colorPicker(Context& ui, Id id, Color& color, bool showAlpha = false, bool compact = false, f32 width = 228.0f);
bool colorPicker(Context& ui, Str key, Color& color, bool showAlpha = false, bool compact = false, f32 width = 228.0f);
bool colorPicker(Context& ui, Id id, Color& color, const ColorPickerStyle& style);
bool colorPicker(Context& ui, Str key, Color& color, const ColorPickerStyle& style);
bool colorEdit(Context& ui, Id id, Color& color, bool showAlpha = false);
bool colorEdit(Context& ui, Str key, Color& color, bool showAlpha = false);
bool colorEdit(Context& ui, Id id, Color& color, const ColorPickerStyle& style);
bool colorEdit(Context& ui, Str key, Color& color, const ColorPickerStyle& style);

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

struct WindowState {
    Rect rect = { 80.0f, 80.0f, 280.0f, 240.0f };
    bool open = true;
    bool collapsed = false;
    u8 layer = 2;
};

struct WindowOpts {
    Str title = "Window";
    Icon icon = Icon::None;
    bool movable = true;
    bool resizable = true;
    bool collapsible = true;
    bool closable = true;
    bool showTitlebar = true;
    bool useGlass = false;
    BlurStyle glass = BlurStyle::darkGlass(18.0f);
    bool useGlow = false;
    GlowStyle glow = {};
    Vec2 minSize = { 160.0f, 96.0f };
    Vec2 maxSize = { 1600.0f, 1200.0f };
    f32 radius = 10.0f;
    Color bg = Color::transparent();
    Color border = Color::transparent();
};

bool floatingWindow(Context& ui, Id id, WindowState& state, const WindowOpts& opts, const Context::Fn& body);
bool floatingWindow(Context& ui, Str key, WindowState& state, const WindowOpts& opts, const Context::Fn& body);

Response animatedIcon(Context& ui, Id id, Icon glyph, f32 size, Color color, IconAnim anim = IconAnim::Pop, bool hoverGlow = false);
Response animatedIcon(Context& ui, Str key, Icon glyph, f32 size, Color color, IconAnim anim = IconAnim::Pop, bool hoverGlow = false);
Response animatedIconButton(Context& ui, Id id, Icon glyph, f32 btnSize = 30.0f, f32 iconSize = 15.0f, IconAnim anim = IconAnim::Spin, bool active = false, Color fg = Color::transparent(), f32 radius = 7.0f);
Response animatedIconButton(Context& ui, Str key, Icon glyph, f32 btnSize = 30.0f, f32 iconSize = 15.0f, IconAnim anim = IconAnim::Spin, bool active = false, Color fg = Color::transparent(), f32 radius = 7.0f);

bool selectable(Context& ui, Id id, bool& selected, Str label, f32 height = 24.0f, Icon icon = Icon::None);
bool selectable(Context& ui, Str key, bool& selected, Str label, f32 height = 24.0f, Icon icon = Icon::None);
bool radioButton(Context& ui, Id id, bool active, Str label);
bool radioGroup(Context& ui, Id id, i32& selected, Span<const Str> items, bool horizontal = false);
bool radioGroup(Context& ui, Str key, i32& selected, Span<const Str> items, bool horizontal = false);
bool listBox(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height = 140.0f, Str filter = {});
bool listBox(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height = 140.0f, Str filter = {});
bool collapsingHeader(Context& ui, Id id, Str title, bool& open, const Context::Fn& body);
bool collapsingHeader(Context& ui, Str title, bool& open, const Context::Fn& body);
bool sliderInt(Context& ui, Id id, i32& value, i32 minV, i32 maxV, f32 width = 180.0f, const SliderStyle& style = {});
bool sliderInt(Context& ui, Str key, i32& value, i32 minV, i32 maxV, f32 width = 180.0f, const SliderStyle& style = {});
bool sliderAngle(Context& ui, Id id, f32& deg, f32 minDeg = -180.0f, f32 maxDeg = 180.0f, f32 width = 180.0f);
bool sliderAngle(Context& ui, Str key, f32& deg, f32 minDeg = -180.0f, f32 maxDeg = 180.0f, f32 width = 180.0f);
bool sliderVec2(Context& ui, Id id, Vec2& value, f32 minV, f32 maxV);
bool sliderVec2(Context& ui, Str key, Vec2& value, f32 minV, f32 maxV);
bool inputInt(Context& ui, Id id, i32& value, i32 step = 1);
bool inputInt(Context& ui, Str key, i32& value, i32 step = 1);
bool inputFloat(Context& ui, Id id, f32& value, f32 step = 0.1f, const char* fmt = "%.2f");
bool inputFloat(Context& ui, Str key, f32& value, f32 step = 0.1f, const char* fmt = "%.2f");
void bulletText(Context& ui, Str text);
bool textLink(Context& ui, Id id, Str label);
bool textLink(Context& ui, Str label);
void helpMarker(Context& ui, Str tipText);
void flowGrid(Context& ui, f32 minColW, f32 gap, i32 count, const std::function<void(i32)>& itemFn);

struct ListClipper {
    i32 count = 0;
    i32 first = 0;
    i32 last = 0;
    f32 itemHeight = 24.0f;
    f32 padTop = 0.0f;
    f32 padBottom = 0.0f;

    void begin(i32 totalCount, f32 rowH, f32 scrollY, f32 viewH, i32 overscan = 2) {
        count = totalCount > 0 ? totalCount : 0;
        itemHeight = rowH > 1.0f ? rowH : 1.0f;
        if (count == 0) { first = 0; last = 0; padTop = 0.0f; padBottom = 0.0f; return; }
        i32 f = static_cast<i32>(scrollY / itemHeight) - overscan;
        if (f < 0) f = 0;
        i32 l = static_cast<i32>((scrollY + viewH) / itemHeight) + 1 + overscan;
        if (l > count) l = count;
        if (l < f) l = f;
        first = f;
        last = l;
        padTop = static_cast<f32>(first) * itemHeight;
        padBottom = static_cast<f32>(count - last) * itemHeight;
    }

    template <typename Fn>
    void each(Context& ui, Fn&& rowFn) const {
        if (padTop > 0.5f) ui.box(Style{}.height(padTop));
        for (i32 i = first; i < last; ++i) rowFn(i);
        if (padBottom > 0.5f) ui.box(Style{}.height(padBottom));
    }
};

}
