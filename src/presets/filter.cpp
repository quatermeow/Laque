#include <tools.h>
#include <algorithm>
#include <cctype>

namespace laque {

namespace {

std::string toLowerCopy(Str s) {
    std::string out(s.data(), s.size());
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

Str trimStr(Str s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

}

void TextFilter::set(Str q) {
    query.assign(q.data(), q.size());
    build();
}

void TextFilter::clear() {
    query.clear();
    includes.clear();
    excludes.clear();
}

void TextFilter::build() {
    includes.clear();
    excludes.clear();
    size_t pos = 0;
    while (pos <= query.size()) {
        size_t comma = query.find(',', pos);
        size_t end = comma == std::string::npos ? query.size() : comma;
        Str tok = trimStr(Str(query.data() + pos, end - pos));
        if (!tok.empty()) {
            if (tok[0] == '-' && tok.size() > 1) {
                excludes.push_back(toLowerCopy(tok.substr(1)));
            } else if (tok[0] != '-') {
                includes.push_back(toLowerCopy(tok));
            }
        }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
}

bool TextFilter::pass(Str text) const {
    if (includes.empty() && excludes.empty()) return true;
    std::string low = toLowerCopy(text);
    for (const std::string& ex : excludes) {
        if (low.find(ex) != std::string::npos) return false;
    }
    if (includes.empty()) return true;
    for (const std::string& inc : includes) {
        if (low.find(inc) != std::string::npos) return true;
    }
    return false;
}

bool TextFilter::draw(Context& ui, Id id, Str placeholder, f32 width) {
    InputExtStyle st{};
    st.placeholder = placeholder;
    st.icon = Icon::Search;
    st.h = 26.0f;
    st.fontSize = 12.0f;
    st.radius = 6.0f;
    st.w = width > 0.0f ? Size::px(width) : Size::grow();
    st.clearable = true;
    bool ch = inputEx(ui, id, query, st);
    if (ch) build();
    return ch;
}

bool TextFilter::draw(Context& ui, Str key, Str placeholder, f32 width) {
    return draw(ui, ui.makeId(key), placeholder, width);
}

bool dragSelect(Context& ui, Id id, Rect bounds, DragSelectState& state, Color tint) {
    state.finished = false;
    Vec2 m = ui.mousePos();
    if (ui.mouseClicked(MouseBtn::Left) && bounds.contains(m) && ui.hoveredId() == id) {
        state.active = true;
        state.start = m;
        state.current = m;
        state.lastRect = { m.x, m.y, 0.0f, 0.0f };
    }
    if (state.active) {
        state.current = {
            clampf(m.x, bounds.x, bounds.right()),
            clampf(m.y, bounds.y, bounds.bottom()),
        };
        f32 x0 = std::min(state.start.x, state.current.x);
        f32 y0 = std::min(state.start.y, state.current.y);
        f32 x1 = std::max(state.start.x, state.current.x);
        f32 y1 = std::max(state.start.y, state.current.y);
        state.lastRect = { x0, y0, x1 - x0, y1 - y0 };
        Color col = tint.visible() ? tint : ui.theme().accent;
        if (state.lastRect.w > 2.0f || state.lastRect.h > 2.0f) {
            ui.emitRect(state.lastRect, col.withAlpha(0.16f), Radius::all(3.0f),
                Border::all(1.0f, col.withAlpha(0.85f)), 4);
        }
        ui.requestRedraw();
        if (!ui.mouseDown(MouseBtn::Left)) {
            state.active = false;
            state.finished = true;
            return true;
        }
    }
    return false;
}

}
