#include <geom.h>
#include <cstring>

namespace laque {

namespace {

f32 srgbToLinear(f32 c) {
    if (c <= 0.04045f) return c * (1.0f / 12.92f);
    return c * (c * (c * 0.305306011f + 0.682171111f) + 0.012522878f);
}

f32 linearToSrgb(f32 c) {
    if (c <= 0.0f) return 0.0f;
    if (c >= 1.0f) return 1.0f;
    if (c <= 0.0031308f) return c * 12.92f;
    f32 s1 = std::sqrt(c);
    f32 s2 = std::sqrt(s1);
    f32 s3 = std::sqrt(s2);
    return clampf(0.662002687f * s1 + 0.684122060f * s2 - 0.323583601f * s3 - 0.022541147f * c, 0.0f, 1.0f);
}

f32 fastCbrt(f32 x) {
    if (x == 0.0f) return 0.0f;
    f32 ax = x < 0.0f ? -x : x;
    u32 bits = 0;
    std::memcpy(&bits, &ax, 4);
    bits = bits / 3u + 0x2a5137a0u;
    f32 y = 0.0f;
    std::memcpy(&y, &bits, 4);
    f32 y3 = y * y * y;
    y = y * (y3 + 2.0f * ax) / (2.0f * y3 + ax);
    return x < 0.0f ? -y : y;
}

struct Lab {
    f32 l;
    f32 a;
    f32 b;
};

Lab rgbToOklab(Color c) {
    f32 r = srgbToLinear(clampf(c.r, 0.0f, 1.0f));
    f32 g = srgbToLinear(clampf(c.g, 0.0f, 1.0f));
    f32 b = srgbToLinear(clampf(c.b, 0.0f, 1.0f));

    f32 l = 0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b;
    f32 m = 0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b;
    f32 s = 0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b;

    f32 l3 = fastCbrt(l);
    f32 m3 = fastCbrt(m);
    f32 s3 = fastCbrt(s);

    return {
        0.2104542553f * l3 + 0.7936177850f * m3 - 0.0040720468f * s3,
        1.9779984951f * l3 - 2.4285922050f * m3 + 0.4505937099f * s3,
        0.0259040371f * l3 + 0.7827717662f * m3 - 0.8086757660f * s3,
    };
}

Color oklabToRgb(Lab x, f32 alpha) {
    f32 l3 = x.l + 0.3963377774f * x.a + 0.2158037573f * x.b;
    f32 m3 = x.l - 0.1055613458f * x.a - 0.0638541728f * x.b;
    f32 s3 = x.l - 0.0894841775f * x.a - 1.2914855480f * x.b;

    f32 l = l3 * l3 * l3;
    f32 m = m3 * m3 * m3;
    f32 s = s3 * s3 * s3;

    f32 r = +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
    f32 g = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
    f32 b = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;

    return { linearToSrgb(r), linearToSrgb(g), linearToSrgb(b), alpha };
}

}

f32 clampf(f32 v, f32 lo, f32 hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

f32 lerpf(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

f32 evalEase(Ease e, f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    switch (e) {
    case Ease::Linear:
        return t;
    case Ease::OutCubic: {
        f32 inv = 1.0f - t;
        return 1.0f - inv * inv * inv;
    }
    case Ease::OutExpo:
        return t >= 1.0f ? 1.0f : 1.0f - std::exp2(-10.0f * t);
    case Ease::InOutCubic: {
        if (t < 0.5f) return 4.0f * t * t * t;
        f32 inv = -2.0f * t + 2.0f;
        return 1.0f - inv * inv * inv * 0.5f;
    }
    case Ease::OutBack: {
        constexpr f32 c1 = 1.70158f;
        constexpr f32 c3 = c1 + 1.0f;
        f32 x = t - 1.0f;
        return 1.0f + c3 * x * x * x + c1 * x * x;
    }
    }
    return t;
}

Color Color::lerp(Color x, Color y, f32 t) {
    return {
        lerpf(x.r, y.r, t),
        lerpf(x.g, y.g, t),
        lerpf(x.b, y.b, t),
        lerpf(x.a, y.a, t),
    };
}

Color Color::lerpOklab(Color x, Color y, f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    if (t <= 0.0f) return x;
    if (t >= 1.0f) return y;
    Lab a = rgbToOklab(x);
    Lab b = rgbToOklab(y);
    Lab m = { lerpf(a.l, b.l, t), lerpf(a.a, b.a, t), lerpf(a.b, b.b, t) };
    return oklabToRgb(m, lerpf(x.a, y.a, t));
}

Color Color::fromHsv(f32 hDeg, f32 s, f32 v, f32 a) {
    hDeg = std::fmod(hDeg, 360.0f);
    if (hDeg < 0.0f) hDeg += 360.0f;
    s = clampf(s, 0.0f, 1.0f);
    v = clampf(v, 0.0f, 1.0f);
    f32 c = v * s;
    f32 hp = hDeg / 60.0f;
    f32 x = c * (1.0f - std::fabs(std::fmod(hp, 2.0f) - 1.0f));
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    if (hp < 1.0f) { r = c; g = x; }
    else if (hp < 2.0f) { r = x; g = c; }
    else if (hp < 3.0f) { g = c; b = x; }
    else if (hp < 4.0f) { g = x; b = c; }
    else if (hp < 5.0f) { r = x; b = c; }
    else { r = c; b = x; }
    f32 m = v - c;
    return { r + m, g + m, b + m, a };
}

void Color::toHsv(f32& hDeg, f32& s, f32& v) const {
    f32 mx = std::max(r, std::max(g, b));
    f32 mn = std::min(r, std::min(g, b));
    f32 d = mx - mn;
    v = mx;
    s = mx > 0.0001f ? d / mx : 0.0f;
    if (d < 0.0001f) {
        hDeg = 0.0f;
        return;
    }
    if (mx == r) hDeg = 60.0f * std::fmod((g - b) / d, 6.0f);
    else if (mx == g) hDeg = 60.0f * ((b - r) / d + 2.0f);
    else hDeg = 60.0f * ((r - g) / d + 4.0f);
    if (hDeg < 0.0f) hDeg += 360.0f;
}

bool pointInRoundedRect(Vec2 p, Rect r, Vec4 radii) {
    if (!r.contains(p)) return false;
    f32 hw = r.w * 0.5f;
    f32 hh = r.h * 0.5f;
    f32 px = p.x - (r.x + hw);
    f32 py = p.y - (r.y + hh);
    f32 rad = 0.0f;
    if (px < 0.0f && py < 0.0f) rad = radii.x;
    else if (px >= 0.0f && py < 0.0f) rad = radii.y;
    else if (px >= 0.0f && py >= 0.0f) rad = radii.z;
    else rad = radii.w;
    f32 maxR = hw < hh ? hw : hh;
    if (rad > maxR) rad = maxR;
    if (rad <= 0.0f) return true;
    f32 qx = std::fabs(px) - hw + rad;
    f32 qy = std::fabs(py) - hh + rad;
    f32 ox = qx > 0.0f ? qx : 0.0f;
    f32 oy = qy > 0.0f ? qy : 0.0f;
    return ox * ox + oy * oy <= rad * rad;
}

}
