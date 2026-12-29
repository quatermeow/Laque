#include "ui/internal.h"

namespace laque {

namespace {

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
