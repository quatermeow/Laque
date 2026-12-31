#pragma once

#include "core/arena.h"
#include <backend.h>
#include <context.h>
#include <icons.h>
#include <style.h>

namespace laque {

enum class NodeKind : u8 {
    Box,
    Text,
    Icon,
};

struct LayoutNode {
    Id id = kNoId;
    NodeKind kind = NodeKind::Box;
    Style style = {};
    TextStyle textStyle = {};
    Str text = {};
    Span<const TextSpan> spans = {};
    Icon icon = Icon::None;
    f32 iconSize = 16.0f;
    Color iconColor = Color::white();
    u32 customDrawIdx = kInvalidIndex;

    u32 parent = kInvalidIndex;
    u32 firstChild = kInvalidIndex;
    u32 lastChild = kInvalidIndex;
    u32 nextSibling = kInvalidIndex;
    u32 childCount = 0;

    f32 fitW = 0.0f;
    f32 fitH = 0.0f;
    f32 baseline = 0.0f;
    f32 measuredTextH = 0.0f;
    f32 measuredTextAsc = 0.0f;
    f32 rectX = 0.0f;
    f32 rectY = 0.0f;
    f32 rectW = 0.0f;
    f32 rectH = 0.0f;
    f32 contentW = 0.0f;
    f32 contentH = 0.0f;
    f32 scrollX = 0.0f;
    f32 scrollY = 0.0f;
    u16 wrapLine = 0;
    u8 layer = 0;
};

struct NodeTree {
    LayoutNode* nodes = nullptr;
    u32 count = 0;
    u32 cap = 0;
    u32 root = kInvalidIndex;
    u32 stack[128] = {};
    u32 stackTop = 0;
    void* gridCache = nullptr;

    void reset();
    void release();
    bool ensureCapacity(u32 needed);
    u32 allocNode(Id id, NodeKind kind, const Style& style);
    u32 push(Id id, NodeKind kind, const Style& style);
    void pop();
    u32 current() const;
    LayoutNode& get(u32 idx) { return nodes[idx]; }
    const LayoutNode& get(u32 idx) const { return nodes[idx]; }
};

void measureWidths(NodeTree& tree, TextEngine& text, Arena& arena, u32 idx);
void measureHeights(NodeTree& tree, TextEngine& text, Arena& arena, u32 idx);
void arrangeWidths(NodeTree& tree, Arena& arena, u32 idx, f32 x, f32 availW);
void arrangeHeights(NodeTree& tree, Arena& arena, u32 idx, f32 y, f32 availH);

void measureGridWidths(NodeTree& tree, Arena& arena, u32 idx);
void measureGridHeights(NodeTree& tree, Arena& arena, u32 idx);
void arrangeGridWidths(NodeTree& tree, Arena& arena, u32 idx, f32 innerX, f32 innerW);
void arrangeGridHeights(NodeTree& tree, Arena& arena, u32 idx, f32 innerY, f32 innerH);

}
