#include "ui/iconpen.h"

namespace laque {

void emitIconGeometry(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, u8 layer) {
    emitIconGeometryXform(ctx, icon, r, color, clip, clipRad, 0.0f, { 1.0f, 1.0f }, 1.0f, 0.0f, layer);
}

void emitIconGeometryXform(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, f32 rotDeg, Vec2 scale, f32 strokeMul, f32 emissive, u8 layer) {
    if (icon == Icon::None || !color.visible() || r.empty()) return;
    if (intersectRect(r.outset(r.w), clip).empty()) return;
    f32 side = r.w < r.h ? r.w : r.h;
    f32 effStroke = strokeMul > 0.1f ? strokeMul : 1.0f;
    if (std::fabs(effStroke - 1.0f) < 0.01f && side <= 64.0f &&
        tryEmitIconFromAtlas(ctx, icon, r, color, clip, clipRad, rotDeg, scale, emissive, layer)) {
        return;
    }
    Rect sq = { r.x + (r.w - side) * 0.5f, r.y + (r.h - side) * 0.5f, side, side };
    f32 rad = rotDeg * 0.0174532925f;
    IconPen p{ ctx, sq, clip, clipRad, layer, color, color.pack(), color.withAlpha(0.0f).pack(), side / 24.0f,
        std::cos(rad), std::sin(rad), scale.x, scale.y, effStroke, emissive, nullptr, 0, 0, 0 };
    emitIconShapes(p, icon);
}

void emitIconShapes(const IconPen& p, Icon icon) {
    if (emitExtraIcon(p, icon)) return;

    switch (icon) {
    case Icon::None:
        break;
    case Icon::Logo: {
        p.line(6, 4, 6, 18, 2.4f);
        p.line(6, 18, 17, 18, 2.4f);
        p.disc(17.5f, 8.0f, 2.3f);
        break;
    }
    case Icon::Folder: {
        const f32 pts[] = { 3, 6, 9, 6, 11, 8, 21, 8, 21, 19, 3, 19 };
        p.poly(pts, 6, 1.6f, true);
        break;
    }
    case Icon::FolderOpen: {
        const f32 back[] = { 3, 18, 3, 6, 9, 6, 11, 8, 20, 8, 20, 11 };
        p.poly(back, 6, 1.6f, false);
        const f32 front[] = { 3, 19, 6, 11, 22, 11, 19, 19 };
        p.poly(front, 4, 1.6f, true);
        break;
    }
    case Icon::File: {
        const f32 pts[] = { 6, 3, 14, 3, 19, 8, 19, 21, 6, 21 };
        p.poly(pts, 5, 1.55f, true);
        p.line(14, 3, 14, 8, 1.4f);
        p.line(14, 8, 19, 8, 1.4f);
        break;
    }
    case Icon::FileCode: {
        const f32 pts[] = { 6, 3, 14, 3, 19, 8, 19, 21, 6, 21 };
        p.poly(pts, 5, 1.5f, true);
        p.line(11, 12, 9, 14.5f, 1.5f);
        p.line(9, 14.5f, 11, 17, 1.5f);
        p.line(14, 12, 16, 14.5f, 1.5f);
        p.line(16, 14.5f, 14, 17, 1.5f);
        break;
    }
    case Icon::FileText: {
        const f32 pts[] = { 6, 3, 14, 3, 19, 8, 19, 21, 6, 21 };
        p.poly(pts, 5, 1.5f, true);
        p.line(9.5f, 12, 15.5f, 12, 1.4f);
        p.line(9.5f, 15.5f, 15.5f, 15.5f, 1.4f);
        p.line(9.5f, 18.5f, 13.0f, 18.5f, 1.4f);
        break;
    }
    case Icon::FileGear: {
        p.ring(12, 12, 4.2f, 1.6f, 12);
        p.ring(12, 12, 7.6f, 1.2f, 8);
        break;
    }
    case Icon::Search: {
        p.ring(10.5f, 10.5f, 6.2f, 1.75f, 18);
        p.line(15.2f, 15.2f, 20.0f, 20.0f, 1.9f);
        break;
    }
    case Icon::GitBranch: {
        p.ring(7, 6, 2.2f, 1.5f, 12);
        p.ring(7, 18, 2.2f, 1.5f, 12);
        p.ring(17, 8, 2.2f, 1.5f, 12);
        p.line(7, 8.2f, 7, 15.8f, 1.6f);
        p.line(7, 14.5f, 15.4f, 9.5f, 1.6f);
        break;
    }
    case Icon::Play: {
        p.fillTri(7.5f, 5.0f, 19.0f, 12.0f, 7.5f, 19.0f);
        p.line(7.5f, 5.0f, 19.0f, 12.0f, 1.2f);
        p.line(19.0f, 12.0f, 7.5f, 19.0f, 1.2f);
        p.line(7.5f, 19.0f, 7.5f, 5.0f, 1.2f);
        break;
    }
    case Icon::Bug: {
        p.ring(12, 13, 4.8f, 1.5f, 14);
        p.line(9.5f, 6.5f, 14.5f, 6.5f, 1.5f);
        p.line(4.5f, 12, 7.2f, 12, 1.4f);
        p.line(16.8f, 12, 19.5f, 12, 1.4f);
        p.line(5.5f, 17, 7.8f, 15.2f, 1.4f);
        p.line(18.5f, 17, 16.2f, 15.2f, 1.4f);
        break;
    }
    case Icon::Terminal: {
        p.box(3, 5, 21, 19, 1.55f);
        p.line(7, 9.5f, 10.5f, 12.5f, 1.6f);
        p.line(10.5f, 12.5f, 7, 15.5f, 1.6f);
        p.line(12.5f, 15.5f, 17, 15.5f, 1.6f);
        break;
    }
    case Icon::Settings: {
        p.ring(12.0f, 12.0f, 6.2f, 3.1f, 16);
        for (int i = 0; i < 8; ++i) {
            f32 a = static_cast<f32>(i) * 0.78539816f;
            p.line(12.0f + std::cos(a) * 6.5f, 12.0f + std::sin(a) * 6.5f,
                   12.0f + std::cos(a) * 9.3f, 12.0f + std::sin(a) * 9.3f, 3.0f);
        }
        break;
    }
    case Icon::SplitH: {
        p.box(3.5f, 4.5f, 20.5f, 19.5f, 1.55f);
        p.line(12, 4.5f, 12, 19.5f, 1.55f);
        break;
    }
    case Icon::Sidebar: {
        p.box(3.5f, 4.5f, 20.5f, 19.5f, 1.55f);
        p.line(9.5f, 4.5f, 9.5f, 19.5f, 1.55f);
        break;
    }
    case Icon::PanelBottom: {
        p.box(3.5f, 4.5f, 20.5f, 19.5f, 1.55f);
        p.line(3.5f, 14.5f, 20.5f, 14.5f, 1.55f);
        break;
    }
    case Icon::ChevronRight: {
        p.line(9, 6, 15, 12, 1.75f);
        p.line(15, 12, 9, 18, 1.75f);
        break;
    }
    case Icon::ChevronDown: {
        p.line(6, 9, 12, 15, 1.75f);
        p.line(12, 15, 18, 9, 1.75f);
        break;
    }
    case Icon::ChevronUp: {
        p.line(6, 15, 12, 9, 1.75f);
        p.line(12, 9, 18, 15, 1.75f);
        break;
    }
    case Icon::CaretDown: {
        p.fillTri(5.0f, 8.0f, 19.0f, 8.0f, 12.0f, 17.5f);
        break;
    }
    case Icon::CaretLeft: {
        p.fillTri(16.5f, 5.0f, 16.5f, 19.0f, 7.0f, 12.0f);
        break;
    }
    case Icon::CaretRight: {
        p.fillTri(7.5f, 5.0f, 17.0f, 12.0f, 7.5f, 19.0f);
        break;
    }
    case Icon::Close: {
        p.line(7, 7, 17, 17, 1.75f);
        p.line(17, 7, 7, 17, 1.75f);
        break;
    }
    case Icon::Plus: {
        p.line(12, 5.5f, 12, 18.5f, 1.75f);
        p.line(5.5f, 12, 18.5f, 12, 1.75f);
        break;
    }
    case Icon::Minus: {
        p.line(6, 12, 18, 12, 1.75f);
        break;
    }
    case Icon::Maximize: {
        p.box(6.5f, 6.5f, 17.5f, 17.5f, 1.6f);
        break;
    }
    case Icon::Restore: {
        p.box(6, 9, 15, 18, 1.5f);
        p.line(9, 9, 9, 6, 1.5f);
        p.line(9, 6, 18, 6, 1.5f);
        p.line(18, 6, 18, 15, 1.5f);
        p.line(18, 15, 15, 15, 1.5f);
        break;
    }
    case Icon::Check: {
        p.line(5.5f, 12.5f, 10, 17, 2.0f);
        p.line(10, 17, 18.5f, 7.5f, 2.0f);
        break;
    }
    case Icon::Warn: {
        const f32 pts[] = { 12, 4, 21, 19.5f, 3, 19.5f };
        p.poly(pts, 3, 1.6f, true);
        p.line(12, 9.5f, 12, 14.0f, 1.6f);
        p.disc(12, 16.8f, 0.9f);
        break;
    }
    case Icon::Error: {
        p.ring(12, 12, 8.2f, 1.6f, 18);
        p.line(9, 9, 15, 15, 1.6f);
        p.line(15, 9, 9, 15, 1.6f);
        break;
    }
    case Icon::Info: {
        p.ring(12, 12, 8.2f, 1.6f, 18);
        p.line(12, 11, 12, 16.2f, 1.6f);
        p.disc(12, 8.0f, 0.9f);
        break;
    }
    case Icon::Sun: {
        p.ring(12, 12, 4.2f, 1.6f, 14);
        for (int i = 0; i < 8; ++i) {
            f32 a = static_cast<f32>(i) * 0.78539816f;
            p.line(12 + std::cos(a) * 6.8f, 12 + std::sin(a) * 6.8f,
                   12 + std::cos(a) * 9.5f, 12 + std::sin(a) * 9.5f, 1.6f);
        }
        break;
    }
    case Icon::Moon: {
        for (int i = 0; i < 12; ++i) {
            f32 a0 = 0.8f + static_cast<f32>(i) * 0.35f;
            f32 a1 = a0 + 0.35f;
            p.line(12 + std::cos(a0) * 7.4f, 12 + std::sin(a0) * 7.4f,
                   12 + std::cos(a1) * 7.4f, 12 + std::sin(a1) * 7.4f, 1.75f);
        }
        p.line(17.1f, 17.3f, 11.2f, 13.0f, 1.55f);
        p.line(11.2f, 13.0f, 11.0f, 6.2f, 1.55f);
        break;
    }
    case Icon::Sparkle: {
        p.line(12, 3.5f, 12, 20.5f, 1.7f);
        p.line(3.5f, 12, 20.5f, 12, 1.7f);
        p.line(6.5f, 6.5f, 17.5f, 17.5f, 1.3f);
        p.line(17.5f, 6.5f, 6.5f, 17.5f, 1.3f);
        break;
    }
    case Icon::Refresh: {
        for (int i = 0; i < 12; ++i) {
            f32 a0 = 0.5f + static_cast<f32>(i) * 0.42f;
            f32 a1 = a0 + 0.42f;
            p.line(12 + std::cos(a0) * 7.2f, 12 + std::sin(a0) * 7.2f,
                   12 + std::cos(a1) * 7.2f, 12 + std::sin(a1) * 7.2f, 1.65f);
        }
        p.line(18.2f, 4.5f, 18.2f, 9.2f, 1.6f);
        p.line(18.2f, 9.2f, 13.5f, 9.2f, 1.6f);
        break;
    }
    case Icon::Save: {
        const f32 pts[] = { 5, 4, 16.5f, 4, 20, 7.5f, 20, 20, 5, 20 };
        p.poly(pts, 5, 1.55f, true);
        p.box(8.5f, 4, 15.5f, 9, 1.4f);
        p.box(8, 13.5f, 17, 20, 1.4f);
        break;
    }
    case Icon::Command: {
        p.box(9, 9, 15, 15, 1.5f);
        p.ring(6.8f, 6.8f, 2.5f, 1.5f, 10);
        p.ring(17.2f, 6.8f, 2.5f, 1.5f, 10);
        p.ring(6.8f, 17.2f, 2.5f, 1.5f, 10);
        p.ring(17.2f, 17.2f, 2.5f, 1.5f, 10);
        break;
    }
    case Icon::Extensions: {
        p.box(4, 11, 12, 19, 1.55f);
        p.box(12, 11, 20, 19, 1.55f);
        p.box(4, 4, 11, 11, 1.55f);
        p.box(14.5f, 4.5f, 20.5f, 9.5f, 1.55f);
        break;
    }
    case Icon::Copy: {
        p.box(9, 9, 20, 20, 1.55f);
        p.line(5, 15, 4, 15, 1.5f);
        p.line(4, 15, 4, 4, 1.5f);
        p.line(4, 4, 15, 4, 1.5f);
        p.line(15, 4, 15, 5.5f, 1.5f);
        break;
    }
    case Icon::Layers: {
        const f32 top[] = { 12, 4, 21, 9, 12, 14, 3, 9 };
        p.poly(top, 4, 1.55f, true);
        p.line(3, 13.5f, 12, 18.5f, 1.55f);
        p.line(12, 18.5f, 21, 13.5f, 1.55f);
        p.line(3, 17.2f, 12, 21.5f, 1.5f);
        p.line(12, 21.5f, 21, 17.2f, 1.5f);
        break;
    }
    case Icon::ArrowRight: {
        p.line(5, 12, 19, 12, 1.75f);
        p.line(13.5f, 6.5f, 19, 12, 1.75f);
        p.line(13.5f, 17.5f, 19, 12, 1.75f);
        break;
    }
    case Icon::CircleDot: {
        p.ring(12, 12, 7.8f, 1.5f, 16);
        p.disc(12, 12, 2.8f);
        break;
    }
    case Icon::Code: {
        p.line(8, 7, 3, 12, 1.75f);
        p.line(3, 12, 8, 17, 1.75f);
        p.line(16, 7, 21, 12, 1.75f);
        p.line(21, 12, 16, 17, 1.75f);
        p.line(13.5f, 5, 10.5f, 19, 1.6f);
        break;
    }
    default:
        break;
    }
}

}
