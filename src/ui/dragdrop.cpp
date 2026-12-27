#include "ui/internal.h"
#include <cmath>

namespace laque {

namespace {

bool startDragCommon(ContextImpl& c, Id id, Str tag, const void* data, u32 size, u64 value, const std::function<void()>& preview) {
    if (c.mousePressedState[0] && c.hoveredId == id) {
        c.dragCandidateId = id;
        c.dragCandidateStart = c.mouse;
    }
    if (!c.mouseDownState[0]) {
        if (c.dragCandidateId == id) c.dragCandidateId = kNoId;
        return c.dragActive && c.dragSrcId == id;
    }
    if (c.dragActive && c.dragSrcId == id) {
        c.dragTag.assign(tag.data(), tag.size());
        c.dragData = data;
        c.dragDataSize = size;
        c.dragValue = value;
        c.dragPreviewFn = preview;
        c.redrawRequested = true;
        return true;
    }
    if (c.dragCandidateId == id) {
        f32 dx = c.mouse.x - c.dragCandidateStart.x;
        f32 dy = c.mouse.y - c.dragCandidateStart.y;
        if (dx * dx + dy * dy >= 16.0f) {
            c.dragActive = true;
            c.dragSrcId = id;
            c.dragTag.assign(tag.data(), tag.size());
            c.dragData = data;
            c.dragDataSize = size;
            c.dragValue = value;
            c.dragPreviewFn = preview;
            c.redrawRequested = true;
            return true;
        }
    }
    return false;
}

}

bool Context::beginDragSource(Id id, Str tag, const void* data, u32 size, const std::function<void()>& preview) {
    return startDragCommon(*m_impl, id, tag, data, size, 0, preview);
}

bool Context::beginDragValueSource(Id id, Str tag, u64 value, const std::function<void()>& preview) {
    return startDragCommon(*m_impl, id, tag, nullptr, 0, value, preview);
}

bool Context::acceptDragTarget(Id id, Str tag, DragPayload& out) {
    ContextImpl& c = *m_impl;
    if (!c.dragDropReady || !c.dragActive) return false;
    if (!tag.empty() && c.dragTag != tag) return false;
    const WidgetState* ws = c.states.find(id);
    if (!ws || !ws->rect.contains(c.mouse)) return false;
    out.sourceId = c.dragSrcId;
    out.tag = c.dragTag;
    out.data = c.dragData;
    out.size = c.dragDataSize;
    out.value = c.dragValue;
    c.dragActive = false;
    c.dragDropReady = false;
    c.dragSrcId = kNoId;
    c.dragCandidateId = kNoId;
    c.dragData = nullptr;
    c.dragDataSize = 0;
    c.dragPreviewFn = nullptr;
    c.redrawRequested = true;
    return true;
}

bool Context::isDraggingPayload(Str tag) const {
    const ContextImpl& c = *m_impl;
    if (!c.dragActive) return false;
    return tag.empty() || c.dragTag == tag;
}

DragPayload Context::activePayload() const {
    const ContextImpl& c = *m_impl;
    if (!c.dragActive) return {};
    return { c.dragSrcId, c.dragTag, c.dragData, c.dragDataSize, c.dragValue };
}

void Context::cancelDragPayload() {
    ContextImpl& c = *m_impl;
    c.dragActive = false;
    c.dragDropReady = false;
    c.dragSrcId = kNoId;
    c.dragCandidateId = kNoId;
    c.dragData = nullptr;
    c.dragDataSize = 0;
    c.dragPreviewFn = nullptr;
    c.dragTag.clear();
}

void finalizeDragDrop(ContextImpl& c) {
    if (c.dragActive && c.keyPressedState[static_cast<u32>(Key::Escape)]) {
        c.owner->cancelDragPayload();
        return;
    }
    if (c.dragActive && c.mouseReleasedState[0]) {
        c.dragDropReady = true;
        c.redrawRequested = true;
        return;
    }
    if (c.dragDropReady) {
        c.owner->cancelDragPayload();
    }
    if (c.dragActive && c.dragPreviewFn) {
        c.layerStack.push_back(kMaxLayers - 1);
        c.transformStack.push_back({ { c.mouse.x + 12.0f, c.mouse.y + 12.0f }, 0.0f, { 1.0f, 1.0f } });
        c.dragPreviewFn();
        c.transformStack.pop_back();
        c.layerStack.pop_back();
    }
}

}
