#include "capi/internal.h"
#include <cstring>
#include <vector>

using namespace laque::capi;

extern "C" {

void lqBeginBox(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, toStyle(style));
}
void lqBeginRow(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.dir = laque::Dir::Row;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginCol(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.dir = laque::Dir::Col;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginGrid(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.layout = laque::LayoutMode::Grid;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginScroll(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.scrollY = true; s.clip = true;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqEnd(LqContext* ui) { if (ui) reinterpret_cast<laque::Context*>(ui)->endNode(); }
void lqSpacer(LqContext* ui, float weight) { if (ui) reinterpret_cast<laque::Context*>(ui)->spacer(weight); }
void lqDivider(LqContext* ui, int32_t vertical, float thickness) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->divider(vertical != 0, thickness);
}

void lqText(LqContext* ui, const char* text, const LqTextStyle* style) {
    if (ui && text) reinterpret_cast<laque::Context*>(ui)->text(cstr(text), toTextStyle(style));
}
LqResponse lqButton(LqContext* ui, const char* label, int32_t variant) {
    if (!ui || !label) return {};
    laque::ButtonStyle bs{};
    bs.variant = static_cast<laque::BtnVariant>(variant >= 0 && variant <= 4 ? variant : 0);
    return fromResp(laque::button(*reinterpret_cast<laque::Context*>(ui), cstr(label), bs));
}
LqResponse lqIconButton(LqContext* ui, const char* key, uint16_t icon, float size, int32_t active) {
    if (!ui || !key) return {};
    return fromResp(laque::iconButton(*reinterpret_cast<laque::Context*>(ui), cstr(key),
        static_cast<laque::Icon>(icon), size > 0.0f ? size : 28.0f, 15.0f, active != 0));
}
int32_t lqToggle(LqContext* ui, const char* label, int32_t* value) {
    if (!ui || !label || !value) return 0;
    bool b = *value != 0;
    bool ch = laque::toggle(*reinterpret_cast<laque::Context*>(ui), cstr(label), b);
    *value = b ? 1 : 0;
    return ch ? 1 : 0;
}
int32_t lqCheckbox(LqContext* ui, const char* label, int32_t* value) {
    if (!ui || !label || !value) return 0;
    bool b = *value != 0;
    bool ch = laque::checkbox(*reinterpret_cast<laque::Context*>(ui), cstr(label), b);
    *value = b ? 1 : 0;
    return ch ? 1 : 0;
}
int32_t lqSlider(LqContext* ui, const char* key, float* value, float minV, float maxV, float width) {
    if (!ui || !key || !value) return 0;
    return laque::slider(*reinterpret_cast<laque::Context*>(ui), cstr(key), *value, minV, maxV, width) ? 1 : 0;
}
int32_t lqRangeSlider(LqContext* ui, const char* key, float* lo, float* hi, float minV, float maxV, float width) {
    if (!ui || !key || !lo || !hi) return 0;
    return laque::rangeSlider(*reinterpret_cast<laque::Context*>(ui), cstr(key), *lo, *hi, minV, maxV, width) ? 1 : 0;
}
void lqProgressBar(LqContext* ui, float value01, float height, LqColor color) {
    if (ui) laque::progressBar(*reinterpret_cast<laque::Context*>(ui), value01, height, toCol(color));
}
int32_t lqInput(LqContext* ui, const char* key, char* buf, size_t cap, const char* placeholder, float width) {
    if (!ui || !key || !buf || cap == 0) return 0;
    buf[cap - 1] = '\0';
    std::string s(buf);
    laque::InputStyle is{};
    if (placeholder) is.placeholder = cstr(placeholder);
    if (width > 0.0f) is.w = laque::Size::px(width);
    bool ch = laque::input(*reinterpret_cast<laque::Context*>(ui), cstr(key), s, is);
    if (ch) {
        size_t n = s.size() < cap - 1 ? s.size() : cap - 1;
        std::memcpy(buf, s.data(), n);
        buf[n] = '\0';
    }
    return ch ? 1 : 0;
}
int32_t lqCombo(LqContext* ui, const char* key, int32_t* selected, const char* const* items, int32_t count, float height) {
    if (!ui || !key || !selected || !items || count <= 0) return 0;
    std::vector<laque::Str> list;
    list.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) list.push_back(cstr(items[i]));
    return laque::combo(*reinterpret_cast<laque::Context*>(ui), cstr(key), *selected,
        { list.data(), static_cast<laque::u32>(list.size()) }, height > 0.0f ? height : 26.0f) ? 1 : 0;
}
int32_t lqSegmented(LqContext* ui, const char* key, int32_t* selected, const char* const* items, int32_t count, float height) {
    if (!ui || !key || !selected || !items || count <= 0) return 0;
    std::vector<laque::Str> list;
    list.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) list.push_back(cstr(items[i]));
    return laque::segmented(*reinterpret_cast<laque::Context*>(ui), cstr(key), *selected,
        { list.data(), static_cast<laque::u32>(list.size()) }, height > 0.0f ? height : 26.0f) ? 1 : 0;
}
void lqBadge(LqContext* ui, const char* label, LqColor bg, LqColor fg) {
    if (!ui || !label) return;
    laque::BadgeStyle bs{};
    bs.bg = toCol(bg); bs.fg = toCol(fg);
    laque::badge(*reinterpret_cast<laque::Context*>(ui), cstr(label), bs);
}
void lqSpinner(LqContext* ui, float size, LqColor color, float stroke) {
    if (ui) laque::spinner(*reinterpret_cast<laque::Context*>(ui), size > 0.0f ? size : 20.0f, toCol(color), stroke > 0.0f ? stroke : 2.2f);
}
int32_t lqAlert(LqContext* ui, const char* key, int32_t kind, const char* title, const char* detail, int32_t closable) {
    if (!ui || !key || !title) return 0;
    auto ak = static_cast<laque::AlertKind>(kind >= 0 && kind <= 3 ? kind : 0);
    return laque::alert(*reinterpret_cast<laque::Context*>(ui), cstr(key), ak, cstr(title), cstr(detail), closable != 0) ? 1 : 0;
}
int32_t lqChip(LqContext* ui, const char* key, const char* text, int32_t* selected) {
    if (!ui || !key || !text || !selected) return 0;
    bool b = *selected != 0;
    bool ch = laque::chip(*reinterpret_cast<laque::Context*>(ui), cstr(key), cstr(text), b);
    *selected = b ? 1 : 0;
    return ch ? 1 : 0;
}

}
