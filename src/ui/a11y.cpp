#include "ui/internal.h"

namespace laque {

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

}
