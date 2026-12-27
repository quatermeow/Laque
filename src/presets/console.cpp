#include <tools.h>
#include <algorithm>
#include <string>

namespace laque {

void LogBuffer::push(LogLevel level, Str text) {
    if (entries.size() >= maxEntries && maxEntries > 0) {
        entries.erase(entries.begin());
    }
    entries.push_back({ level, std::string(text) });
    if (autoScroll) scrollToBottomReq = true;
}

void LogBuffer::clear() {
    entries.clear();
    scrollToBottomReq = false;
}

void logView(Context& ui, Str key, LogBuffer& log, const Style& style) {
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    Id listId = hashCombine(base, hashId("llist"));

    std::vector<u32> filtered;
    filtered.reserve(log.entries.size());
    for (u32 i = 0; i < static_cast<u32>(log.entries.size()); ++i) {
        const LogEntry& e = log.entries[i];
        if (e.level == LogLevel::Info && !log.showInfo) continue;
        if (e.level == LogLevel::Warn && !log.showWarn) continue;
        if (e.level == LogLevel::Error && !log.showError) continue;
        if (!log.filter.pass(e.text)) continue;
        filtered.push_back(i);
    }

    Style root = style;
    root.dir = Dir::Col;
    if (!root.bg.visible() && root.grad.kind == GradKind::None) root.fill(t.dark ? Color::hex(0x0B0E14) : Color::white());
    if (!root.radius.any()) root.round(10.0f);
    if (!root.border.any()) root.bdr(1.0f, t.border);
    root.clip = true;

    ui.col(base, root, [&] {
        ui.row(hashCombine(base, hashId("bar")), Style{}.growW().height(34.0f).fixed()
            .padXY(10.0f, 0.0f).spaced(6.0f).alignMid()
            .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.border)), [&] {
            log.filter.draw(ui, hashCombine(base, hashId("flt")), "Filter logs (-exclude)...", 200.0f);
            if (button(ui, hashCombine(base, hashId("bInf")), "Info", ButtonStyle{
                .variant = log.showInfo ? BtnVariant::Secondary : BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                log.showInfo = !log.showInfo;
            }
            if (button(ui, hashCombine(base, hashId("bWrn")), "Warn", ButtonStyle{
                .variant = log.showWarn ? BtnVariant::Secondary : BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                log.showWarn = !log.showWarn;
            }
            if (button(ui, hashCombine(base, hashId("bErr")), "Err", ButtonStyle{
                .variant = log.showError ? BtnVariant::Danger : BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                log.showError = !log.showError;
            }
            ui.spacer(1.0f);
            if (button(ui, hashCombine(base, hashId("bAuto")), "Tail", ButtonStyle{
                .variant = log.autoScroll ? BtnVariant::Primary : BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                log.autoScroll = !log.autoScroll;
                if (log.autoScroll) log.scrollToBottomReq = true;
            }
            if (button(ui, hashCombine(base, hashId("bCpy")), "Copy", ButtonStyle{
                .variant = BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                std::string all;
                for (u32 idx : filtered) {
                    const LogEntry& e = log.entries[idx];
                    all += e.level == LogLevel::Error ? "[ERR] " : (e.level == LogLevel::Warn ? "[WRN] " : "[INF] ");
                    all += e.text;
                    all += '\n';
                }
                ui.setClipboard(all);
            }
            if (button(ui, hashCombine(base, hashId("bClr")), "Clear", ButtonStyle{
                .variant = BtnVariant::Ghost, .h = 24.0f, .fontSize = 11.5f, .padX = 8.0f }).clicked) {
                log.clear();
            }
        });

        ScrollState ss = ui.scrollState(listId);
        if (log.scrollToBottomReq) {
            f32 maxY = ss.contentH > ss.viewH ? ss.contentH - ss.viewH : 0.0f;
            ui.setScrollY(listId, maxY);
            log.scrollToBottomReq = false;
        } else if (log.autoScroll && ss.contentH > ss.viewH + 24.0f && ss.y + ss.viewH < ss.contentH - 36.0f && ui.wheelDelta().y > 0.0f) {
            log.autoScroll = false;
        }

        ui.virtualList(listId, static_cast<i32>(filtered.size()), 20.0f,
            Style{}.grow().wPct(1.0f).padXY(10.0f, 6.0f), [&](i32 row) {
            const LogEntry& e = log.entries[filtered[static_cast<size_t>(row)]];
            Color fg = e.level == LogLevel::Error ? t.err : (e.level == LogLevel::Warn ? t.warn : t.text);
            Str tag = e.level == LogLevel::Error ? "ERR" : (e.level == LogLevel::Warn ? "WRN" : "INF");
            ui.row(Style{}.wPct(1.0f).height(20.0f).spaced(8.0f).alignMid().fixed(), [&] {
                ui.text(tag, TextStyle{}.mono().sz(10.5f).wt(Weight::SemiBold).col(e.level == LogLevel::Info ? t.subtle : fg));
                ui.text(e.text, TextStyle{}.mono().sz(11.5f).col(fg).trim());
            });
        });
    });
}

}
