#include "layout/node.h"
#include <cstdlib>
#include <type_traits>

namespace laque {

namespace {

constexpr u32 kInitialNodes = 512;
constexpr u32 kMaxNodesCap = 1048576;

static_assert(std::is_trivially_copyable_v<LayoutNode>, "LayoutNode must stay trivially copyable");

}

void NodeTree::reset() {
    count = 0;
    root = kInvalidIndex;
    stackTop = 0;
    if (!nodes) {
        ensureCapacity(kInitialNodes);
    }
}

void NodeTree::release() {
    std::free(nodes);
    nodes = nullptr;
    count = 0;
    cap = 0;
    root = kInvalidIndex;
    stackTop = 0;
}

bool NodeTree::ensureCapacity(u32 needed) {
    if (needed <= cap) return true;
    if (needed > kMaxNodesCap) return false;
    u32 newCap = cap == 0 ? kInitialNodes : cap;
    while (newCap < needed) {
        if (newCap >= kMaxNodesCap / 2u) {
            newCap = kMaxNodesCap;
            break;
        }
        newCap *= 2u;
    }
    LayoutNode* grown = static_cast<LayoutNode*>(std::realloc(nodes, sizeof(LayoutNode) * static_cast<size_t>(newCap)));
    if (!grown) return false;
    nodes = grown;
    cap = newCap;
    return true;
}

u32 NodeTree::allocNode(Id id, NodeKind kind, const Style& style) {
    if (!ensureCapacity(count + 1u)) return kInvalidIndex;
    u32 idx = count++;
    LayoutNode& n = nodes[idx];
    n = LayoutNode{};
    n.id = id;
    n.kind = kind;
    n.style = style;
    n.layer = style.layer;
    bool isPortal = (style.pos == Position::Absolute && style.layer >= 2 &&
                     root != kInvalidIndex && stackTop > 0 &&
                     nodes[stack[stackTop - 1]].layer < style.layer);
    if (isPortal) {
        n.parent = root;
        LayoutNode& rn = nodes[root];
        if (rn.firstChild == kInvalidIndex) {
            rn.firstChild = idx;
        } else {
            nodes[rn.lastChild].nextSibling = idx;
        }
        rn.lastChild = idx;
        ++rn.childCount;
    } else if (stackTop > 0) {
        u32 p = stack[stackTop - 1];
        n.parent = p;
        if (n.layer < nodes[p].layer) n.layer = nodes[p].layer;
        LayoutNode& pn = nodes[p];
        if (pn.firstChild == kInvalidIndex) {
            pn.firstChild = idx;
        } else {
            nodes[pn.lastChild].nextSibling = idx;
        }
        pn.lastChild = idx;
        ++pn.childCount;
    } else if (root == kInvalidIndex) {
        root = idx;
    } else {
        n.parent = root;
        LayoutNode& rn = nodes[root];
        if (rn.firstChild == kInvalidIndex) {
            rn.firstChild = idx;
        } else {
            nodes[rn.lastChild].nextSibling = idx;
        }
        rn.lastChild = idx;
        ++rn.childCount;
    }
    return idx;
}

u32 NodeTree::push(Id id, NodeKind kind, const Style& style) {
    u32 idx = allocNode(id, kind, style);
    if (idx != kInvalidIndex && stackTop < 128) {
        stack[stackTop++] = idx;
    }
    return idx;
}

void NodeTree::pop() {
    if (stackTop > 0) --stackTop;
}

u32 NodeTree::current() const {
    return stackTop > 0 ? stack[stackTop - 1] : kInvalidIndex;
}

}
