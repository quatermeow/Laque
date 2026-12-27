#include <kit.h>
#include <cstdio>

namespace laque {

void liveInspector(Context& ui, bool& open) {
    if (ui.keyPressedAny(Key::F12)) open = !open;
    ui.setInspectorEnabled(open);
    if (!open) return;

    DebugNodeInfo di{};
    bool hasNode = ui.inspectPoint(ui.mousePos(), di);
    const FrameStats& fs = ui.stats();
    const Theme& t = ui.theme();

    if (hasNode && !di.rect.empty()) {
        Rect r = di.rect;
        Rect mBox{ r.x - di.margin.l, r.y - di.margin.t, r.w + di.margin.horiz(), r.h + di.margin.vert() };
        if (di.margin.horiz() > 0.0f || di.margin.vert() > 0.0f) {
            ui.emitRect(mBox, Color::rgba(245, 166, 35, 40), {}, {}, 5);
        }
        ui.emitRect(r, Color::rgba(94, 158, 255, 36), {}, Border::all(1.0f, Color::hex(0x5E9EFF, 0.85f)), 5);
        if (di.pad.horiz() > 0.0f || di.pad.vert() > 0.0f) {
            Rect inner{ r.x + di.pad.l, r.y + di.pad.t, r.w - di.pad.horiz(), r.h - di.pad.vert() };
            if (inner.w > 0.0f && inner.h > 0.0f) {
                ui.emitRect(inner, Color::rgba(76, 195, 138, 32), {}, {}, 5);
            }
        }
    }

    ui.col(Style{}.pinRight(14.0f).pinBottom(14.0f).z(5).width(270.0f).padAll(12.0f).spaced(6.0f)
        .round(10.0f).squircle(0.6f).glass(BlurStyle::darkGlass(18.0f, 0.72f))
        .bdr(1.0f, t.borderStrong).shd(Shadow::drop(0, 14, 32, 0, Color::black(0.45f))).rim(t.rim), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            ui.text("Inspector", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            ui.text("F12", TextStyle{}.mono().sz(10.5f).col(t.muted));
        });
        char b0[96];
        std::snprintf(b0, sizeof(b0), "%.0f fps  %.2f ms  %u nodes", fs.fps, fs.frameMs, fs.nodes);
        ui.text(b0, TextStyle{}.mono().sz(11.0f).col(t.accent));
        std::snprintf(b0, sizeof(b0), "Q:%u  G:%u  T:%u  B:%u", fs.quads, fs.glyphs, fs.tris, fs.blurPasses);
        ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.muted));
        if (hasNode) {
            const char* lm = di.layout == LayoutMode::Grid ? "Grid" : "Flex";
            const char* pm = di.pos == Position::Sticky ? "Sticky" : (di.pos == Position::Absolute ? "Abs" : "Flow");
            ui.divider(false, 1.0f, t.border);
            std::snprintf(b0, sizeof(b0), "%s / %s  z=%u", lm, pm, di.layer);
            ui.text(b0, TextStyle{}.mono().sz(11.0f).col(t.text));
            std::snprintf(b0, sizeof(b0), "rect %.0f,%.0f  %.0fx%.0f", di.rect.x, di.rect.y, di.rect.w, di.rect.h);
            ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.muted));
            std::snprintf(b0, sizeof(b0), "pad  %.0f %.0f %.0f %.0f", di.pad.t, di.pad.r, di.pad.b, di.pad.l);
            ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.muted));
            std::snprintf(b0, sizeof(b0), "mgn  %.0f %.0f %.0f %.0f", di.margin.t, di.margin.r, di.margin.b, di.margin.l);
            ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.muted));
        }
    });
}

}
