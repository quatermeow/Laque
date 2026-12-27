#include <tools.h>
#include <algorithm>

namespace laque {

TabBarResult tabBar(Context& ui, Str key, std::vector<TabBarItem>& items, i32& activeIdx, f32 height) {
    TabBarResult res{};
    if (items.empty()) return res;
    if (activeIdx < 0) activeIdx = 0;
    if (activeIdx >= static_cast<i32>(items.size())) activeIdx = static_cast<i32>(items.size()) - 1;

    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    Id dragStoreId = hashCombine(base, hashId("dragIdx"));
    Id menuOpenId = hashCombine(base, hashId("ovOpen"));
    bool menuOpen = ui.stateStore().getBool("tabov_" + std::string(key), false);
    i32 dragIdx = ui.stateStore().getInt("tabdrg_" + std::string(key), -1);

    ui.row(base, Style{}.growW().height(height).fixed().alignEnd().spaced(2.0f)
        .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.border)).clipped(), [&] {
        ui.scrollX(hashCombine(base, hashId("scr")), Style{}.growW().hPct(1.0f).row().alignEnd().spaced(2.0f).padXY(4.0f, 0.0f), [&] {
            for (i32 i = 0; i < static_cast<i32>(items.size()); ++i) {
                const TabBarItem& it = items[static_cast<size_t>(i)];
                Id tid = hashCombine(base, it.id != kNoId ? it.id : hashInt(0x7AB1u, static_cast<u64>(i + 1)));
                TabStyle ts{};
                ts.icon = it.icon;
                ts.active = (i == activeIdx);
                ts.closable = it.closable;
                ts.h = height - 4.0f;
                TabResult tr = tab(ui, tid, it.title, ts);
                if (tr.closed) {
                    res.closedIdx = i;
                } else if (tr.clicked && activeIdx != i) {
                    activeIdx = i;
                    res.changed = true;
                }
                if (ui.pressed(tid) && ui.mouseDown(MouseBtn::Left)) {
                    Vec2 d = ui.mouseDelta();
                    if (dragIdx < 0 && d.x * d.x + d.y * d.y > 9.0f) {
                        dragIdx = i;
                    }
                }
                if (dragIdx >= 0 && dragIdx != i && ui.hovered(tid) && ui.mouseDown(MouseBtn::Left)) {
                    std::swap(items[static_cast<size_t>(dragIdx)], items[static_cast<size_t>(i)]);
                    if (activeIdx == dragIdx) activeIdx = i;
                    else if (activeIdx == i) activeIdx = dragIdx;
                    dragIdx = i;
                    res.reordered = true;
                }
            }
        });
        if (iconButton(ui, menuOpenId, Icon::More, height - 6.0f, 13.0f, menuOpen).clicked) {
            menuOpen = !menuOpen;
        }
    });

    if (!ui.mouseDown(MouseBtn::Left)) dragIdx = -1;
    ui.stateStore().setInt("tabdrg_" + std::string(key), dragIdx);

    if (menuOpen) {
        Rect ar = ui.prevRect(menuOpenId);
        PopupOpts opts{};
        opts.width = 200.0f;
        opts.estHeight = static_cast<f32>(items.size()) * 26.0f + 16.0f;
        popup(ui, dragStoreId, ar, menuOpen, opts, [&] {
            for (i32 i = 0; i < static_cast<i32>(items.size()); ++i) {
                if (menuItem(ui, items[static_cast<size_t>(i)].title, {}, items[static_cast<size_t>(i)].icon)) {
                    activeIdx = i;
                    res.changed = true;
                    menuOpen = false;
                }
            }
        });
    }
    ui.stateStore().setBool("tabov_" + std::string(key), menuOpen);

    if (res.closedIdx >= 0 && res.closedIdx < static_cast<i32>(items.size())) {
        items.erase(items.begin() + res.closedIdx);
        if (activeIdx >= static_cast<i32>(items.size())) activeIdx = std::max(0, static_cast<i32>(items.size()) - 1);
    }
    return res;
}

}
