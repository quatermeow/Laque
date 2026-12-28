#include <tools.h>
#include <cstdio>
#include <string>

namespace laque {

void metricsWindow(Context& ui, bool& open) {
    if (!open) return;
    static f32 msHist[64] = {};
    static u32 histPos = 0;
    const FrameStats& fs = ui.stats();
    msHist[histPos] = fs.frameMs;
    histPos = (histPos + 1u) % 64u;
    f32 ordered[64] = {};
    for (u32 i = 0; i < 64u; ++i) ordered[i] = msHist[(histPos + i) % 64u];

    const Theme& t = ui.theme();
    ui.col(hashId("metricsWin"), Style{}.pinLeft(14.0f).pinBottom(14.0f).z(5).width(280.0f).padAll(12.0f).spaced(8.0f)
        .round(10.0f).squircle(0.6f).glass(BlurStyle::darkGlass(18.0f, 0.78f))
        .bdr(1.0f, t.borderStrong).shd(Shadow::drop(0, 14, 32, 0, Color::black(0.45f))).rim(t.rim), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            ui.text("Metrics", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (iconButton(ui, "metClose", Icon::Close, 20.0f, 10.0f).clicked) open = false;
        });
        char b0[96];
        std::snprintf(b0, sizeof(b0), "%.0f fps  %.2f ms  %u nodes", fs.fps, fs.frameMs, fs.nodes);
        ui.text(b0, TextStyle{}.mono().sz(11.0f).col(t.accent));
        std::snprintf(b0, sizeof(b0), "Q:%u  G:%u  T:%u  Cmd:%u  B:%u", fs.quads, fs.glyphs, fs.tris, fs.drawCmds, fs.blurPasses);
        ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.muted));
        std::snprintf(b0, sizeof(b0), "Arena: %uKB / peak %uKB (%up)", fs.arenaBytes / 1024u, fs.arenaPeakBytes / 1024u, fs.arenaPages);
        ui.text(b0, TextStyle{}.mono().sz(10.5f).col(t.subtle));
        std::snprintf(b0, sizeof(b0), "Atlas: %ux%u  Keys: %zu  DupID: %u",
            ui.textEngine().atlasWidth(), ui.textEngine().atlasHeight(), ui.shortcuts().entries().size(), fs.dupIds);
        ui.text(b0, TextStyle{}.mono().sz(10.5f).col(fs.dupIds > 0 ? t.warn : t.subtle));
        sparkline(ui, { ordered, 64 }, 0.0f, 33.3f, 44.0f, t.accent, t.accent.withAlpha(0.18f));
    });
}

void styleEditor(Context& ui, bool& open) {
    if (!open) return;
    Theme t = ui.theme();
    bool changed = false;
    ui.col(hashId("styleEdWin"), Style{}.pinRight(14.0f).pinTop(52.0f).z(5).width(264.0f).padAll(12.0f).spaced(8.0f)
        .round(10.0f).squircle(0.6f).glass(BlurStyle::darkGlass(18.0f, 0.80f))
        .bdr(1.0f, t.borderStrong).shd(Shadow::drop(0, 14, 32, 0, Color::black(0.45f))).rim(t.rim), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            ui.text("Style Editor", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (iconButton(ui, "styClose", Icon::Close, 20.0f, 10.0f).clicked) open = false;
        });
        prop(ui, "Background", [&] { changed |= colorEdit(ui, "seBg", t.bg); }, 82.0f);
        prop(ui, "Surface", [&] { changed |= colorEdit(ui, "seSurf", t.surface); }, 82.0f);
        prop(ui, "Accent", [&] { changed |= colorEdit(ui, "seAcc", t.accent); }, 82.0f);
        prop(ui, "Text", [&] { changed |= colorEdit(ui, "seTxt", t.text); }, 82.0f);
        prop(ui, "Border", [&] { changed |= colorEdit(ui, "seBdr", t.border); }, 82.0f);
        ButtonStyle copySt{};
        copySt.variant = BtnVariant::Secondary;
        copySt.w = Size::grow();
        copySt.h = 26.0f;
        copySt.fontSize = 11.5f;
        if (button(ui, "Copy C++ Theme", copySt).clicked) {
            char code[320];
            std::snprintf(code, sizeof(code),
                "Theme t = obsidianDark();\nt.bg = Color::rgba(%u,%u,%u,255);\nt.surface = Color::rgba(%u,%u,%u,255);\nt.accent = Color::rgba(%u,%u,%u,255);\nt.text = Color::rgba(%u,%u,%u,255);\n",
                static_cast<u32>(t.bg.r * 255), static_cast<u32>(t.bg.g * 255), static_cast<u32>(t.bg.b * 255),
                static_cast<u32>(t.surface.r * 255), static_cast<u32>(t.surface.g * 255), static_cast<u32>(t.surface.b * 255),
                static_cast<u32>(t.accent.r * 255), static_cast<u32>(t.accent.g * 255), static_cast<u32>(t.accent.b * 255),
                static_cast<u32>(t.text.r * 255), static_cast<u32>(t.text.g * 255), static_cast<u32>(t.text.b * 255));
            ui.setClipboard(code);
        }
    });
    if (changed) ui.setTheme(t);
}

void eventLogWindow(Context& ui, bool& open) {
    ui.setEventLogEnabled(open);
    if (!open) return;
    const Theme& t = ui.theme();
    u32 cnt = ui.eventLogCount();
    ui.col(hashId("evLogWin"), Style{}.pinLeft(14.0f).pinTop(52.0f).z(5).width(280.0f).height(240.0f).padAll(12.0f).spaced(6.0f)
        .round(10.0f).squircle(0.6f).glass(BlurStyle::darkGlass(18.0f, 0.80f))
        .bdr(1.0f, t.borderStrong).shd(Shadow::drop(0, 14, 32, 0, Color::black(0.45f))).rim(t.rim), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            ui.text("Event Log", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            ui.row(Style{}.spaced(4.0f), [&] {
                if (button(ui, hashId("evClr"), "Clear", ButtonStyle{ .variant = BtnVariant::Ghost, .h = 20.0f, .fontSize = 10.5f, .padX = 6.0f }).clicked) ui.clearEventLog();
                if (iconButton(ui, "evClose", Icon::Close, 20.0f, 10.0f).clicked) open = false;
            });
        });
        ui.scroll("evLogScr", Style{}.grow().wPct(1.0f), [&] {
            if (cnt == 0) {
                ui.text("No events logged yet", TextStyle{}.mono().sz(11.0f).col(t.subtle));
            } else {
                for (u32 i = cnt; i > 0; --i) {
                    ui.text(ui.eventLogItem(i - 1), TextStyle{}.mono().sz(10.5f).col(t.muted).trim());
                }
            }
        });
    });
}

}
