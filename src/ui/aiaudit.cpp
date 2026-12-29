#include "ui/internal.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace laque {

namespace {

void appendJsonString(std::string& out, Str s) {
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

bool eqIgnoreCaseAscii(Str a, Str b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool isInteractiveRole(A11yRole role) {
    switch (role) {
    case A11yRole::Button:
    case A11yRole::CheckBox:
    case A11yRole::Toggle:
    case A11yRole::Slider:
    case A11yRole::TextInput:
    case A11yRole::Tab:
    case A11yRole::MenuItem:
    case A11yRole::ComboBox:
        return true;
    default:
        return false;
    }
}

bool isInViewport(const Rect& r, f32 vw, f32 vh) {
    return r.w > 0.0f && r.h > 0.0f && r.right() > 0.0f && r.bottom() > 0.0f && r.x < vw && r.y < vh;
}

void pushIssue(std::string& issues, u32& count, const char* kind, const char* severity,
    const A11yNode& n, const char* detail) {
    if (count > 0) issues.push_back(',');
    ++count;
    char buf[224];
    std::snprintf(buf, sizeof(buf), "{\"kind\":\"%s\",\"severity\":\"%s\",\"id\":%llu,\"role\":",
        kind, severity, static_cast<unsigned long long>(n.id));
    issues.append(buf);
    appendJsonString(issues, a11yRoleName(n.role));
    issues.append(",\"name\":");
    appendJsonString(issues, n.name);
    std::snprintf(buf, sizeof(buf), ",\"rect\":[%.1f,%.1f,%.1f,%.1f],\"detail\":",
        n.rect.x, n.rect.y, n.rect.w, n.rect.h);
    issues.append(buf);
    appendJsonString(issues, detail);
    issues.push_back('}');
}

Rect resolveNodeRect(const ContextImpl& c, Id id) {
    if (const WidgetState* ws = c.states.find(id)) {
        if (!ws->rect.empty()) return ws->rect;
    }
    for (const A11yNode& n : c.a11yPrev) {
        if (n.id == id && !n.rect.empty()) return n.rect;
    }
    return {};
}

}

bool Context::findA11yByName(Str name, A11yNode& out, A11yRole role) const {
    for (const A11yNode& n : m_impl->a11yPrev) {
        if (role != A11yRole::None && n.role != role) continue;
        if (n.name == name || eqIgnoreCaseAscii(n.name, name)) {
            out = n;
            return true;
        }
    }
    return false;
}

void Context::dumpA11yJson(std::string& out) const {
    const ContextImpl& c = *m_impl;
    out.clear();
    out.reserve(c.a11yPrev.size() * 168 + 256);

    u32 interactableCount = 0;
    u32 roleCounts[18] = {};
    for (const A11yNode& n : c.a11yPrev) {
        if (isInteractiveRole(n.role) && !n.disabled) ++interactableCount;
        u32 ri = static_cast<u32>(n.role);
        if (ri < 18) ++roleCounts[ri];
    }

    char hdr[256];
    std::snprintf(hdr, sizeof(hdr),
        "{\"viewport\":[%.1f,%.1f],\"dpi\":%.2f,\"nodes\":%u,\"dupIds\":%u,\"focusedId\":%llu,\"interactableCount\":%u,\"roleCounts\":{",
        c.viewW, c.viewH, c.dpi, c.stats.nodes, c.stats.dupIds,
        static_cast<unsigned long long>(c.focusedId), interactableCount);
    out.append(hdr);

    bool firstRole = true;
    for (u32 ri = 1; ri < 18; ++ri) {
        if (roleCounts[ri] == 0) continue;
        if (!firstRole) out.push_back(',');
        firstRole = false;
        appendJsonString(out, a11yRoleName(static_cast<A11yRole>(ri)));
        char rbuf[32];
        std::snprintf(rbuf, sizeof(rbuf), ":%u", roleCounts[ri]);
        out.append(rbuf);
    }

    out.append("},\"items\":[");
    for (size_t i = 0; i < c.a11yPrev.size(); ++i) {
        const A11yNode& n = c.a11yPrev[i];
        if (i > 0) out.push_back(',');
        char num[224];
        std::snprintf(num, sizeof(num),
            "{\"id\":%llu,\"parent\":%llu,\"role\":",
            static_cast<unsigned long long>(n.id),
            static_cast<unsigned long long>(n.parent));
        out.append(num);
        appendJsonString(out, a11yRoleName(n.role));
        out.append(",\"name\":");
        appendJsonString(out, n.name);
        out.append(",\"value\":");
        appendJsonString(out, n.value);
        bool inter = isInteractiveRole(n.role) && !n.disabled;
        bool inView = isInViewport(n.rect, c.viewW, c.viewH);
        std::snprintf(num, sizeof(num),
            ",\"rect\":[%.1f,%.1f,%.1f,%.1f],\"focused\":%s,\"checked\":%s,\"disabled\":%s,\"interactive\":%s,\"inViewport\":%s}",
            n.rect.x, n.rect.y, n.rect.w, n.rect.h,
            n.focused ? "true" : "false",
            n.checked ? "true" : "false",
            n.disabled ? "true" : "false",
            inter ? "true" : "false",
            inView ? "true" : "false");
        out.append(num);
    }
    out.append("]}");
}

void Context::auditUiJson(std::string& out) const {
    const ContextImpl& c = *m_impl;
    std::string issues;
    u32 issueCount = 0;
    i32 penalty = 0;

    if (c.stats.dupIds > 0) {
        A11yNode dummy{};
        char det[96];
        std::snprintf(det, sizeof(det), "%u duplicate widget IDs detected", c.stats.dupIds);
        pushIssue(issues, issueCount, "duplicate_id", "error", dummy, det);
        penalty += static_cast<i32>(c.stats.dupIds * 15);
    }

    const auto& nodes = c.a11yPrev;
    for (size_t i = 0; i < nodes.size(); ++i) {
        const A11yNode& n = nodes[i];
        bool inter = isInteractiveRole(n.role);
        if (n.focused && n.disabled) {
            pushIssue(issues, issueCount, "disabled_focused", "error", n, "disabled element holds keyboard focus");
            penalty += 15;
        }
        if (inter && (n.rect.w <= 0.0f || n.rect.h <= 0.0f)) {
            pushIssue(issues, issueCount, "zero_size", "warn", n, "interactive control has zero area");
            penalty += 8;
        }
        if (inter && n.name.empty() && n.value.empty()) {
            pushIssue(issues, issueCount, "unnamed_interactive", "warn", n, "interactive control lacks label or value");
            penalty += 5;
        }
        if (n.rect.w > 0.0f && n.rect.h > 0.0f) {
            bool outside = n.rect.x < -1.0f || n.rect.y < -1.0f ||
                           n.rect.right() > c.viewW + 1.0f || n.rect.bottom() > c.viewH + 1.0f;
            if (outside && inter) {
                pushIssue(issues, issueCount, "out_of_bounds", "warn", n, "control extends outside viewport");
                penalty += 6;
            }
        }
    }

    u32 overlapCount = 0;
    for (size_t i = 0; i < nodes.size() && overlapCount < 16; ++i) {
        if (!isInteractiveRole(nodes[i].role) || nodes[i].rect.empty()) continue;
        for (size_t j = i + 1; j < nodes.size() && overlapCount < 16; ++j) {
            if (!isInteractiveRole(nodes[j].role) || nodes[j].rect.empty()) continue;
            if (nodes[i].parent != nodes[j].parent) continue;
            f32 ix0 = std::max(nodes[i].rect.x, nodes[j].rect.x);
            f32 iy0 = std::max(nodes[i].rect.y, nodes[j].rect.y);
            f32 ix1 = std::min(nodes[i].rect.right(), nodes[j].rect.right());
            f32 iy1 = std::min(nodes[i].rect.bottom(), nodes[j].rect.bottom());
            if (ix1 - ix0 > 2.0f && iy1 - iy0 > 2.0f) {
                char det[96];
                std::snprintf(det, sizeof(det), "overlaps id %llu by %.0fx%.0fpx",
                    static_cast<unsigned long long>(nodes[j].id), ix1 - ix0, iy1 - iy0);
                pushIssue(issues, issueCount, "overlap", "warn", nodes[i], det);
                penalty += 6;
                ++overlapCount;
            }
        }
    }

    i32 score = 100 - penalty;
    if (score < 0) score = 0;
    out.clear();
    out.reserve(issues.size() + 192);
    char hdr[192];
    std::snprintf(hdr, sizeof(hdr),
        "{\"viewport\":[%.1f,%.1f],\"dpi\":%.2f,\"nodes\":%u,\"a11yNodes\":%u,\"dupIds\":%u,\"score\":%d,\"issueCount\":%u,\"issues\":[",
        c.viewW, c.viewH, c.dpi, c.stats.nodes, static_cast<u32>(nodes.size()), c.stats.dupIds, score, issueCount);
    out.append(hdr);
    out.append(issues);
    out.append("]}");
}

bool Context::injectClickByName(Str name, A11yRole role) {
    A11yNode n{};
    if (!findA11yByName(name, n, role) || n.disabled || n.rect.empty()) return false;
    injectClick(n.id);
    return true;
}

void Context::injectHover(Id id) {
    Rect r = resolveNodeRect(*m_impl, id);
    if (!r.empty()) injectMove(r.cx(), r.cy());
}

void Context::injectMove(f32 x, f32 y) {
    Event mv{};
    mv.kind = EventKind::MouseMove;
    mv.x = x;
    mv.y = y;
    pushEvent(mv);
}

void Context::injectScroll(f32 x, f32 y, f32 dy, f32 dx) {
    Event ev{};
    ev.kind = EventKind::MouseWheel;
    ev.x = x;
    ev.y = y;
    ev.dx = dx;
    ev.dy = dy;
    pushEvent(ev);
}

void Context::injectDrag(f32 x0, f32 y0, f32 x1, f32 y1, i32 steps) {
    i32 n = steps < 1 ? 1 : steps;
    injectMove(x0, y0);
    Event down{};
    down.kind = EventKind::MouseDown;
    down.x = x0;
    down.y = y0;
    down.button = MouseBtn::Left;
    pushEvent(down);
    for (i32 i = 1; i <= n; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(n);
        injectMove(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t);
    }
    Event up{};
    up.kind = EventKind::MouseUp;
    up.x = x1;
    up.y = y1;
    up.button = MouseBtn::Left;
    pushEvent(up);
}

}
