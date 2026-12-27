#include <kit.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace laque {

namespace {

f32 nodeHeight(const GraphNode& n) {
    size_t rows = std::max(n.inputs.size(), n.outputs.size());
    return 34.0f + static_cast<f32>(rows) * 24.0f + 12.0f;
}

Vec2 pinWorldPos(const GraphNode& n, const GraphPin& p, size_t idx) {
    f32 y = n.pos.y + 34.0f + static_cast<f32>(idx) * 24.0f + 12.0f;
    return { p.output ? (n.pos.x + n.width) : n.pos.x, y };
}

bool findPin(const std::vector<GraphNode>& nodes, Id id, Vec2& outPos, bool& outOutput, Color& outColor) {
    for (const auto& n : nodes) {
        for (size_t i = 0; i < n.inputs.size(); ++i) {
            if (n.inputs[i].id == id) {
                outPos = pinWorldPos(n, n.inputs[i], i);
                outOutput = false;
                outColor = n.inputs[i].color;
                return true;
            }
        }
        for (size_t i = 0; i < n.outputs.size(); ++i) {
            if (n.outputs[i].id == id) {
                outPos = pinWorldPos(n, n.outputs[i], i);
                outOutput = true;
                outColor = n.outputs[i].color;
                return true;
            }
        }
    }
    return false;
}

}

void nodeGraph(Context& ui, Str key, const Style& style, std::vector<GraphNode>& nodes,
    std::vector<GraphLink>& links, NodeGraphState& state) {
    state.changed = false;
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    Rect area = ui.prevRect(base);
    Vec2 mouse = ui.mousePos();

    std::vector<GraphNode> nodesCopy = nodes;
    std::vector<GraphLink> linksCopy = links;
    Vec2 pan = state.pan;
    Id linkFrom = state.linkingFromPin;
    bool linkFromOut = state.linkingFromOutput;
    Color linkCol = state.linkingColor;
    Color gridCol = t.dark ? Color::rgba(255, 255, 255, 16) : Color::rgba(0, 0, 0, 16);
    Color gridSub = t.dark ? Color::rgba(255, 255, 255, 7) : Color::rgba(0, 0, 0, 7);

    Style root = style;
    if (!root.bg.visible()) root.fill(t.dark ? Color::hex(0x0A0D12) : Color::hex(0xF1F1EE));
    if (!root.radius.any()) root.round(12.0f);
    if (!root.border.any()) root.bdr(1.0f, t.border);
    root.clip = true;
    root.interactive = true;

    Response bgResp = ui.box(base, root, [&] {
        ui.canvas(hashCombine(base, hashId("wires")), Style{}.absolute(0.0f, 0.0f).wPct(1.0f).hPct(1.0f),
            [nodesCopy, linksCopy, pan, linkFrom, linkFromOut, linkCol, mouse, gridCol, gridSub](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
                f32 step = 28.0f;
                f32 ox = std::fmod(pan.x, step);
                if (ox < 0.0f) ox += step;
                f32 oy = std::fmod(pan.y, step);
                if (oy < 0.0f) oy += step;
                for (f32 x = r.x + ox; x < r.right(); x += step) {
                    i32 gi = static_cast<i32>(std::round((x - r.x - pan.x) / step));
                    Color gc = (gi % 4 == 0) ? gridCol : gridSub;
                    Path l;
                    l.moveTo(x, r.y).lineTo(x, r.bottom());
                    l.stroke(c, 1.0f, gc, clip, layer, 0.25f, cr);
                }
                for (f32 y = r.y + oy; y < r.bottom(); y += step) {
                    i32 gi = static_cast<i32>(std::round((y - r.y - pan.y) / step));
                    Color gc = (gi % 4 == 0) ? gridCol : gridSub;
                    Path l;
                    l.moveTo(r.x, y).lineTo(r.right(), y);
                    l.stroke(c, 1.0f, gc, clip, layer, 0.25f, cr);
                }

                auto drawWire = [&](Vec2 a, Vec2 b, Color col, f32 width) {
                    f32 dx = std::max(46.0f, std::fabs(b.x - a.x) * 0.48f);
                    Path p;
                    p.moveTo(a).cubicTo({ a.x + dx, a.y }, { b.x - dx, b.y }, b, 22);
                    p.stroke(c, width + 3.0f, col.withAlpha(0.16f), clip, layer, 1.0f, cr);
                    p.stroke(c, width, col, clip, layer, 0.85f, cr);
                };

                for (const auto& lk : linksCopy) {
                    Vec2 pA{}, pB{};
                    bool oA = false, oB = false;
                    Color cA{}, cB{};
                    if (findPin(nodesCopy, lk.fromPin, pA, oA, cA) && findPin(nodesCopy, lk.toPin, pB, oB, cB)) {
                        Vec2 a = { r.x + pan.x + pA.x, r.y + pan.y + pA.y };
                        Vec2 b = { r.x + pan.x + pB.x, r.y + pan.y + pB.y };
                        drawWire(a, b, lk.color, 2.2f);
                    }
                }
                if (linkFrom != kNoId) {
                    Vec2 pA{};
                    bool oA = false;
                    Color cA{};
                    if (findPin(nodesCopy, linkFrom, pA, oA, cA)) {
                        Vec2 a = { r.x + pan.x + pA.x, r.y + pan.y + pA.y };
                        if (linkFromOut) drawWire(a, mouse, linkCol, 2.0f);
                        else drawWire(mouse, a, linkCol, 2.0f);
                    }
                }
            });

        for (size_t ni = 0; ni < nodes.size(); ++ni) {
            GraphNode& n = nodes[ni];
            f32 nh = nodeHeight(n);
            f32 nx = state.pan.x + n.pos.x;
            f32 ny = state.pan.y + n.pos.y;
            bool sel = (state.selectedNode == n.id);
            Id nid = hashCombine(base, n.id);

            ui.col(nid, Style{}.size(n.width, nh).absolute(nx, ny, 1)
                .fill(t.dark ? Color::hex(0x141820).withAlpha(0.95f) : Color::white().withAlpha(0.96f))
                .round(10.0f)
                .bdr(sel ? 1.5f : 1.0f, sel ? n.headerColor : t.borderStrong)
                .shd(Shadow::drop(0.0f, 10.0f, 24.0f, 0.0f, Color::black(t.dark ? 0.48f : 0.14f)))
                .clipped(), [&] {
                Response hdr = ui.row(hashCombine(nid, hashId("hdr")), Style{}.wPct(1.0f).height(32.0f)
                    .padXY(11.0f, 0.0f).between().alignMid()
                    .fillV(n.headerColor.withAlpha(0.32f), n.headerColor.withAlpha(0.10f))
                    .bdr(Border::bottom(1.0f, n.headerColor.withAlpha(0.35f)))
                    .clickable(Cursor::Hand), [&] {
                    ui.text(n.title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text).trim());
                    if (!n.subtitle.empty()) {
                        ui.text(n.subtitle, TextStyle{}.mono().sz(10.0f).col(t.subtle));
                    }
                });
                if (hdr.pressed && ui.mouseClicked(MouseBtn::Left)) {
                    state.selectedNode = n.id;
                    state.draggingNode = n.id;
                    state.dragOffset = { mouse.x - (area.x + nx), mouse.y - (area.y + ny) };
                }

                size_t rows = std::max(n.inputs.size(), n.outputs.size());
                ui.col(Style{}.wPct(1.0f).padXY(0.0f, 6.0f), [&] {
                    for (size_t ri = 0; ri < rows; ++ri) {
                        ui.row(Style{}.wPct(1.0f).height(24.0f).between().alignMid(), [&] {
                            if (ri < n.inputs.size()) {
                                const GraphPin& pin = n.inputs[ri];
                                Response pr = ui.row(hashCombine(nid, pin.id), Style{}.height(24.0f).padXY(8.0f, 0.0f).spaced(6.0f).alignMid().clickable(), [&] {
                                    ui.box(Style{}.size(9.0f, 9.0f).pill().fill(pin.color).bdr(1.5f, t.bg));
                                    ui.text(pin.name, TextStyle{}.sz(11.5f).col(t.muted));
                                });
                                if (pr.clicked) {
                                    if (state.linkingFromPin != kNoId && state.linkingFromOutput) {
                                        links.push_back({ state.linkingFromPin, pin.id, state.linkingColor });
                                        state.linkingFromPin = kNoId;
                                        state.changed = true;
                                    } else {
                                        state.linkingFromPin = pin.id;
                                        state.linkingFromOutput = false;
                                        state.linkingColor = pin.color;
                                    }
                                }
                                if (pr.rightClicked) {
                                    links.erase(std::remove_if(links.begin(), links.end(), [&](const GraphLink& l) {
                                        return l.toPin == pin.id;
                                    }), links.end());
                                    state.changed = true;
                                }
                            } else {
                                ui.box(Style{}.width(1.0f).height(1.0f));
                            }
                            if (ri < n.outputs.size()) {
                                const GraphPin& pin = n.outputs[ri];
                                Response pr = ui.row(hashCombine(nid, pin.id), Style{}.height(24.0f).padXY(8.0f, 0.0f).spaced(6.0f).alignMid().clickable(), [&] {
                                    ui.text(pin.name, TextStyle{}.sz(11.5f).col(t.muted));
                                    ui.box(Style{}.size(9.0f, 9.0f).pill().fill(pin.color).bdr(1.5f, t.bg));
                                });
                                if (pr.clicked) {
                                    if (state.linkingFromPin != kNoId && !state.linkingFromOutput) {
                                        links.push_back({ pin.id, state.linkingFromPin, pin.color });
                                        state.linkingFromPin = kNoId;
                                        state.changed = true;
                                    } else {
                                        state.linkingFromPin = pin.id;
                                        state.linkingFromOutput = true;
                                        state.linkingColor = pin.color;
                                    }
                                }
                                if (pr.rightClicked) {
                                    links.erase(std::remove_if(links.begin(), links.end(), [&](const GraphLink& l) {
                                        return l.fromPin == pin.id;
                                    }), links.end());
                                    state.changed = true;
                                }
                            }
                        });
                    }
                });
            });
        }
    });

    if (state.draggingNode != kNoId) {
        if (ui.mouseDown(MouseBtn::Left)) {
            for (auto& n : nodes) {
                if (n.id == state.draggingNode) {
                    n.pos.x = mouse.x - area.x - state.pan.x - state.dragOffset.x;
                    n.pos.y = mouse.y - area.y - state.pan.y - state.dragOffset.y;
                    state.changed = true;
                    ui.requestRedraw();
                    break;
                }
            }
        } else {
            state.draggingNode = kNoId;
        }
    } else if (bgResp.pressed && ui.mouseClicked(MouseBtn::Left)) {
        state.panning = true;
        state.panStartMouse = mouse;
        state.panStartVal = state.pan;
        if (state.linkingFromPin != kNoId) state.linkingFromPin = kNoId;
    }
    if (state.panning) {
        if (ui.mouseDown(MouseBtn::Left)) {
            state.pan.x = state.panStartVal.x + (mouse.x - state.panStartMouse.x);
            state.pan.y = state.panStartVal.y + (mouse.y - state.panStartMouse.y);
            ui.requestRedraw();
        } else {
            state.panning = false;
        }
    }
    if (ui.keyPressed(Key::Escape)) state.linkingFromPin = kNoId;
}

bool curveEditor(Context& ui, Str key, Vec2& p1, Vec2& p2, f32 height, Color lineCol) {
    const Theme& t = ui.theme();
    Color lc = lineCol.visible() ? lineCol : t.accent;
    Id id = ui.makeId(key);
    Id id1 = hashCombine(id, hashId("p1"));
    Id id2 = hashCombine(id, hashId("p2"));
    bool changed = false;
    Rect area = ui.prevRect(id);
    Vec2 mouse = ui.mousePos();
    f32 pad = 16.0f;

    auto toLocal = [&](Vec2 p) -> Vec2 {
        return { pad + p.x * std::max(area.w - pad * 2.0f, 1.0f), pad + (1.0f - p.y) * std::max(area.h - pad * 2.0f, 1.0f) };
    };

    if (ui.pressed(id1) && ui.mouseDown(MouseBtn::Left) && area.w > pad * 2.0f) {
        p1.x = clampf((mouse.x - area.x - pad) / (area.w - pad * 2.0f), 0.0f, 1.0f);
        p1.y = clampf(1.0f - (mouse.y - area.y - pad) / (area.h - pad * 2.0f), -0.3f, 1.3f);
        changed = true;
    }
    if (ui.pressed(id2) && ui.mouseDown(MouseBtn::Left) && area.w > pad * 2.0f) {
        p2.x = clampf((mouse.x - area.x - pad) / (area.w - pad * 2.0f), 0.0f, 1.0f);
        p2.y = clampf(1.0f - (mouse.y - area.y - pad) / (area.h - pad * 2.0f), -0.3f, 1.3f);
        changed = true;
    }

    Vec2 cp1 = p1, cp2 = p2;
    Color gCol = t.dark ? Color::rgba(255, 255, 255, 16) : Color::rgba(0, 0, 0, 14);
    Color hCol = t.muted.withAlpha(0.5f);
    ui.col(Style{}.wPct(1.0f).spaced(6.0f), [&] {
        ui.box(id, Style{}.wPct(1.0f).height(height).fill(t.dark ? Color::hex(0x0C1016) : Color::hex(0xF3F3F0))
            .round(10.0f).bdr(1.0f, t.border).clipped(), [&] {
            ui.canvas(hashCombine(id, hashId("cv")), Style{}.absolute(0.0f, 0.0f).wPct(1.0f).hPct(1.0f),
                [cp1, cp2, pad, lc, gCol, hCol](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
                    f32 iw = std::max(r.w - pad * 2.0f, 1.0f);
                    f32 ih = std::max(r.h - pad * 2.0f, 1.0f);
                    auto mapPt = [&](Vec2 p) -> Vec2 { return { r.x + pad + p.x * iw, r.y + pad + (1.0f - p.y) * ih }; };
                    for (int i = 0; i <= 4; ++i) {
                        f32 f = static_cast<f32>(i) * 0.25f;
                        Path gv, gh;
                        gv.moveTo(mapPt({ f, 0.0f })).lineTo(mapPt({ f, 1.0f }));
                        gv.stroke(c, 1.0f, gCol, clip, layer, 0.3f, cr);
                        gh.moveTo(mapPt({ 0.0f, f })).lineTo(mapPt({ 1.0f, f }));
                        gh.stroke(c, 1.0f, gCol, clip, layer, 0.3f, cr);
                    }
                    Vec2 s = mapPt({ 0.0f, 0.0f }), e = mapPt({ 1.0f, 1.0f });
                    Vec2 a = mapPt(cp1), b = mapPt(cp2);
                    Path l1, l2;
                    l1.moveTo(s).lineTo(a).stroke(c, 1.2f, hCol, clip, layer, 0.5f, cr);
                    l2.moveTo(e).lineTo(b).stroke(c, 1.2f, hCol, clip, layer, 0.5f, cr);
                    Path curve;
                    curve.moveTo(s).cubicTo(a, b, e, 30);
                    curve.stroke(c, 5.0f, lc.withAlpha(0.16f), clip, layer, 1.0f, cr);
                    curve.stroke(c, 2.4f, lc, clip, layer, 0.85f, cr);
                });

            Vec2 hp1 = toLocal(p1), hp2 = toLocal(p2);
            ui.box(id1, Style{}.size(14.0f, 14.0f).absolute(hp1.x - 7.0f, hp1.y - 7.0f, 1)
                .pill().fill(lc).bdr(2.0f, Color::white()).clickable(Cursor::Hand));
            ui.box(id2, Style{}.size(14.0f, 14.0f).absolute(hp2.x - 7.0f, hp2.y - 7.0f, 1)
                .pill().fill(Color::white()).bdr(2.0f, lc).clickable(Cursor::Hand));
        });
        char buf[48];
        std::snprintf(buf, sizeof(buf), "bezier(%.2f, %.2f, %.2f, %.2f)", p1.x, p1.y, p2.x, p2.y);
        ui.text(buf, TextStyle{}.mono().sz(10.5f).col(t.subtle));
    });
    return changed;
}

}
