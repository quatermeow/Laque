#include <tools.h>
#include <algorithm>

namespace laque {

bool TreeState::isExpanded(Id id) const {
    return std::find(expanded.begin(), expanded.end(), id) != expanded.end();
}

void TreeState::setExpanded(Id id, bool exp) {
    auto it = std::find(expanded.begin(), expanded.end(), id);
    if (exp && it == expanded.end()) expanded.push_back(id);
    if (!exp && it != expanded.end()) expanded.erase(it);
}

bool TreeState::isSelected(Id id) const {
    return std::find(selected.begin(), selected.end(), id) != selected.end();
}

void TreeState::selectOnly(Id id) {
    selected.clear();
    if (id != kNoId) selected.push_back(id);
    focusId = id;
    changed = true;
}

void TreeState::toggleSelect(Id id) {
    auto it = std::find(selected.begin(), selected.end(), id);
    if (it == selected.end()) selected.push_back(id);
    else selected.erase(it);
    focusId = id;
    changed = true;
}

void treeView(Context& ui, Str key, Span<const TreeItem> items, TreeState& state, const Style& style, f32 rowH) {
    state.changed = false;
    state.reordered = false;
    state.lastMovedId = kNoId;
    state.lastTargetId = kNoId;
    if (items.count == 0) return;

    struct FlatRow {
        u32 idx = 0;
        i32 depth = 0;
    };
    std::vector<FlatRow> visible;
    auto walk = [&](auto&& self, i32 parentIdx, i32 depth) -> void {
        for (u32 i = 0; i < items.count; ++i) {
            if (items[i].parent != parentIdx) continue;
            visible.push_back({ i, depth });
            if (items[i].isDir && state.isExpanded(items[i].id)) {
                self(self, static_cast<i32>(i), depth + 1);
            }
        }
    };
    walk(walk, -1, 0);

    if (state.focusId != kNoId && !ui.isTextInputFocused()) {
        i32 curPos = -1;
        for (i32 i = 0; i < static_cast<i32>(visible.size()); ++i) {
            if (items[visible[static_cast<size_t>(i)].idx].id == state.focusId) {
                curPos = i;
                break;
            }
        }
        if (curPos >= 0) {
            if (ui.keyPressedAny(Key::Down) && curPos + 1 < static_cast<i32>(visible.size())) {
                state.selectOnly(items[visible[static_cast<size_t>(curPos + 1)].idx].id);
            } else if (ui.keyPressedAny(Key::Up) && curPos > 0) {
                state.selectOnly(items[visible[static_cast<size_t>(curPos - 1)].idx].id);
            } else if (ui.keyPressedAny(Key::Right) && items[visible[static_cast<size_t>(curPos)].idx].isDir) {
                state.setExpanded(state.focusId, true);
            } else if (ui.keyPressedAny(Key::Left) && items[visible[static_cast<size_t>(curPos)].idx].isDir) {
                state.setExpanded(state.focusId, false);
            }
        }
    }

    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    state.dropTarget = kNoId;
    state.dropZone = 0;

    ui.scroll(base, style, [&] {
        for (i32 vi = 0; vi < static_cast<i32>(visible.size()); ++vi) {
            const FlatRow& fr = visible[static_cast<size_t>(vi)];
            const TreeItem& it = items[fr.idx];
            TreeRowStyle rs{};
            rs.depth = fr.depth;
            rs.isDir = it.isDir;
            rs.expanded = state.isExpanded(it.id);
            rs.selected = state.isSelected(it.id);
            rs.icon = it.icon;
            rs.iconColor = it.iconColor;
            rs.h = rowH;

            Response r = treeRow(ui, it.id, it.label, rs);
            if (r.clicked) {
                u8 mods = ui.modifiers();
                if (hasMod(mods, ModCtrl)) {
                    state.toggleSelect(it.id);
                } else if (hasMod(mods, ModShift) && state.focusId != kNoId) {
                    i32 a = -1, b = vi;
                    for (i32 k = 0; k < static_cast<i32>(visible.size()); ++k) {
                        if (items[visible[static_cast<size_t>(k)].idx].id == state.focusId) { a = k; break; }
                    }
                    if (a >= 0) {
                        state.selected.clear();
                        i32 lo = std::min(a, b), hi = std::max(a, b);
                        for (i32 k = lo; k <= hi; ++k) state.selected.push_back(items[visible[static_cast<size_t>(k)].idx].id);
                        state.focusId = it.id;
                        state.changed = true;
                    } else {
                        state.selectOnly(it.id);
                    }
                } else {
                    state.selectOnly(it.id);
                }
                if (it.isDir && r.doubleClicked) {
                    state.setExpanded(it.id, !state.isExpanded(it.id));
                }
            }
            if (r.pressed && ui.mouseDown(MouseBtn::Left) && state.dragId == kNoId) {
                Vec2 d = ui.mouseDelta();
                if (d.x * d.x + d.y * d.y > 9.0f) state.dragId = it.id;
            }
            if (state.dragId != kNoId && state.dragId != it.id && r.hovered) {
                Rect rr = ui.prevRect(it.id);
                f32 relY = (ui.mousePos().y - rr.y) / std::max(rr.h, 1.0f);
                state.dropTarget = it.id;
                state.dropZone = relY < 0.28f ? -1 : (relY > 0.72f ? 1 : 0);
                if (state.dropZone == 0) {
                    ui.emitRect(rr, Color::transparent(), Radius::all(4.0f), Border::all(1.5f, t.accent), 3);
                } else {
                    f32 ly = state.dropZone < 0 ? rr.y : rr.bottom();
                    ui.emitRect({ rr.x + static_cast<f32>(fr.depth) * 14.0f, ly - 1.0f, rr.w, 2.0f }, t.accent, {}, {}, 3);
                }
            }
        }
    });

    if (state.dragId != kNoId && !ui.mouseDown(MouseBtn::Left)) {
        if (state.dropTarget != kNoId && state.dropTarget != state.dragId) {
            state.reordered = true;
            state.lastMovedId = state.dragId;
            state.lastTargetId = state.dropTarget;
        }
        state.dragId = kNoId;
    }
}

}
