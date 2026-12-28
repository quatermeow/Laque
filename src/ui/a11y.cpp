#include "ui/internal.h"
#include <cstdio>

namespace laque {

namespace {

void appendJsonStr(std::string& out, Str s) {
    out.push_back('"');
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(s[i]);
        if (ch == '"' || ch == '\\') { out.push_back('\\'); out.push_back(static_cast<char>(ch)); }
        else if (ch == '\n') out.append("\\n");
        else if (ch == '\r') out.append("\\r");
        else if (ch == '\t') out.append("\\t");
        else if (ch < 32) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", ch);
            out.append(buf);
        } else {
            out.push_back(static_cast<char>(ch));
        }
    }
    out.push_back('"');
}

u32 decodeUtf8One(const char*& p, const char* end) {
    unsigned char b0 = static_cast<unsigned char>(*p++);
    if (b0 < 0x80) return b0;
    if ((b0 & 0xE0) == 0xC0 && p < end) {
        unsigned char b1 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
    }
    if ((b0 & 0xF0) == 0xE0 && p + 1 < end) {
        unsigned char b1 = static_cast<unsigned char>(*p++);
        unsigned char b2 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
    }
    if ((b0 & 0xF8) == 0xF0 && p + 2 < end) {
        unsigned char b1 = static_cast<unsigned char>(*p++);
        unsigned char b2 = static_cast<unsigned char>(*p++);
        unsigned char b3 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
    }
    return b0;
}

}

void Context::setA11yEnabled(bool enabled) {
    m_impl->a11yEnabledFlag = enabled;
    if (!enabled) {
        m_impl->a11yFrame.clear();
        m_impl->a11yPrev.clear();
        m_impl->a11yNames.clear();
        m_impl->a11yValues.clear();
        m_impl->a11yPrevNames.clear();
        m_impl->a11yPrevValues.clear();
    }
}

bool Context::a11yEnabled() const {
    return m_impl->a11yEnabledFlag || (m_impl->platform && m_impl->platform->accessibilityRequested());
}

void Context::setA11y(Id id, A11yRole role, Str name, Str value, bool checked, bool hasChecked, bool disabled) {
    if (!a11yEnabled() || id == kNoId || role == A11yRole::None) return;
    ContextImpl& c = *m_impl;
    c.a11yNames.emplace_back(name.data(), name.size());
    c.a11yValues.emplace_back(value.data(), value.size());
    A11yNode node{};
    node.id = id;
    node.role = role;
    node.name = c.a11yNames.back();
    node.value = c.a11yValues.back();
    node.focused = (c.focusedId == id);
    node.checked = checked;
    node.hasChecked = hasChecked;
    node.disabled = disabled || isDisabled();
    c.a11yFrame.push_back(node);
}

Span<const A11yNode> Context::a11yNodes() const {
    const auto& src = m_impl->a11yPrev;
    return { src.data(), static_cast<u32>(src.size()) };
}

bool Context::findA11yNode(Id id, A11yNode& out) const {
    for (const A11yNode& n : m_impl->a11yPrev) {
        if (n.id == id) {
            out = n;
            return true;
        }
    }
    return false;
}

bool Context::a11yFocusedNode(A11yNode& out) const {
    for (const A11yNode& n : m_impl->a11yPrev) {
        if (n.focused) {
            out = n;
            return true;
        }
    }
    return false;
}

void finalizeAccessibility(ContextImpl& ctx) {
    bool active = ctx.a11yEnabledFlag || (ctx.platform && ctx.platform->accessibilityRequested());
    if (!active) {
        ctx.a11yFrame.clear();
        ctx.a11yPrev.clear();
        ctx.a11yNames.clear();
        ctx.a11yValues.clear();
        ctx.a11yPrevNames.clear();
        ctx.a11yPrevValues.clear();
        return;
    }
    for (A11yNode& n : ctx.a11yFrame) {
        if (const WidgetState* ws = ctx.states.find(n.id)) {
            n.rect = ws->rect;
            n.parent = ws->scrollParent;
        }
        n.focused = (ctx.focusedId == n.id);
    }
    ctx.a11yPrev.swap(ctx.a11yFrame);
    ctx.a11yPrevNames.swap(ctx.a11yNames);
    ctx.a11yPrevValues.swap(ctx.a11yValues);
    if (ctx.platform) {
        ctx.platform->updateAccessibility({ ctx.a11yPrev.data(), static_cast<u32>(ctx.a11yPrev.size()) });
    }
}

void Context::dumpA11yJson(std::string& out) const {
    const ContextImpl& c = *m_impl;
    out.clear();
    out.reserve(c.a11yPrev.size() * 140 + 160);
    char hdr[192];
    std::snprintf(hdr, sizeof(hdr),
        "{\"viewport\":[%.1f,%.1f],\"dpi\":%.2f,\"nodes\":%u,\"dupIds\":%u,\"items\":[",
        c.viewW, c.viewH, c.dpi, c.stats.nodes, c.stats.dupIds);
    out.append(hdr);
    for (size_t i = 0; i < c.a11yPrev.size(); ++i) {
        const A11yNode& n = c.a11yPrev[i];
        if (i > 0) out.push_back(',');
        char num[160];
        std::snprintf(num, sizeof(num),
            "{\"id\":%llu,\"parent\":%llu,\"role\":",
            static_cast<unsigned long long>(n.id),
            static_cast<unsigned long long>(n.parent));
        out.append(num);
        appendJsonStr(out, a11yRoleName(n.role));
        out.append(",\"name\":");
        appendJsonStr(out, n.name);
        out.append(",\"value\":");
        appendJsonStr(out, n.value);
        std::snprintf(num, sizeof(num),
            ",\"rect\":[%.1f,%.1f,%.1f,%.1f],\"focused\":%s,\"checked\":%s,\"disabled\":%s}",
            n.rect.x, n.rect.y, n.rect.w, n.rect.h,
            n.focused ? "true" : "false",
            n.checked ? "true" : "false",
            n.disabled ? "true" : "false");
        out.append(num);
    }
    out.append("]}");
}

void Context::injectClick(Id id) {
    ContextImpl& c = *m_impl;
    Rect r{};
    if (const WidgetState* ws = c.states.find(id)) {
        r = ws->rect;
    } else {
        for (const A11yNode& n : c.a11yPrev) {
            if (n.id == id) { r = n.rect; break; }
        }
    }
    if (r.empty()) return;
    Event down{};
    down.kind = EventKind::MouseDown;
    down.x = r.cx(); down.y = r.cy();
    down.button = MouseBtn::Left;
    Event up{};
    up.kind = EventKind::MouseUp;
    up.x = r.cx(); up.y = r.cy();
    up.button = MouseBtn::Left;
    pushEvent(down);
    pushEvent(up);
}

void Context::injectKey(Key key, u8 mods) {
    Event down{};
    down.kind = EventKind::KeyDown; down.key = key; down.mods = mods;
    Event up{};
    up.kind = EventKind::KeyUp; up.key = key; up.mods = mods;
    pushEvent(down);
    pushEvent(up);
}

void Context::injectText(Str utf8) {
    const char* p = utf8.data();
    const char* end = p + utf8.size();
    while (p < end) {
        u32 cp = decodeUtf8One(p, end);
        if (cp >= 32) {
            Event ev{};
            ev.kind = EventKind::TextInput;
            ev.codepoint = cp;
            pushEvent(ev);
        }
    }
}

void Context::setStrictIds(bool enabled) { m_impl->strictIdsFlag = enabled; }
bool Context::strictIds() const { return m_impl->strictIdsFlag; }
bool Context::isTouchActive() const { return m_impl->touchActive; }
f32 Context::pinchDelta() const { return m_impl->pinchDelta; }
Pad Context::safeAreaInsets() const { return m_impl->platform ? m_impl->platform->safeAreaInsets() : Pad{}; }

}
