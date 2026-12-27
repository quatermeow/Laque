#include "ui/internal.h"
#include <cmath>

namespace laque {

void ContextImpl::processFrameEvents() {
    frameEvents.swap(events);
    events.clear();
    textChars.clear();
    wheel = {};
    for (int i = 0; i < 3; ++i) {
        mousePressedState[i] = false;
        mouseReleasedState[i] = false;
    }
    for (int i = 0; i < 128; ++i) {
        keyPressedState[i] = false;
        keyPressedWithMods[i] = false;
    }
    doubleClick = false;
    prevMouse = mouse;

    for (const Event& ev : frameEvents) {
        switch (ev.kind) {
        case EventKind::MouseMove:
            mouse = { ev.x, ev.y };
            break;
        case EventKind::MouseLeave:
            mouse = { -10000.0f, -10000.0f };
            break;
        case EventKind::MouseDown: {
            mouse = { ev.x, ev.y };
            u8 b = static_cast<u8>(ev.button);
            if (b < 3) {
                mouseDownState[b] = true;
                mousePressedState[b] = true;
                if (b == 0) {
                    f32 dist = std::fabs(ev.x - lastClickPos.x) + std::fabs(ev.y - lastClickPos.y);
                    if (totalTime - lastClickTime < 0.36 && dist < 8.0f) {
                        doubleClick = true;
                        lastClickTime = -10.0;
                    } else {
                        lastClickTime = totalTime;
                        lastClickPos = { ev.x, ev.y };
                    }
                }
            }
            mods = ev.mods;
            break;
        }
        case EventKind::MouseUp: {
            mouse = { ev.x, ev.y };
            u8 b = static_cast<u8>(ev.button);
            if (b < 3) {
                mouseDownState[b] = false;
                mouseReleasedState[b] = true;
            }
            mods = ev.mods;
            break;
        }
        case EventKind::MouseWheel:
            wheel.x += ev.dx;
            wheel.y += ev.dy;
            mods = ev.mods;
            break;
        case EventKind::KeyDown: {
            u32 k = static_cast<u32>(ev.key);
            if (k < 128) {
                keyDownState[k] = true;
                keyPressedState[k] = true;
                keyPressedWithMods[k] = true;
            }
            mods = ev.mods;
            break;
        }
        case EventKind::KeyUp: {
            u32 k = static_cast<u32>(ev.key);
            if (k < 128) keyDownState[k] = false;
            mods = ev.mods;
            break;
        }
        case EventKind::TextInput:
            if (ev.codepoint >= 32) {
                textChars.push_back(ev.codepoint);
            }
            break;
        case EventKind::FocusLost:
            for (int i = 0; i < 3; ++i) mouseDownState[i] = false;
            for (int i = 0; i < 128; ++i) keyDownState[i] = false;
            mods = 0;
            pressedId = kNoId;
            activeDragId = kNoId;
            break;
        case EventKind::FileDrop:
            mouse = { ev.x, ev.y };
            break;
        case EventKind::ImeComposition:
        case EventKind::Resize:
        case EventKind::DpiChange:
        case EventKind::FocusGained:
            break;
        }
    }

    mouseDelta = mouse - prevMouse;
}

void ContextImpl::updateHitTesting() {
    clickedId = kNoId;
    rightClickedId = kNoId;
    doubleClickedId = kNoId;

    Id topHover = kNoId;
    Cursor topCursor = Cursor::Arrow;
    i32 topLayer = -1;

    for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
        const HitEntry& h = prevHits[static_cast<size_t>(i)];
        if (!h.interactive) continue;
        if (h.layer < topLayer) continue;
        if (!h.clip.contains(mouse)) continue;
        if (!pointInRoundedRect(mouse, h.clip, h.clipRad)) continue;
        if (!h.rect.contains(mouse)) continue;
        topHover = h.id;
        topCursor = h.cursor;
        topLayer = h.layer;
        break;
    }

    hoveredId = topHover;
    if (hoveredId != kNoId) activeCursor = topCursor;

    if (mousePressedState[0]) {
        pressedId = hoveredId;
        if (hoveredId != kNoId) {
            for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
                if (prevHits[static_cast<size_t>(i)].id == hoveredId) {
                    if (prevHits[static_cast<size_t>(i)].focusable) {
                        focusedId = hoveredId;
                    } else {
                        focusedId = kNoId;
                    }
                    break;
                }
            }
            if (doubleClick) doubleClickedId = hoveredId;
        } else {
            focusedId = kNoId;
        }
        redrawRequested = true;
    }

    if (mousePressedState[1] && hoveredId != kNoId) {
        rightClickedId = hoveredId;
        redrawRequested = true;
    }

    if (mouseReleasedState[0]) {
        if (pressedId != kNoId && pressedId == hoveredId) {
            clickedId = pressedId;
        }
        pressedId = kNoId;
        activeDragId = kNoId;
        redrawRequested = true;
    }

    if (activeDragId != kNoId) {
        if (const WidgetState* s = states.find(activeDragId)) {
            activeCursor = s->cursor;
        }
    }
}

void ContextImpl::updateScrollInertia() {
    if (std::fabs(wheel.x) > 0.001f || std::fabs(wheel.y) > 0.001f) {
        i32 bestLayer = -1;
        Id targetId = kNoId;
        for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
            const HitEntry& h = prevHits[static_cast<size_t>(i)];
            if (!h.scrollY && !h.scrollX) continue;
            if (h.layer < bestLayer) continue;
            if (!h.clip.contains(mouse)) continue;
            if (!h.rect.contains(mouse)) continue;
            WidgetState* ws = states.find(h.id);
            if (!ws) continue;
            if (h.scrollY && ws->contentH > ws->viewH) {
                targetId = h.id;
                bestLayer = h.layer;
                break;
            }
            if (h.scrollX && ws->contentW > ws->viewW) {
                targetId = h.id;
                bestLayer = h.layer;
                break;
            }
        }
        if (targetId != kNoId) {
            if (WidgetState* ws = states.find(targetId)) {
                ws->velY -= wheel.y * 120.0f;
                ws->velX -= wheel.x * 120.0f;
                redrawRequested = true;
            }
        }
    }

    f32 decay = std::exp(-clampf(dt, 0.0f, 0.05f) * 14.0f);
    auto* entries = states.entries();
    u32 cap = states.capacity();
    for (u32 i = 0; i < cap; ++i) {
        if (!entries[i].used) continue;
        WidgetState& ws = entries[i].value;
        if (std::fabs(ws.velY) > 0.4f) {
            f32 maxY = ws.contentH > ws.viewH ? ws.contentH - ws.viewH : 0.0f;
            ws.sy = clampf(ws.sy + ws.velY * dt * 4.5f, 0.0f, maxY);
            ws.velY *= decay;
            if (ws.sy <= 0.0f || ws.sy >= maxY) ws.velY *= 0.25f;
            animating = true;
        } else {
            ws.velY = 0.0f;
        }
        if (std::fabs(ws.velX) > 0.4f) {
            f32 maxX = ws.contentW > ws.viewW ? ws.contentW - ws.viewW : 0.0f;
            ws.sx = clampf(ws.sx + ws.velX * dt * 4.5f, 0.0f, maxX);
            ws.velX *= decay;
            if (ws.sx <= 0.0f || ws.sx >= maxX) ws.velX *= 0.25f;
            animating = true;
        } else {
            ws.velX = 0.0f;
        }
    }
}

HitZone Context::hitTestWindow(f32 x, f32 y, f32 resizeBorder) const {
    const ContextImpl& c = *m_impl;
    bool left = x < resizeBorder;
    bool right = x >= c.viewW - resizeBorder;
    bool top = y < resizeBorder;
    bool bottom = y >= c.viewH - resizeBorder;

    if (top && left) return HitZone::TopLeft;
    if (top && right) return HitZone::TopRight;
    if (bottom && left) return HitZone::BottomLeft;
    if (bottom && right) return HitZone::BottomRight;
    if (left) return HitZone::Left;
    if (right) return HitZone::Right;
    if (top) return HitZone::Top;
    if (bottom) return HitZone::Bottom;

    Vec2 pt = { x, y };
    for (i32 i = static_cast<i32>(c.prevHits.size()) - 1; i >= 0; --i) {
        const HitEntry& h = c.prevHits[static_cast<size_t>(i)];
        if (!h.rect.contains(pt) || !h.clip.contains(pt)) continue;
        if (!pointInRoundedRect(pt, h.clip, h.clipRad)) continue;
        if (h.interactive) return HitZone::Client;
        if (h.caption) return HitZone::Caption;
    }
    return HitZone::Client;
}

}
