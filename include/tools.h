#pragma once

#include "context.h"
#include "widgets.h"
#include <functional>
#include <string>
#include <vector>

namespace laque {

struct TextFilter {
    std::string query;
    std::vector<std::string> includes;
    std::vector<std::string> excludes;

    void set(Str q);
    void clear();
    void build();
    bool pass(Str text) const;
    bool active() const { return !includes.empty() || !excludes.empty(); }
    bool draw(Context& ui, Id id, Str placeholder = "Filter (-exclude, a,b)...", f32 width = 220.0f);
    bool draw(Context& ui, Str key, Str placeholder = "Filter (-exclude, a,b)...", f32 width = 220.0f);
};

struct DragSelectState {
    bool active = false;
    Vec2 start = {};
    Vec2 current = {};
    Rect lastRect = {};
    bool finished = false;
};

bool dragSelect(Context& ui, Id id, Rect bounds, DragSelectState& state, Color tint = Color::transparent());

enum class LogLevel : u8 {
    Info,
    Warn,
    Error,
};

struct LogEntry {
    LogLevel level = LogLevel::Info;
    std::string text;
};

struct LogBuffer {
    std::vector<LogEntry> entries;
    size_t maxEntries = 2000;
    bool autoScroll = true;
    bool scrollToBottomReq = false;
    TextFilter filter;
    bool showInfo = true;
    bool showWarn = true;
    bool showError = true;

    void push(LogLevel level, Str text);
    void info(Str text) { push(LogLevel::Info, text); }
    void warn(Str text) { push(LogLevel::Warn, text); }
    void error(Str text) { push(LogLevel::Error, text); }
    void clear();
};

void logView(Context& ui, Str key, LogBuffer& log, const Style& style = Style{}.grow());

struct TreeItem {
    Id id = kNoId;
    Str label = {};
    Icon icon = Icon::File;
    Color iconColor = Color::transparent();
    i32 parent = -1;
    bool isDir = false;
};

struct TreeState {
    std::vector<Id> expanded;
    std::vector<Id> selected;
    Id focusId = kNoId;
    Id dragId = kNoId;
    Id dropTarget = kNoId;
    i32 dropZone = 0;
    bool changed = false;
    bool reordered = false;
    Id lastMovedId = kNoId;
    Id lastTargetId = kNoId;

    bool isExpanded(Id id) const;
    void setExpanded(Id id, bool exp);
    bool isSelected(Id id) const;
    void selectOnly(Id id);
    void toggleSelect(Id id);
};

void treeView(Context& ui, Str key, Span<const TreeItem> items, TreeState& state,
    const Style& style = Style{}.grow(), f32 rowH = 24.0f);

struct TabBarItem {
    Id id = kNoId;
    std::string title;
    Icon icon = Icon::None;
    bool closable = true;
};

struct TabBarResult {
    bool changed = false;
    bool reordered = false;
    i32 closedIdx = -1;
};

TabBarResult tabBar(Context& ui, Str key, std::vector<TabBarItem>& items, i32& activeIdx, f32 height = 32.0f);

struct InputExtStyle {
    Str placeholder = {};
    Icon icon = Icon::None;
    f32 h = 32.0f;
    f32 fontSize = 13.0f;
    f32 radius = 7.0f;
    f32 padX = 10.0f;
    Size w = Size::grow();
    Color bg = Color::transparent();
    Color border = Color::transparent();
    bool password = false;
    bool readOnly = false;
    bool clearable = true;
    bool focusOnMount = false;
};

bool inputEx(Context& ui, Id id, std::string& text, const InputExtStyle& style = {});
bool inputEx(Context& ui, Str key, std::string& text, const InputExtStyle& style = {});
bool inputMultiline(Context& ui, Id id, std::string& text, const Style& style = Style{}.growW().height(110.0f),
    Str placeholder = {}, bool readOnly = false);
bool inputMultiline(Context& ui, Str key, std::string& text, const Style& style = Style{}.growW().height(110.0f),
    Str placeholder = {}, bool readOnly = false);

void richTooltip(Context& ui, Id id, Rect anchor, f32 delaySec, f32 maxWidth, const Context::Fn& body);
void richTooltip(Context& ui, Str key, Rect anchor, f32 delaySec, f32 maxWidth, const Context::Fn& body);
bool splitPaneReset(Context& ui, Id id, bool vertical, f32& value, f32 minV, f32 maxV, f32 defaultValue, f32 thickness = 5.0f);

struct PlotViewState {
    f32 xMin = 0.0f;
    f32 xMax = 1.0f;
    f32 yMin = 0.0f;
    f32 yMax = 1.0f;
    bool init = false;
    bool panning = false;
    Vec2 panStartMouse = {};
    f32 panStartXMin = 0.0f;
    f32 panStartXMax = 1.0f;
    f32 panStartYMin = 0.0f;
    f32 panStartYMax = 1.0f;

    void reset(f32 minY, f32 maxY);
};

struct PlotSeriesInfo {
    Str name = {};
    Span<const f32> values = {};
    Color color = Color::transparent();
    bool fill = true;
};

void plotLinesEx(Context& ui, Str key, Span<const PlotSeriesInfo> series, f32 defaultMinV, f32 defaultMaxV,
    PlotViewState& view, f32 height = 180.0f);
void histogram(Context& ui, Str key, Span<const f32> samples, i32 bins, f32 height = 150.0f,
    Color color = Color::transparent());
void heatmap(Context& ui, Str key, Span<const f32> values, i32 rows, i32 cols,
    f32 minV, f32 maxV, f32 height = 160.0f);

struct DateValue {
    i32 year = 2026;
    i32 month = 12;
    i32 day = 27;
};

bool calendar(Context& ui, Str key, DateValue& date, f32 width = 248.0f);
bool datePicker(Context& ui, Str key, DateValue& date, f32 width = 160.0f);
bool colorPalette(Context& ui, Str key, Color& selected, Span<const Color> swatches, f32 swatchSize = 22.0f, i32 cols = 6);
bool treeSelect(Context& ui, Str key, Id& selectedId, Span<const TreeItem> items, f32 width = 220.0f);

void metricsWindow(Context& ui, bool& open);
void styleEditor(Context& ui, bool& open);
void eventLogWindow(Context& ui, bool& open);

}
