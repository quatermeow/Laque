#include "core/flatmap.h"
#include <tools.h>
#include <algorithm>
#include <cmath>

namespace laque {

namespace {

FlatMap<f32>& tipHoverTime() {
    static FlatMap<f32> map;
    return map;
}

}

void richTooltip(Context& ui, Id id, Rect anchor, f32 delaySec, f32 maxWidth, const Context::Fn& body) {
    if (!body) return;
    f32& elapsed = tipHoverTime().getOrInsert(id);
    if (anchor.contains(ui.mousePos())) {
        elapsed += ui.deltaTime();
        if (elapsed < delaySec) {
            ui.requestRedraw();
            return;
        }
    } else {
        elapsed = 0.0f;
        return;
    }

    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();
    f32 px = clampf(anchor.x, 8.0f, std::max(8.0f, vp.x - maxWidth - 8.0f));
    f32 py = anchor.bottom() + 8.0f;
    if (py + 96.0f > vp.y) py = std::max(8.0f, anchor.y - 96.0f);

    ui.col(hashCombine(id, hashId("rtip")), Style{}.maxSize(maxWidth, 320.0f).padAll(10.0f).spaced(6.0f)
        .absolute(px, py, 5)
        .fill(t.elevated.withAlpha(0.96f)).round(9.0f).bdr(1.0f, t.borderStrong)
        .glassBlur(16.0f).shd(Shadow::drop(0.0f, 12.0f, 28.0f, -4.0f, Color::black(0.55f))).rim(t.rim), body);
}

void richTooltip(Context& ui, Str key, Rect anchor, f32 delaySec, f32 maxWidth, const Context::Fn& body) {
    richTooltip(ui, ui.makeId(key), anchor, delaySec, maxWidth, body);
}

bool splitPaneReset(Context& ui, Id id, bool vertical, f32& value, f32 minV, f32 maxV, f32 defaultValue, f32 thickness) {
    f32 prev = value;
    bool ch = splitPane(ui, id, vertical, value, minV, maxV, thickness);
    if (ui.queryResponse(id).doubleClicked) {
        value = clampf(defaultValue, minV, maxV);
        ui.requestRedraw();
        return std::fabs(value - prev) > 0.01f;
    }
    return ch;
}

}
