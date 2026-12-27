#include "ui/internal.h"
#include <widgets.h>
#include <cmath>

namespace laque {

void sparkline(Context& ui, Span<const f32> values, f32 minV, f32 maxV, f32 height, Color stroke, Color fill) {
    const Theme& t = ui.theme();
    Color lineCol = stroke.visible() ? stroke : t.accent;
    Color fillCol = fill.visible() ? fill : lineCol.withAlpha(0.14f);
    f32 range = maxV > minV ? maxV - minV : 1.0f;

    std::vector<f32> pts(values.begin(), values.end());
    Id id = ui.autoId();
    ui.addCustomNode(id, Style{}.growW().height(height).fill(t.dark ? Color::rgba(0, 0, 0, 68) : Color::hex(0xEAEAE6))
        .round(5.0f).bdr(1.0f, t.border).clipped(),
        [pts = std::move(pts), minV, range, lineCol, fillCol](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            if (pts.size() < 2 || r.w < 4.0f || r.h < 4.0f) return;
            Rect c = intersectRect(clip, r.inset(1.0f));
            f32 padY = 4.0f;
            f32 usableH = r.h - padY * 2.0f;
            f32 stepX = r.w / static_cast<f32>(pts.size() - 1);
            u32 linePack = lineCol.pack();
            u32 lineZero = lineCol.withAlpha(0.0f).pack();
            u32 fillTop = fillCol.pack();
            u32 fillBot = fillCol.withAlpha(0.0f).pack();

            auto vert = [&](f32 x, f32 y, u32 col) -> TriVert {
                return { x, y, col, c.x, c.y, c.w, c.h };
            };

            for (size_t i = 0; i + 1 < pts.size(); ++i) {
                f32 t0 = clampf((pts[i] - minV) / range, 0.0f, 1.0f);
                f32 t1 = clampf((pts[i + 1] - minV) / range, 0.0f, 1.0f);
                f32 x0 = r.x + static_cast<f32>(i) * stepX;
                f32 x1 = r.x + static_cast<f32>(i + 1) * stepX;
                f32 y0 = r.bottom() - padY - t0 * usableH;
                f32 y1 = r.bottom() - padY - t1 * usableH;

                dui.emitTri(vert(x0, y0, fillTop), vert(x1, y1, fillTop), vert(x1, r.bottom(), fillBot), layer);
                dui.emitTri(vert(x0, y0, fillTop), vert(x1, r.bottom(), fillBot), vert(x0, r.bottom(), fillBot), layer);

                f32 dx = x1 - x0;
                f32 dy = y1 - y0;
                f32 len = std::sqrt(dx * dx + dy * dy);
                if (len < 0.001f) continue;
                f32 nx = -dy / len;
                f32 ny = dx / len;
                f32 hw = 0.75f;
                f32 aa = 0.75f;
                dui.emitTri(vert(x0 + nx * hw, y0 + ny * hw, linePack), vert(x1 + nx * hw, y1 + ny * hw, linePack), vert(x1 - nx * hw, y1 - ny * hw, linePack), layer);
                dui.emitTri(vert(x0 + nx * hw, y0 + ny * hw, linePack), vert(x1 - nx * hw, y1 - ny * hw, linePack), vert(x0 - nx * hw, y0 - ny * hw, linePack), layer);
                dui.emitTri(vert(x0 + nx * hw, y0 + ny * hw, linePack), vert(x0 + nx * (hw + aa), y0 + ny * (hw + aa), lineZero), vert(x1 + nx * (hw + aa), y1 + ny * (hw + aa), lineZero), layer);
                dui.emitTri(vert(x0 + nx * hw, y0 + ny * hw, linePack), vert(x1 + nx * (hw + aa), y1 + ny * (hw + aa), lineZero), vert(x1 + nx * hw, y1 + ny * hw, linePack), layer);
                dui.emitTri(vert(x0 - nx * hw, y0 - ny * hw, linePack), vert(x1 - nx * hw, y1 - ny * hw, linePack), vert(x1 - nx * (hw + aa), y1 - ny * (hw + aa), lineZero), layer);
                dui.emitTri(vert(x0 - nx * hw, y0 - ny * hw, linePack), vert(x1 - nx * (hw + aa), y1 - ny * (hw + aa), lineZero), vert(x0 - nx * (hw + aa), y0 - ny * (hw + aa), lineZero), layer);
            }
        });
    ui.endNode();
}

}
