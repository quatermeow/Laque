#include "ui/iconpen.h"

namespace laque {

bool emitExtraIcon(const IconPen& p, Icon icon) {
    switch (icon) {
    case Icon::Eye: {
        const f32 top[] = { 3, 12, 7.5f, 7.5f, 12, 6.2f, 16.5f, 7.5f, 21, 12 };
        const f32 bot[] = { 3, 12, 7.5f, 16.5f, 12, 17.8f, 16.5f, 16.5f, 21, 12 };
        p.poly(top, 5, 1.55f, false);
        p.poly(bot, 5, 1.55f, false);
        p.ring(12, 12, 2.5f, 1.5f, 12);
        return true;
    }
    case Icon::EyeOff: {
        const f32 top[] = { 3, 12, 7.5f, 7.5f, 12, 6.2f, 16.5f, 7.5f, 21, 12 };
        const f32 bot[] = { 3, 12, 7.5f, 16.5f, 12, 17.8f, 16.5f, 16.5f, 21, 12 };
        p.poly(top, 5, 1.4f, false);
        p.poly(bot, 5, 1.4f, false);
        p.line(4.5f, 4.5f, 19.5f, 19.5f, 1.7f);
        return true;
    }
    case Icon::Lock: {
        p.box(5.5f, 11, 18.5f, 20, 1.55f);
        p.line(8, 11, 8, 7.5f, 1.55f);
        p.line(16, 11, 16, 7.5f, 1.55f);
        p.line(8, 7.5f, 10, 5.2f, 1.55f);
        p.line(10, 5.2f, 14, 5.2f, 1.55f);
        p.line(14, 5.2f, 16, 7.5f, 1.55f);
        return true;
    }
    case Icon::Unlock: {
        p.box(5.5f, 11, 18.5f, 20, 1.55f);
        p.line(8, 11, 8, 7.2f, 1.55f);
        p.line(8, 7.2f, 10, 5.2f, 1.55f);
        p.line(10, 5.2f, 14, 5.2f, 1.55f);
        p.line(14, 5.2f, 16, 7.2f, 1.55f);
        return true;
    }
    case Icon::Move: {
        p.line(12, 3.5f, 12, 20.5f, 1.55f);
        p.line(3.5f, 12, 20.5f, 12, 1.55f);
        p.line(9.5f, 6, 12, 3.5f, 1.5f);
        p.line(14.5f, 6, 12, 3.5f, 1.5f);
        p.line(9.5f, 18, 12, 20.5f, 1.5f);
        p.line(14.5f, 18, 12, 20.5f, 1.5f);
        p.line(6, 9.5f, 3.5f, 12, 1.5f);
        p.line(6, 14.5f, 3.5f, 12, 1.5f);
        p.line(18, 9.5f, 20.5f, 12, 1.5f);
        p.line(18, 14.5f, 20.5f, 12, 1.5f);
        return true;
    }
    case Icon::Rotate: {
        for (int i = 0; i < 12; ++i) {
            f32 a0 = 0.6f + static_cast<f32>(i) * 0.41f;
            f32 a1 = a0 + 0.41f;
            p.line(12 + std::cos(a0) * 7.2f, 12 + std::sin(a0) * 7.2f,
                   12 + std::cos(a1) * 7.2f, 12 + std::sin(a1) * 7.2f, 1.6f);
        }
        p.line(18.0f, 5.2f, 18.0f, 9.8f, 1.55f);
        p.line(18.0f, 9.8f, 13.4f, 9.8f, 1.55f);
        return true;
    }
    case Icon::Scale: {
        p.box(4.5f, 11.5f, 12.5f, 19.5f, 1.55f);
        p.line(13.5f, 10.5f, 19.5f, 4.5f, 1.55f);
        p.line(14.5f, 4.5f, 19.5f, 4.5f, 1.55f);
        p.line(19.5f, 4.5f, 19.5f, 9.5f, 1.55f);
        return true;
    }
    case Icon::Cube: {
        const f32 hex[] = { 12, 3.5f, 20, 8, 20, 16, 12, 20.5f, 4, 16, 4, 8 };
        p.poly(hex, 6, 1.55f, true);
        p.line(4, 8, 12, 12.5f, 1.45f);
        p.line(20, 8, 12, 12.5f, 1.45f);
        p.line(12, 12.5f, 12, 20.5f, 1.45f);
        return true;
    }
    case Icon::Camera: {
        p.box(3.5f, 6.5f, 15.5f, 17.5f, 1.55f);
        const f32 lens[] = { 15.5f, 10, 20.5f, 7, 20.5f, 17, 15.5f, 14 };
        p.poly(lens, 4, 1.5f, false);
        return true;
    }
    case Icon::Light: {
        p.ring(12, 12, 4.0f, 1.55f, 14);
        for (int i = 0; i < 8; ++i) {
            f32 a = static_cast<f32>(i) * 0.78539816f;
            p.line(12 + std::cos(a) * 6.8f, 12 + std::sin(a) * 6.8f,
                   12 + std::cos(a) * 9.5f, 12 + std::sin(a) * 9.5f, 1.55f);
        }
        return true;
    }
    case Icon::Grid: {
        p.box(4, 4, 20, 20, 1.45f);
        p.line(9.3f, 4, 9.3f, 20, 1.3f);
        p.line(14.7f, 4, 14.7f, 20, 1.3f);
        p.line(4, 9.3f, 20, 9.3f, 1.3f);
        p.line(4, 14.7f, 20, 14.7f, 1.3f);
        return true;
    }
    case Icon::Pause: {
        p.line(8.5f, 5.5f, 8.5f, 18.5f, 2.5f);
        p.line(15.5f, 5.5f, 15.5f, 18.5f, 2.5f);
        return true;
    }
    case Icon::Step: {
        p.fillTri(6.0f, 5.5f, 14.5f, 12.0f, 6.0f, 18.5f);
        p.line(17.5f, 5.5f, 17.5f, 18.5f, 2.2f);
        return true;
    }
    case Icon::Trash: {
        p.line(4.5f, 7, 19.5f, 7, 1.55f);
        p.line(9.5f, 7, 9.5f, 4.5f, 1.5f);
        p.line(9.5f, 4.5f, 14.5f, 4.5f, 1.5f);
        p.line(14.5f, 4.5f, 14.5f, 7, 1.5f);
        const f32 bin[] = { 6.5f, 7, 7.5f, 19.5f, 16.5f, 19.5f, 17.5f, 7 };
        p.poly(bin, 4, 1.5f, false);
        return true;
    }
    case Icon::Reset: {
        for (int i = 0; i < 12; ++i) {
            f32 a0 = 3.6f + static_cast<f32>(i) * 0.4f;
            f32 a1 = a0 + 0.4f;
            p.line(12 + std::cos(a0) * 7.2f, 12 + std::sin(a0) * 7.2f,
                   12 + std::cos(a1) * 7.2f, 12 + std::sin(a1) * 7.2f, 1.6f);
        }
        p.line(5.6f, 5.5f, 5.6f, 10.0f, 1.55f);
        p.line(5.6f, 10.0f, 10.0f, 10.0f, 1.55f);
        return true;
    }
    case Icon::Sliders: {
        p.line(4, 7, 20, 7, 1.4f);
        p.line(4, 12, 20, 12, 1.4f);
        p.line(4, 17, 20, 17, 1.4f);
        p.disc(9, 7, 2.2f);
        p.disc(15, 12, 2.2f);
        p.disc(10, 17, 2.2f);
        return true;
    }
    case Icon::More: {
        p.disc(6, 12, 1.5f);
        p.disc(12, 12, 1.5f);
        p.disc(18, 12, 1.5f);
        return true;
    }
    case Icon::Palette: {
        p.ring(12, 12, 8.2f, 1.55f, 18);
        p.disc(9.0f, 9.5f, 1.3f);
        p.disc(14.5f, 9.0f, 1.3f);
        p.disc(8.5f, 14.5f, 1.3f);
        p.disc(14.5f, 15.0f, 1.6f);
        return true;
    }
    default:
        return false;
    }
}

}
