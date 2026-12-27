#pragma once

#include "path.h"
#include "widgets.h"
#include <functional>
#include <string>
#include <vector>

namespace laque {

enum class AlertKind : u8 {
    Info,
    Success,
    Warn,
    Error,
};

struct ToastEntry {
    std::string title;
    std::string detail;
    Icon icon = Icon::Check;
    Color accent = Color::transparent();
    f32 life = 3.2f;
    f32 maxLife = 3.2f;
};

struct ToastManager {
    std::vector<ToastEntry> items;

    void push(Str title, Str detail = {}, Icon icon = Icon::Check, Color accent = Color::transparent(), f32 duration = 3.2f);
    void clear();
    void updateAndDraw(Context& ui);
};

Response card(Context& ui, const Style& style, const Context::Fn& children);
Response card(Context& ui, Str title, const Context::Fn& children, const Style& style = Style{}.padAll(18.0f).spaced(12.0f));
Response panel(Context& ui, Str title, const Context::Fn& children, const Context::Fn& trailing = {});
Response hstack(Context& ui, f32 gap, const Context::Fn& children, Align align = Align::Center);
Response vstack(Context& ui, f32 gap, const Context::Fn& children, Align align = Align::Start);
Response centerBox(Context& ui, const Context::Fn& children, const Style& extra = {});
void grid(Context& ui, i32 cols, f32 gap, i32 itemCount, const std::function<void(i32)>& itemFn);
void scopeId(Context& ui, Str key, const Context::Fn& fn);
void formRow(Context& ui, Str title, const Context::Fn& control, Str hint = {}, f32 labelW = 132.0f);

void h1(Context& ui, Str text, Color color = Color::transparent());
void h2(Context& ui, Str text, Color color = Color::transparent());
void label(Context& ui, Str text, Color color = Color::transparent());
void muted(Context& ui, Str text, bool wrap = false);
void mono(Context& ui, Str text, f32 size = 11.5f, Color color = Color::transparent());

void themeAccent(Context& ui, Color accent);
i32 fuzzyScore(Str pattern, Str text);

bool alert(Context& ui, Str key, AlertKind kind, Str title, Str detail = {}, bool closable = false);
i32 breadcrumbs(Context& ui, Str key, Span<const Str> items);
void stepper(Context& ui, Span<const Str> steps, i32 current);
bool chip(Context& ui, Str key, Str text, bool& selected, bool removable = false, bool* removed = nullptr);
void spinner(Context& ui, f32 size = 20.0f, Color color = Color::transparent(), f32 stroke = 2.2f);

struct TableColumn {
    Str title = {};
    f32 width = 140.0f;
    f32 grow = 0.0f;
    TextAlign align = TextAlign::Left;
    bool sortable = true;
};

struct TableState {
    i32 sortCol = -1;
    bool sortAsc = true;
    i32 selectedRow = -1;
    bool sortChanged = false;
    bool rowActivated = false;
    i32 frozenCols = 0;
    i32 resizingCol = -1;
    i32 draggingCol = -1;
    bool colMenuOpen = false;
    Vec2 colMenuPos = {};
    f32 resizeStartMouseX = 0.0f;
    f32 resizeStartW = 0.0f;
    std::vector<f32> widths;
    std::vector<i32> colOrder;
    std::vector<bool> hidden;
};

void table(Context& ui, Str key, Span<const TableColumn> cols, i32 rowCount, f32 rowH,
    const Style& style, TableState& state,
    const std::function<void(i32 row, i32 col, Rect cellRect)>& cellFn);

struct CommandItem {
    Str title = {};
    Str category = {};
    Str shortcut = {};
    Icon icon = Icon::Search;
    Color accent = Color::transparent();
};

struct CommandPaletteState {
    bool open = false;
    std::string query;
    i32 cursor = 0;
    bool focusReq = false;
};

i32 commandPalette(Context& ui, Str key, CommandPaletteState& state, Span<const CommandItem> items);

struct GraphPin {
    Id id = kNoId;
    Str name = {};
    Color color = Color::hex(0x5E9EFF);
    bool output = false;
};

struct GraphNode {
    Id id = kNoId;
    Str title = {};
    Str subtitle = {};
    Color headerColor = Color::hex(0x3B82F6);
    Vec2 pos = {};
    f32 width = 196.0f;
    std::vector<GraphPin> inputs;
    std::vector<GraphPin> outputs;
};

struct GraphLink {
    Id fromPin = kNoId;
    Id toPin = kNoId;
    Color color = Color::hex(0x5E9EFF);
};

struct NodeGraphState {
    Vec2 pan = { 40.0f, 36.0f };
    Id draggingNode = kNoId;
    Vec2 dragOffset = {};
    Id linkingFromPin = kNoId;
    bool linkingFromOutput = false;
    Color linkingColor = Color::hex(0x5E9EFF);
    Id selectedNode = kNoId;
    bool panning = false;
    Vec2 panStartMouse = {};
    Vec2 panStartVal = {};
    bool changed = false;
};

void nodeGraph(Context& ui, Str key, const Style& style, std::vector<GraphNode>& nodes,
    std::vector<GraphLink>& links, NodeGraphState& state);

bool curveEditor(Context& ui, Str key, Vec2& p1, Vec2& p2, f32 height = 160.0f, Color lineCol = Color::transparent());

struct PlotSeries {
    Str name = {};
    Span<const f32> values = {};
    Color color = Color::transparent();
    bool fill = true;
};

void plotLines(Context& ui, Str key, Span<const PlotSeries> series, f32 minV, f32 maxV, f32 height = 156.0f);
void barChart(Context& ui, Str key, Span<const f32> values, Span<const Str> labels, f32 maxV, f32 height = 148.0f, Color color = Color::transparent());
void gauge(Context& ui, Str key, f32 value01, Str title, Str readout, f32 size = 128.0f, Color color = Color::transparent());

struct DonutSlice {
    Str label = {};
    f32 value = 0.0f;
    Color color = Color::transparent();
};

void donutChart(Context& ui, Str key, Span<const DonutSlice> slices, f32 size = 128.0f, Str centerText = {});
bool rangeSlider(Context& ui, Str key, f32& lo, f32& hi, f32 minV, f32 maxV, f32 width = 220.0f);
bool knob(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 size = 54.0f, Str title = {}, const char* fmt = "%.2f");
void liveInspector(Context& ui, bool& open);

}
