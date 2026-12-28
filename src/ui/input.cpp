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
        keyConsumedState[i] = false;
    }
    doubleClick = false;
    pinchDelta = 0.0f;
    prevMouse = mouse;

    for (const Event& ev : frameEvents) {
        switch (ev.kind) {
        case EventKind::MouseMove:
            mouse = { ev.x, ev.y };
            touchActive = false;
            break;
        case EventKind::MouseLeave:
            mouse = { -10000.0f, -10000.0f };
            break;
        case EventKind::TouchDown: {
            touchActive = true;
            Vec2 pt = { ev.x, ev.y };
            if (primaryTouchId < 0) {
                primaryTouchId = ev.pointerId;
                primaryTouchPos = pt;
                touchStartPos = pt;
                touchVel = {};
                touchDragging = true;
                touchScrollLocked = false;
                touchScrollId = kNoId;
                mouse = pt;
                mouseDownState[0] = true;
                mousePressedState[0] = true;
                f32 dist = std::fabs(ev.x - lastClickPos.x) + std::fabs(ev.y - lastClickPos.y);
                if (totalTime - lastClickTime < 0.36 && dist < 14.0f) {
                    doubleClick = true;
                    lastClickTime = -10.0;
                } else {
                    lastClickTime = totalTime;
                    lastClickPos = pt;
                }
            } else if (secondaryTouchId < 0 && ev.pointerId != primaryTouchId) {
                secondaryTouchId = ev.pointerId;
                secondaryTouchPos = pt;
                prevPinchDist = std::hypot(pt.x - primaryTouchPos.x, pt.y - primaryTouchPos.y);
            }
            break;
        }
        case EventKind::TouchMove: {
            touchActive = true;
            Vec2 pt = { ev.x, ev.y };
            if (ev.pointerId == primaryTouchId) {
                Vec2 d = pt - primaryTouchPos;
                primaryTouchPos = pt;
                mouse = pt;
                if (touchDragging) {
                    f32 moved = std::hypot(pt.x - touchStartPos.x, pt.y - touchStartPos.y);
                    if (!touchScrollLocked && moved > 10.0f && activeDragId == kNoId && activeBarId == kNoId) {
                        for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
                            const HitEntry& h = prevHits[static_cast<size_t>(i)];
                            if (!h.scrollY && !h.scrollX) continue;
                            if (!h.clip.contains(touchStartPos) || !h.rect.contains(touchStartPos)) continue;
                            if (WidgetState* ws = states.find(h.id)) {
                                if ((h.scrollY && ws->contentH > ws->viewH) || (h.scrollX && ws->contentW > ws->viewW)) {
                                    touchScrollId = h.id;
                                    touchScrollLocked = true;
                                    pressedId = kNoId;
                                    break;
                                }
                            }
                        }
                    }
                    if (touchScrollLocked && touchScrollId != kNoId) {
                        if (WidgetState* ws = states.find(touchScrollId)) {
                            f32 maxSX = ws->contentW > ws->viewW ? ws->contentW - ws->viewW : 0.0f;
                            f32 maxSY = ws->contentH > ws->viewH ? ws->contentH - ws->viewH : 0.0f;
                            if (ws->scrollY) ws->sy = clampf(ws->sy - d.y, 0.0f, maxSY);
                            if (ws->scrollX) ws->sx = clampf(ws->sx - d.x, 0.0f, maxSX);
                            f32 invDt = dt > 0.001f ? (1.0f / (dt * 4.5f)) : 12.0f;
                            touchVel = { -d.x * invDt, -d.y * invDt };
                            ws->velX = 0.0f;
                            ws->velY = 0.0f;
                            redrawRequested = true;
                        }
                    }
                }
            } else if (ev.pointerId == secondaryTouchId) {
                secondaryTouchPos = pt;
            }
            if (primaryTouchId >= 0 && secondaryTouchId >= 0) {
                f32 dist = std::hypot(secondaryTouchPos.x - primaryTouchPos.x, secondaryTouchPos.y - primaryTouchPos.y);
                if (prevPinchDist > 1.0f) {
                    pinchDelta += (dist - prevPinchDist) / prevPinchDist;
                    redrawRequested = true;
                }
                prevPinchDist = dist;
            }
            break;
        }
        case EventKind::TouchUp:
        case EventKind::TouchCancel: {
            bool cancel = (ev.kind == EventKind::TouchCancel);
            if (ev.pointerId == primaryTouchId) {
                mouse = { ev.x, ev.y };
                if (touchScrollLocked && touchScrollId != kNoId && !cancel) {
                    if (WidgetState* ws = states.find(touchScrollId)) {
                        ws->velX = clampf(touchVel.x, -900.0f, 900.0f);
                        ws->velY = clampf(touchVel.y, -900.0f, 900.0f);
                    }
                }
                mouseDownState[0] = false;
                if (cancel || touchScrollLocked) pressedId = kNoId;
                else mouseReleasedState[0] = true;
                primaryTouchId = -1;
                touchDragging = false;
                touchScrollLocked = false;
                touchScrollId = kNoId;
                touchVel = {};
                prevPinchDist = 0.0f;
                redrawRequested = true;
            } else if (ev.pointerId == secondaryTouchId) {
                secondaryTouchId = -1;
                prevPinchDist = 0.0f;
            }
            break;
        }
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
            if (owner && k > 0 && eventLogOn) {
                std::string msg = "Key: " + formatShortcut(ev.key, ev.mods);
                owner->logEvent(msg);
            }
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
        case EventKind::SurfaceLost:
        case EventKind::SurfaceCreated:
        case EventKind::AppPaused:
        case EventKind::AppResumed:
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
        activeBarId = kNoId;
        redrawRequested = true;
    }

    if (activeDragId != kNoId) {
        if (const WidgetState* s = states.find(activeDragId)) {
            activeCursor = s->cursor;
        }
    }
}

void ContextImpl::updateScrollInertia() {
    hoveredBarId = kNoId;
    auto barGeom = [](const WidgetState& ws, bool horiz, Rect& track, Rect& thumb, f32& maxS) -> bool {
        Rect r = ws.rect;
        bool hasV = ws.scrollY && ws.contentH > r.h + 1.0f && r.h > 24.0f;
        bool hasH = ws.scrollX && ws.contentW > r.w + 1.0f && r.w > 24.0f;
        if (!horiz) {
            if (!hasV) return false;
            f32 tH = r.h - 8.0f - (hasH ? 8.0f : 0.0f);
            if (tH <= 12.0f) return false;
            f32 thH = clampf((r.h / ws.contentH) * tH, 24.0f, tH);
            maxS = ws.contentH - r.h;
            f32 ty = r.y + 4.0f + (maxS > 0.0f ? ws.sy / maxS : 0.0f) * (tH - thH);
            track = { r.right() - 12.0f, r.y + 4.0f, 12.0f, tH };
            thumb = { r.right() - 12.0f, ty, 12.0f, thH };
            return true;
        }
        if (!hasH) return false;
        f32 tW = r.w - 8.0f - (hasV ? 8.0f : 0.0f);
        if (tW <= 12.0f) return false;
        f32 thW = clampf((r.w / ws.contentW) * tW, 24.0f, tW);
        maxS = ws.contentW - r.w;
        f32 tx = r.x + 4.0f + (maxS > 0.0f ? ws.sx / maxS : 0.0f) * (tW - thW);
        track = { r.x + 4.0f, r.bottom() - 12.0f, tW, 12.0f };
        thumb = { tx, r.bottom() - 12.0f, thW, 12.0f };
        return true;
    };

    if (activeBarId != kNoId && mouseDownState[0]) {
        if (WidgetState* ws = states.find(activeBarId)) {
            Rect tr{}, th{}; f32 maxS = 0.0f;
            if (barGeom(*ws, activeBarHoriz, tr, th, maxS)) {
                if (!activeBarHoriz) {
                    f32 avail = tr.h - th.h;
                    f32 frac = avail > 0.5f ? clampf((mouse.y - activeBarGrab - tr.y) / avail, 0.0f, 1.0f) : 0.0f;
                    ws->sy = frac * maxS;
                    ws->velY = 0.0f;
                } else {
                    f32 avail = tr.w - th.w;
                    f32 frac = avail > 0.5f ? clampf((mouse.x - activeBarGrab - tr.x) / avail, 0.0f, 1.0f) : 0.0f;
                    ws->sx = frac * maxS;
                    ws->velX = 0.0f;
                }
                hoveredBarId = activeBarId;
                hoveredBarHoriz = activeBarHoriz;
                redrawRequested = true;
            }
        }
    } else {
        for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
            const HitEntry& h = prevHits[static_cast<size_t>(i)];
            if (!h.scrollX && !h.scrollY) continue;
            if (!h.clip.contains(mouse) || !h.rect.contains(mouse)) continue;
            WidgetState* ws = states.find(h.id);
            if (!ws) continue;
            for (int ax = 0; ax < 2; ++ax) {
                bool horiz = (ax == 1);
                Rect tr{}, th{}; f32 maxS = 0.0f;
                if (!barGeom(*ws, horiz, tr, th, maxS)) continue;
                if (tr.contains(mouse)) {
                    hoveredBarId = h.id;
                    hoveredBarHoriz = horiz;
                    if (mousePressedState[0]) {
                        activeBarId = h.id;
                        activeBarHoriz = horiz;
                        if (th.contains(mouse)) {
                            activeBarGrab = horiz ? (mouse.x - th.x) : (mouse.y - th.y);
                        } else {
                            activeBarGrab = horiz ? (th.w * 0.5f) : (th.h * 0.5f);
                            f32 avail = horiz ? (tr.w - th.w) : (tr.h - th.h);
                            f32 pos = horiz ? (mouse.x - activeBarGrab - tr.x) : (mouse.y - activeBarGrab - tr.y);
                            f32 frac = avail > 0.5f ? clampf(pos / avail, 0.0f, 1.0f) : 0.0f;
                            if (horiz) { ws->sx = frac * maxS; ws->velX = 0.0f; }
                            else { ws->sy = frac * maxS; ws->velY = 0.0f; }
                        }
                        pressedId = kNoId;
                        redrawRequested = true;
                    }
                    break;
                }
            }
            if (hoveredBarId != kNoId) break;
        }
    }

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

    bool pgUp = keyPressedState[static_cast<u32>(Key::PageUp)];
    bool pgDn = keyPressedState[static_cast<u32>(Key::PageDown)];
    bool homeK = keyPressedState[static_cast<u32>(Key::Home)];
    bool endK = keyPressedState[static_cast<u32>(Key::End)];
    if ((pgUp || pgDn || homeK || endK) && !hasFocusedText) {
        Id keyTarget = kNoId;
        for (i32 i = static_cast<i32>(prevHits.size()) - 1; i >= 0; --i) {
            const HitEntry& h = prevHits[static_cast<size_t>(i)];
            if (!h.scrollY) continue;
            if ((focusedId != kNoId && h.id == focusedId) || (h.clip.contains(mouse) && h.rect.contains(mouse))) {
                keyTarget = h.id;
                break;
            }
        }
        if (keyTarget != kNoId) {
            if (WidgetState* ws = states.find(keyTarget); ws && ws->contentH > ws->viewH) {
                f32 maxY = ws->contentH - ws->viewH;
                if (pgUp) ws->sy = clampf(ws->sy - ws->viewH * 0.85f, 0.0f, maxY);
                if (pgDn) ws->sy = clampf(ws->sy + ws->viewH * 0.85f, 0.0f, maxY);
                if (homeK) ws->sy = 0.0f;
                if (endK) ws->sy = maxY;
                ws->velY = 0.0f;
                redrawRequested = true;
            }
        }
    }

    f32 barLerp = clampf(dt * 14.0f, 0.0f, 1.0f);
    f32 decay = std::exp(-clampf(dt, 0.0f, 0.05f) * 14.0f);
    auto* entries = states.entries();
    u32 cap = states.capacity();
    for (u32 i = 0; i < cap; ++i) {
        if (!entries[i].used) continue;
        WidgetState& ws = entries[i].value;
        Id eid = entries[i].key;
        f32 tV = (hoveredBarId == eid && !hoveredBarHoriz) || (activeBarId == eid && !activeBarHoriz) ? 1.0f : 0.0f;
        f32 tH = (hoveredBarId == eid && hoveredBarHoriz) || (activeBarId == eid && activeBarHoriz) ? 1.0f : 0.0f;
        if (std::fabs(tV - ws.barAnimV) > 0.005f) { ws.barAnimV = lerpf(ws.barAnimV, tV, barLerp); animating = true; }
        else ws.barAnimV = tV;
        if (std::fabs(tH - ws.barAnimH) > 0.005f) { ws.barAnimH = lerpf(ws.barAnimH, tH, barLerp); animating = true; }
        else ws.barAnimH = tH;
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
