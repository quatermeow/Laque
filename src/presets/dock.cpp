#include <app.h>
#include <dock.h>
#include <widgets.h>
#include <algorithm>
#include <cstdio>
#include <sstream>

namespace laque {

DockSpace::DockSpace() {
    reset();
}

void DockSpace::reset(Str defaultTabId, Str defaultTitle, Icon icon) {
    nodes.clear();
    nextId = 1;
    dragging = false;
    DockNode n{};
    n.id = nextId++;
    if (!defaultTabId.empty()) {
        n.tabs.push_back({ std::string(defaultTabId), std::string(defaultTitle.empty() ? defaultTabId : defaultTitle), icon, false });
    }
    root = n.id;
    nodes.push_back(std::move(n));
}

u32 DockSpace::findNode(u32 id) const {
    for (u32 i = 0; i < static_cast<u32>(nodes.size()); ++i) {
        if (nodes[i].id == id) return i;
    }
    return kInvalidIndex;
}

DockNode* DockSpace::getNode(u32 id) {
    u32 idx = findNode(id);
    return idx != kInvalidIndex ? &nodes[idx] : nullptr;
}

const DockNode* DockSpace::getNode(u32 id) const {
    u32 idx = findNode(id);
    return idx != kInvalidIndex ? &nodes[idx] : nullptr;
}

u32 DockSpace::split(u32 leafId, DockSide side, f32 ratio) {
    u32 idx = findNode(leafId);
    if (idx == kInvalidIndex || side == DockSide::Center) return leafId;
    bool vertical = (side == DockSide::Top || side == DockSide::Bottom);
    bool newFirst = (side == DockSide::Left || side == DockSide::Top);
    f32 r = clampf(ratio, 0.15f, 0.85f);

    DockNode oldCopy = std::move(nodes[idx]);
    oldCopy.id = nextId++;
    DockNode fresh{};
    fresh.id = nextId++;
    u32 freshId = fresh.id;

    DockNode& splitNode = nodes[idx];
    splitNode = DockNode{};
    splitNode.id = leafId;
    splitNode.isSplit = true;
    splitNode.vertical = vertical;
    splitNode.ratio = newFirst ? r : (1.0f - r);
    splitNode.a = newFirst ? freshId : oldCopy.id;
    splitNode.b = newFirst ? oldCopy.id : freshId;

    nodes.push_back(std::move(oldCopy));
    nodes.push_back(std::move(fresh));
    return freshId;
}

void DockSpace::addTab(u32 leafId, Str id, Str title, Icon icon, bool closable) {
    DockNode* n = getNode(leafId);
    if (!n || n->isSplit) return;
    n->tabs.push_back({ std::string(id), std::string(title.empty() ? id : title), icon, closable });
    if (n->activeTab >= n->tabs.size()) n->activeTab = 0;
}

bool DockSpace::removeTab(u32 leafId, u32 tabIdx) {
    DockNode* n = getNode(leafId);
    if (!n || n->isSplit || tabIdx >= n->tabs.size()) return false;
    lastClosedTab = n->tabs[tabIdx].id;
    n->tabs.erase(n->tabs.begin() + static_cast<std::ptrdiff_t>(tabIdx));
    if (n->activeTab >= n->tabs.size() && !n->tabs.empty()) {
        n->activeTab = static_cast<u32>(n->tabs.size() - 1);
    }
    if (n->tabs.empty() && n->id != root) {
        for (size_t i = 0; i < nodes.size(); ++i) {
            if (!nodes[i].isSplit) continue;
            if (nodes[i].a == leafId || nodes[i].b == leafId) {
                u32 sibId = (nodes[i].a == leafId) ? nodes[i].b : nodes[i].a;
                u32 sibIdx = findNode(sibId);
                if (sibIdx != kInvalidIndex) {
                    u32 keepId = nodes[i].id;
                    DockNode sibCopy = std::move(nodes[sibIdx]);
                    nodes[i] = std::move(sibCopy);
                    nodes[i].id = keepId;
                }
                break;
            }
        }
    }
    return true;
}

void DockSpace::moveTab(u32 fromLeaf, u32 tabIdx, u32 toLeaf, DockSide side) {
    if (fromLeaf == toLeaf && side == DockSide::Center) return;
    DockNode* src = getNode(fromLeaf);
    if (!src || src->isSplit || tabIdx >= src->tabs.size()) return;
    if (fromLeaf == toLeaf && src->tabs.size() <= 1) return;

    DockTab moved = src->tabs[tabIdx];
    u32 targetLeaf = toLeaf;
    if (side != DockSide::Center) {
        targetLeaf = split(toLeaf, side, 0.38f);
    }
    DockNode* dst = getNode(targetLeaf);
    if (!dst || dst->isSplit) return;
    dst->tabs.push_back(std::move(moved));
    dst->activeTab = static_cast<u32>(dst->tabs.size() - 1);
    removeTab(fromLeaf, tabIdx);
}

namespace {

DockSide detectDropSide(Rect r, Vec2 m) {
    f32 rx = (m.x - r.x) / std::max(r.w, 1.0f);
    f32 ry = (m.y - r.y) / std::max(r.h, 1.0f);
    if (rx < 0.24f) return DockSide::Left;
    if (rx > 0.76f) return DockSide::Right;
    if (ry < 0.24f) return DockSide::Top;
    if (ry > 0.76f) return DockSide::Bottom;
    return DockSide::Center;
}

Rect dropPreviewRect(Rect r, DockSide side) {
    switch (side) {
    case DockSide::Left: return { r.x, r.y, r.w * 0.42f, r.h };
    case DockSide::Right: return { r.x + r.w * 0.58f, r.y, r.w * 0.42f, r.h };
    case DockSide::Top: return { r.x, r.y, r.w, r.h * 0.42f };
    case DockSide::Bottom: return { r.x, r.y + r.h * 0.58f, r.w, r.h * 0.42f };
    case DockSide::Center: return r;
    }
    return r;
}

}

void DockSpace::render(Context& ui, Str key, const Style& style, const std::function<void(Str tabId)>& drawTab) {
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    Vec2 mouse = ui.mousePos();
    hoverDropNode = 0;
    hoverDropSide = DockSide::Center;

    if (dragging) {
        for (const auto& n : nodes) {
            if (!n.isSplit && !n.lastRect.empty() && n.lastRect.contains(mouse)) {
                hoverDropNode = n.id;
                hoverDropSide = detectDropSide(n.lastRect, mouse);
                break;
            }
        }
    }
    for (auto& n : nodes) n.lastRect = {};

    auto renderNode = [&](auto&& self, u32 nodeId, f32 weight) -> void {
        u32 idx = findNode(nodeId);
        if (idx == kInvalidIndex) return;
        DockNode& node = nodes[idx];
        Id nid = hashInt(base, nodeId);

        if (node.isSplit) {
            f32 r = clampf(node.ratio, 0.12f, 0.88f);
            Style st = Style{}.grow(weight);
            if (node.vertical) st.col();
            else st.row();

            u32 childA = node.a;
            u32 childB = node.b;
            ui.box(nid, st, [&] {
                self(self, childA, r);
                Id sid = hashCombine(nid, hashId("spl"));
                f32 hv = ui.hoverAnim(sid);
                Style ss = node.vertical
                    ? Style{}.wPct(1.0f).height(5.0f).fixed().clickable(Cursor::ResizeNS)
                    : Style{}.width(5.0f).hPct(1.0f).fixed().clickable(Cursor::ResizeEW);
                ss.fill(Color::lerpOklab(t.bg, t.accent, hv * 0.7f));
                Response sr = ui.box(sid, ss);
                if (sr.pressed && ui.mouseDown(MouseBtn::Left)) {
                    Rect pr = ui.prevRect(nid);
                    f32 dim = node.vertical ? pr.h : pr.w;
                    if (dim > 40.0f) {
                        f32 delta = node.vertical ? ui.mouseDelta().y : ui.mouseDelta().x;
                        node.ratio = clampf(node.ratio + delta / dim, 0.12f, 0.88f);
                        ui.requestRedraw();
                    }
                }
                self(self, childB, 1.0f - r);
            });
            return;
        }

        node.lastRect = ui.prevRect(nid);
        Style leafSt = Style{}.grow(weight).minSize(80.0f, 80.0f)
            .fill(t.surface).round(8.0f).bdr(1.0f, t.border).clipped();

        ui.col(nid, leafSt, [&] {
            u32 closeLeaf = 0, closeTabIdx = 0;
            bool wantClose = false;
            ui.row(hashCombine(nid, hashId("tbar")), Style{}.wPct(1.0f).height(32.0f).fixed()
                .padXY(6.0f, 0.0f).spaced(3.0f).alignEnd()
                .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.border)), [&] {
                for (u32 ti = 0; ti < static_cast<u32>(node.tabs.size()); ++ti) {
                    const DockTab& dt = node.tabs[ti];
                    Id tid = hashInt(hashCombine(nid, hashId("tb")), ti + 1);
                    bool act = (node.activeTab == ti);
                    f32 hv = ui.hoverAnim(tid);
                    Color bg = act ? t.surface : t.hoverBg.withAlpha(hv * 0.6f);
                    Response tr = ui.row(tid, Style{}.height(27.0f).padXY(10.0f, 0.0f).spaced(6.0f).alignMid()
                        .round(Radius::top(6.0f))
                        .fill(bg)
                        .bdr(act ? Border::trbl(1.0f, 1.0f, 0.0f, 1.0f, t.borderStrong) : Border{})
                        .clickable(Cursor::Hand), [&] {
                        if (dt.icon != Icon::None) {
                            ui.icon(dt.icon, 12.5f, act ? t.accent : t.muted);
                        }
                        ui.text(dt.title, TextStyle{}.sz(12.0f).wt(act ? Weight::SemiBold : Weight::Regular)
                            .col(act ? t.text : t.muted));
                        if (dt.closable) {
                            if (iconButton(ui, hashCombine(tid, hashId("x")), Icon::Close, 16.0f, 9.0f, false, t.subtle, 4.0f).clicked) {
                                wantClose = true;
                                closeLeaf = nodeId;
                                closeTabIdx = ti;
                            }
                        }
                    });
                    if (tr.clicked && !wantClose) {
                        node.activeTab = ti;
                    }
                    if (tr.pressed && ui.mouseDown(MouseBtn::Left) && !dragging && !wantClose) {
                        Vec2 d = ui.mouseDelta();
                        if (d.x * d.x + d.y * d.y > 4.0f) {
                            dragging = true;
                            draggingFromNode = nodeId;
                            draggingTabIdx = ti;
                            dragTab = dt;
                        }
                    }
                }
            });
            if (wantClose) {
                removeTab(closeLeaf, closeTabIdx);
                return;
            }

            ui.col(hashCombine(nid, hashId("body")), Style{}.grow().wPct(1.0f).padAll(10.0f).clipped(), [&] {
                if (drawTab && !node.tabs.empty() && node.activeTab < node.tabs.size()) {
                    drawTab(node.tabs[node.activeTab].id);
                }
            });
        });
    };

    Style rootSt = style;
    rootSt.dir = Dir::Col;
    ui.box(base, rootSt, [&] {
        renderNode(renderNode, root, 1.0f);
    });

    if (dragging) {
        if (hoverDropNode != 0) {
            if (const DockNode* target = getNode(hoverDropNode)) {
                Rect pr = dropPreviewRect(target->lastRect, hoverDropSide);
                ui.box(Style{}.size(pr.w, pr.h).absolute(pr.x, pr.y, 4)
                    .fill(t.accent.withAlpha(0.22f)).round(8.0f).bdr(2.0f, t.accent));
            }
        }
        ui.row(Style{}.height(28.0f).padXY(12.0f, 0.0f).spaced(6.0f).alignMid()
            .absolute(mouse.x + 12.0f, mouse.y - 14.0f, 5)
            .fill(t.elevated.withAlpha(0.95f)).round(7.0f).bdr(1.0f, t.accent)
            .shd(Shadow::soft(18.0f, 0.45f)), [&] {
            if (dragTab.icon != Icon::None) ui.icon(dragTab.icon, 12.0f, t.accent);
            ui.text(dragTab.title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text));
        });
        ui.requestRedraw();

        if (!ui.mouseDown(MouseBtn::Left)) {
            if (hoverDropNode != 0) {
                moveTab(draggingFromNode, draggingTabIdx, hoverDropNode, hoverDropSide);
            } else {
                Rect rootR = ui.prevRect(base);
                if (!rootR.empty() && !rootR.contains(mouse)) {
                    wantDetach = true;
                    detachFromNode = draggingFromNode;
                    detachTabIdx = draggingTabIdx;
                }
            }
            dragging = false;
            hoverDropNode = 0;
        }
    }
}

u32 DockSpace::detachTab(App& app, u32 leafId, u32 tabIdx, const std::function<void(Context&, Str tabId)>& drawTab) {
    DockNode* src = getNode(leafId);
    if (!src || src->isSplit || tabIdx >= src->tabs.size()) return kNoWindow;
    DockTab dt = src->tabs[tabIdx];
    WindowDesc wd{};
    wd.title = dt.title;
    wd.width = 480;
    wd.height = 360;
    wd.minWidth = 260;
    wd.minHeight = 180;
    wd.frameless = false;
    wd.darkTitlebar = app.context().theme().dark;
    std::string tabIdCopy = dt.id;
    std::string titleCopy = dt.title;
    WindowId wid = app.createWindow(wd);
    if (wid == kNoWindow) return kNoWindow;
    app.setWindowBuild(wid, [this, wid, tabIdCopy, titleCopy, drawTab](Context& cui) {
        const Theme& th = cui.theme();
        cui.col(Style{}.grow().fill(th.bg), [&] {
            cui.row(Style{}.growW().height(32.0f).padXY(10.0f, 0.0f).between().alignMid()
                .fill(th.surfaceAlt).bdr(Border::bottom(1.0f, th.border)), [&] {
                cui.text(titleCopy, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(th.text));
                if (button(cui, "Dock", ButtonStyle{ .variant = BtnVariant::Ghost, .h = 22.0f, .fontSize = 11.0f, .padX = 8.0f }).clicked) {
                    cui.requestClose();
                }
            });
            cui.col(Style{}.grow().wPct(1.0f).padAll(10.0f), [&] {
                if (drawTab) drawTab(cui, tabIdCopy);
            });
        });
    });
    removeTab(leafId, tabIdx);
    detached.push_back({ std::move(dt), wid });
    return wid;
}

void DockSpace::redockWindow(App& app, u32 windowId, u32 targetLeaf) {
    for (size_t i = 0; i < detached.size(); ++i) {
        if (detached[i].windowId != windowId) continue;
        DockTab dt = std::move(detached[i].tab);
        detached.erase(detached.begin() + static_cast<ptrdiff_t>(i));
        app.destroyWindow(windowId);
        u32 leaf = targetLeaf;
        if (leaf == 0 || !getNode(leaf) || getNode(leaf)->isSplit) {
            for (const DockNode& n : nodes) {
                if (!n.isSplit) { leaf = n.id; break; }
            }
        }
        if (DockNode* dst = getNode(leaf); dst && !dst->isSplit) {
            dst->tabs.push_back(std::move(dt));
            dst->activeTab = static_cast<u32>(dst->tabs.size() - 1);
        }
        return;
    }
}

void DockSpace::renderWithWindows(App& app, Str key, const Style& style,
    const std::function<void(Str tabId)>& drawTab,
    const std::function<void(Context&, Str tabId)>& drawDetached) {
    wantDetach = false;
    render(app.context(), key, style, drawTab);
    if (wantDetach) {
        wantDetach = false;
        detachTab(app, detachFromNode, detachTabIdx, drawDetached);
    }
    for (size_t i = 0; i < detached.size();) {
        u32 wid = detached[i].windowId;
        Platform* wp = app.windowPlatform(wid);
        if (!wp || wp->shouldClose()) {
            redockWindow(app, wid);
            continue;
        }
        ++i;
    }
}

std::string DockSpace::saveLayout() const {
    std::ostringstream oss;
    oss << "LQDK1 " << root << " " << nextId << " " << nodes.size() << "\n";
    for (const auto& n : nodes) {
        oss << (n.isSplit ? 'S' : 'L') << " " << n.id << " " << (n.vertical ? 1 : 0)
            << " " << n.ratio << " " << n.a << " " << n.b << " " << n.activeTab << " " << n.tabs.size() << "\n";
        for (const auto& dt : n.tabs) {
            oss << static_cast<u32>(dt.icon) << " " << (dt.closable ? 1 : 0) << " " << dt.id << "|" << dt.title << "\n";
        }
    }
    return oss.str();
}

bool DockSpace::loadLayout(Str data) {
    std::istringstream iss((std::string(data)));
    std::string magic;
    u32 r = 0, nid = 1, cnt = 0;
    if (!(iss >> magic >> r >> nid >> cnt) || magic != "LQDK1" || cnt == 0 || cnt > 256) return false;
    std::vector<DockNode> loaded;
    loaded.reserve(cnt);
    for (u32 i = 0; i < cnt; ++i) {
        char kind = 'L';
        int vert = 0;
        size_t tcnt = 0;
        DockNode n{};
        if (!(iss >> kind >> n.id >> vert >> n.ratio >> n.a >> n.b >> n.activeTab >> tcnt)) return false;
        n.isSplit = (kind == 'S');
        n.vertical = (vert != 0);
        for (size_t ti = 0; ti < tcnt; ++ti) {
            u32 ic = 0;
            int cl = 0;
            if (!(iss >> ic >> cl)) return false;
            std::string rest;
            std::getline(iss, rest);
            if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
            size_t sep = rest.find('|');
            std::string tid = sep != std::string::npos ? rest.substr(0, sep) : rest;
            std::string ttl = sep != std::string::npos ? rest.substr(sep + 1) : tid;
            n.tabs.push_back({ tid, ttl, static_cast<Icon>(ic), cl != 0 });
        }
        loaded.push_back(std::move(n));
    }
    nodes = std::move(loaded);
    root = r;
    nextId = nid;
    dragging = false;
    return true;
}

}
