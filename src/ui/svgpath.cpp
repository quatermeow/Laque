#include <svg.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace laque::svg {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;

inline void trimWs(const char*& p, const char* end) {
    while (p < end && (static_cast<unsigned char>(*p) <= 32 || *p == ',')) ++p;
}

bool parseNum(const char*& p, const char* end, f32& out) {
    trimWs(p, end);
    if (p >= end) return false;
    const char* s = p;
    f64 sign = 1.0;
    if (*s == '-') { sign = -1.0; ++s; }
    else if (*s == '+') { ++s; }
    f64 val = 0.0;
    bool digits = false;
    while (s < end && static_cast<unsigned>(*s - '0') < 10u) {
        val = val * 10.0 + static_cast<f64>(*s - '0');
        digits = true;
        ++s;
    }
    if (s < end && *s == '.') {
        ++s;
        f64 frac = 0.1;
        while (s < end && static_cast<unsigned>(*s - '0') < 10u) {
            val += static_cast<f64>(*s - '0') * frac;
            frac *= 0.1;
            digits = true;
            ++s;
        }
    }
    if (!digits) return false;
    if (s < end && (*s == 'e' || *s == 'E')) {
        const char* e = s + 1;
        if (e < end && (*e == '+' || *e == '-')) ++e;
        bool ed = false;
        while (e < end && static_cast<unsigned>(*e - '0') < 10u) { ed = true; ++e; }
        if (ed) {
            char buf[64];
            size_t len = static_cast<size_t>(e - p);
            if (len >= sizeof(buf)) len = sizeof(buf) - 1;
            std::memcpy(buf, p, len);
            buf[len] = '\0';
            out = static_cast<f32>(std::strtod(buf, nullptr));
            p = e;
            return true;
        }
    }
    out = static_cast<f32>(sign * val);
    p = s;
    return true;
}

bool parseFlag(const char*& p, const char* end, i32& out) {
    trimWs(p, end);
    if (p >= end || (*p != '0' && *p != '1')) return false;
    out = (*p == '1') ? 1 : 0;
    ++p;
    return true;
}

void flattenCubic(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, std::vector<Vec2>& pts, i32 depth = 0) {
    f32 dx = p3.x - p0.x, dy = p3.y - p0.y;
    f32 d1 = std::fabs((p1.x - p3.x) * dy - (p1.y - p3.y) * dx);
    f32 d2 = std::fabs((p2.x - p3.x) * dy - (p2.y - p3.y) * dx);
    f32 len2 = dx * dx + dy * dy;
    if (depth >= 7 || (d1 + d2) * (d1 + d2) <= 0.25f * len2) {
        pts.push_back(p3);
        return;
    }
    Vec2 m01 = (p0 + p1) * 0.5f, m12 = (p1 + p2) * 0.5f, m23 = (p2 + p3) * 0.5f;
    Vec2 m012 = (m01 + m12) * 0.5f, m123 = (m12 + m23) * 0.5f, m0123 = (m012 + m123) * 0.5f;
    flattenCubic(p0, m01, m012, m0123, pts, depth + 1);
    flattenCubic(m0123, m123, m23, p3, pts, depth + 1);
}

void flattenQuad(Vec2 p0, Vec2 p1, Vec2 p2, std::vector<Vec2>& pts) {
    Vec2 c1 = p0 + (p1 - p0) * (2.0f / 3.0f);
    Vec2 c2 = p2 + (p1 - p2) * (2.0f / 3.0f);
    flattenCubic(p0, c1, c2, p2, pts);
}

void flattenArc(Vec2 p0, f32 rx, f32 ry, f32 xRotDeg, i32 largeArc, i32 sweep, Vec2 p1, std::vector<Vec2>& pts) {
    if (std::fabs(p0.x - p1.x) < 1e-4f && std::fabs(p0.y - p1.y) < 1e-4f) return;
    rx = std::fabs(rx); ry = std::fabs(ry);
    if (rx < 1e-4f || ry < 1e-4f) { pts.push_back(p1); return; }
    f32 phi = xRotDeg * (kPi / 180.0f);
    f32 cp = std::cos(phi), sp = std::sin(phi);
    f32 hx = (p0.x - p1.x) * 0.5f, hy = (p0.y - p1.y) * 0.5f;
    f32 x1p = cp * hx + sp * hy;
    f32 y1p = -sp * hx + cp * hy;
    f32 lam = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lam > 1.0f) { f32 s = std::sqrt(lam); rx *= s; ry *= s; }
    f32 rx2 = rx * rx, ry2 = ry * ry, x1p2 = x1p * x1p, y1p2 = y1p * y1p;
    f32 num = std::max(0.0f, rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2);
    f32 den = std::max(1e-6f, rx2 * y1p2 + ry2 * x1p2);
    f32 root = std::sqrt(num / den);
    if (largeArc == sweep) root = -root;
    f32 cxp = root * (rx * y1p / ry);
    f32 cyp = root * (-ry * x1p / rx);
    f32 cx = cp * cxp - sp * cyp + (p0.x + p1.x) * 0.5f;
    f32 cy = sp * cxp + cp * cyp + (p0.y + p1.y) * 0.5f;
    auto ang = [](f32 ux, f32 uy, f32 vx, f32 vy) {
        f32 dot = ux * vx + uy * vy;
        f32 crs = ux * vy - uy * vx;
        return std::atan2(crs, dot);
    };
    f32 ux = (x1p - cxp) / rx, uy = (y1p - cyp) / ry;
    f32 vx = (-x1p - cxp) / rx, vy = (-y1p - cyp) / ry;
    f32 th1 = ang(1.0f, 0.0f, ux, uy);
    f32 dth = ang(ux, uy, vx, vy);
    if (!sweep && dth > 0.0f) dth -= 2.0f * kPi;
    else if (sweep && dth < 0.0f) dth += 2.0f * kPi;
    i32 segs = std::max(8, static_cast<i32>(std::ceil(std::fabs(dth) / (kPi / 24.0f))));
    f32 step = dth / static_cast<f32>(segs);
    for (i32 i = 1; i <= segs; ++i) {
        f32 a = th1 + step * static_cast<f32>(i);
        f32 ex = rx * std::cos(a), ey = ry * std::sin(a);
        pts.push_back({ cp * ex - sp * ey + cx, sp * ex + cp * ey + cy });
    }
}

struct NamedCol { const char* name; u32 hex; };
static const NamedCol kNamedColors[] = {
    { "black", 0x000000 }, { "white", 0xFFFFFF }, { "red", 0xFF0000 }, { "green", 0x008000 },
    { "blue", 0x0000FF }, { "yellow", 0xFFFF00 }, { "cyan", 0x00FFFF }, { "aqua", 0x00FFFF },
    { "magenta", 0xFF00FF }, { "fuchsia", 0xFF00FF }, { "gray", 0x808080 }, { "grey", 0x808080 },
    { "silver", 0xC0C0C0 }, { "maroon", 0x800000 }, { "olive", 0x808000 }, { "lime", 0x00FF00 },
    { "purple", 0x800080 }, { "teal", 0x008080 }, { "navy", 0x000080 }, { "orange", 0xFFA500 },
    { "orangered", 0xFF4500 }, { "coral", 0xFF7F50 }, { "tomato", 0xFF6347 }, { "crimson", 0xDC143C },
    { "pink", 0xFFC0CB }, { "hotpink", 0xFF69B4 }, { "deeppink", 0xFF1493 }, { "gold", 0xFFD700 },
    { "khaki", 0xF0E68C }, { "indigo", 0x4B0082 }, { "violet", 0xEE82EE }, { "plum", 0xDDA0DD },
    { "orchid", 0xDA70D6 }, { "royalblue", 0x4169E1 }, { "dodgerblue", 0x1E90FF }, { "deepskyblue", 0x00BFFF },
    { "skyblue", 0x87CEEB }, { "steelblue", 0x4682B4 }, { "slateblue", 0x6A5ACD }, { "slategray", 0x708090 },
    { "slategrey", 0x708090 }, { "darkslategray", 0x2F4F4F }, { "darkgray", 0xA9A9A9 }, { "lightgray", 0xD3D3D3 },
    { "whitesmoke", 0xF5F5F5 }, { "beige", 0xF5F5DC }, { "ivory", 0xFFFFF0 }, { "brown", 0xA52A2A },
    { "chocolate", 0xD2691E }, { "peru", 0xCD853F }, { "tan", 0xD2B48C }, { "salmon", 0xFA8072 },
    { "seagreen", 0x2E8B57 }, { "springgreen", 0x00FF7F }, { "forestgreen", 0x228B22 }, { "turquoise", 0x40E0D0 },
    { "midnightblue", 0x191970 }, { "lavender", 0xE6E6FA }, { "chartreuse", 0x7FFF00 }, { "wheat", 0xF5DEB3 },
    { "darkred", 0x8B0000 }, { "darkblue", 0x00008B }, { "darkgreen", 0x006400 }, { "darkorange", 0xFF8C00 },
    { "darkviolet", 0x9400D3 }, { "darkcyan", 0x008B8B }, { "darkmagenta", 0x8B008B }, { "lightgreen", 0x90EE90 },
    { "lightblue", 0xADD8E6 }, { "lightcoral", 0xF08080 }, { "lightpink", 0xFFB6C1 }, { "lightyellow", 0xFFFFE0 },
    { "mediumblue", 0x0000CD }, { "mediumpurple", 0x9370DB }, { "mediumseagreen", 0x3CB371 }, { "rebeccapurple", 0x663399 },
};

i32 hexNib(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string lowerTrim(Str s) {
    size_t a = 0, b = s.size();
    while (a < b && static_cast<unsigned char>(s[a]) <= 32) ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= 32) --b;
    std::string out;
    out.reserve(b - a);
    for (size_t i = a; i < b; ++i) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(s[i]))));
    return out;
}

}

bool parseColor(Str text, Color current, Color& out) {
    std::string s = lowerTrim(text);
    if (s.empty() || s == "none") return false;
    if (s == "transparent") { out = Color::transparent(); return true; }
    if (s == "currentcolor") { out = current; return true; }
    if (s[0] == '#') {
        size_t n = s.size() - 1;
        if (n == 3 || n == 4) {
            i32 r = hexNib(s[1]), g = hexNib(s[2]), b = hexNib(s[3]);
            i32 a = (n == 4) ? hexNib(s[4]) : 15;
            if (r < 0 || g < 0 || b < 0 || a < 0) return false;
            out = { (r * 17) / 255.0f, (g * 17) / 255.0f, (b * 17) / 255.0f, (a * 17) / 255.0f };
            return true;
        }
        if (n == 6 || n == 8) {
            auto byteAt = [&](size_t off) -> i32 {
                i32 hi = hexNib(s[off]), lo = hexNib(s[off + 1]);
                return (hi < 0 || lo < 0) ? -1 : (hi * 16 + lo);
            };
            i32 r = byteAt(1), g = byteAt(3), b = byteAt(5), a = (n == 8) ? byteAt(7) : 255;
            if (r < 0 || g < 0 || b < 0 || a < 0) return false;
            out = { r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
            return true;
        }
        return false;
    }
    if (s.rfind("rgb(", 0) == 0 || s.rfind("rgba(", 0) == 0) {
        size_t lp = s.find('('), rp = s.rfind(')');
        if (lp == std::string::npos || rp == std::string::npos || rp <= lp) return false;
        const char* p = s.data() + lp + 1;
        const char* e = s.data() + rp;
        f32 v[4] = { 0, 0, 0, 1 };
        for (int i = 0; i < 4 && p < e; ++i) {
            if (!parseNum(p, e, v[i])) break;
            if (p < e && *p == '%') { v[i] *= (i < 3 ? 2.55f : 0.01f); ++p; }
        }
        out = { clampf(v[0] / 255.0f, 0.0f, 1.0f), clampf(v[1] / 255.0f, 0.0f, 1.0f), clampf(v[2] / 255.0f, 0.0f, 1.0f), clampf(v[3], 0.0f, 1.0f) };
        return true;
    }
    if (s.rfind("hsl(", 0) == 0 || s.rfind("hsla(", 0) == 0) {
        size_t lp = s.find('('), rp = s.rfind(')');
        if (lp == std::string::npos || rp == std::string::npos || rp <= lp) return false;
        const char* p = s.data() + lp + 1;
        const char* e = s.data() + rp;
        f32 h = 0, sat = 0, l = 0, a = 1;
        parseNum(p, e, h);
        parseNum(p, e, sat); if (p < e && *p == '%') ++p;
        parseNum(p, e, l); if (p < e && *p == '%') ++p;
        parseNum(p, e, a);
        sat = clampf(sat * 0.01f, 0.0f, 1.0f); l = clampf(l * 0.01f, 0.0f, 1.0f);
        f32 c = (1.0f - std::fabs(2.0f * l - 1.0f)) * sat;
        f32 hp = std::fmod(std::fmod(h, 360.0f) + 360.0f, 360.0f) / 60.0f;
        f32 x = c * (1.0f - std::fabs(std::fmod(hp, 2.0f) - 1.0f));
        f32 m = l - c * 0.5f;
        f32 r = 0, g = 0, b = 0;
        if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; }
        else if (hp < 3) { g = c; b = x; } else if (hp < 4) { g = x; b = c; }
        else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
        out = { r + m, g + m, b + m, clampf(a, 0.0f, 1.0f) };
        return true;
    }
    for (const auto& nc : kNamedColors) {
        if (s == nc.name) { out = Color::hex(nc.hex, 1.0f); return true; }
    }
    return false;
}

SvgMat parseTransform(Str text) {
    SvgMat res = SvgMat::identity();
    const char* p = text.data();
    const char* end = p + text.size();
    while (p < end) {
        trimWs(p, end);
        const char* ns = p;
        while (p < end && std::isalpha(static_cast<unsigned char>(*p))) ++p;
        if (p == ns) { ++p; continue; }
        std::string fn(ns, p);
        trimWs(p, end);
        if (p >= end || *p != '(') continue;
        ++p;
        const char* close = std::strchr(p, ')');
        if (!close || close > end) close = end;
        f32 v[6] = {};
        i32 cnt = 0;
        const char* q = p;
        while (cnt < 6 && parseNum(q, close, v[cnt])) ++cnt;
        SvgMat m = SvgMat::identity();
        if (fn == "translate" && cnt >= 1) { m.e = v[0]; m.f = cnt >= 2 ? v[1] : 0.0f; }
        else if (fn == "scale" && cnt >= 1) { m.a = v[0]; m.d = cnt >= 2 ? v[1] : v[0]; }
        else if (fn == "rotate" && cnt >= 1) {
            f32 rad = v[0] * (kPi / 180.0f), cs = std::cos(rad), sn = std::sin(rad);
            if (cnt >= 3) {
                SvgMat t1{ 1, 0, 0, 1, v[1], v[2] };
                SvgMat r{ cs, sn, -sn, cs, 0, 0 };
                SvgMat t2{ 1, 0, 0, 1, -v[1], -v[2] };
                m = SvgMat::mul(SvgMat::mul(t1, r), t2);
            } else {
                m = { cs, sn, -sn, cs, 0, 0 };
            }
        } else if (fn == "skewX" && cnt >= 1) { m.c = std::tan(v[0] * (kPi / 180.0f)); }
        else if (fn == "skewY" && cnt >= 1) { m.b = std::tan(v[0] * (kPi / 180.0f)); }
        else if (fn == "matrix" && cnt >= 6) { m = { v[0], v[1], v[2], v[3], v[4], v[5] }; }
        res = SvgMat::mul(res, m);
        p = (close < end) ? close + 1 : end;
    }
    return res;
}

void parsePathData(Str d, std::vector<SvgSubPath>& out) {
    const char* p = d.data();
    const char* end = p + d.size();
    char cmd = 0, prevCmd = 0;
    Vec2 cur{}, start{}, prevCtrl{};
    SvgSubPath sp{};
    auto flush = [&]() {
        if (!sp.pts.empty()) { out.push_back(std::move(sp)); sp = {}; }
    };
    while (p < end) {
        trimWs(p, end);
        if (p >= end) break;
        if (std::isalpha(static_cast<unsigned char>(*p))) { cmd = *p++; }
        if (cmd == 0) break;
        bool rel = std::islower(static_cast<unsigned char>(cmd)) != 0;
        char u = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));
        if (u == 'Z') {
            sp.closed = true; cur = start; flush(); prevCmd = 'Z'; cmd = 0; continue;
        }
        if (u == 'M') {
            f32 x = 0, y = 0;
            if (!parseNum(p, end, x) || !parseNum(p, end, y)) break;
            flush();
            cur = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
            start = cur; sp.pts.push_back(cur);
            prevCmd = 'M'; cmd = rel ? 'l' : 'L';
            continue;
        }
        if (u == 'L') {
            f32 x = 0, y = 0;
            if (!parseNum(p, end, x) || !parseNum(p, end, y)) break;
            cur = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
            sp.pts.push_back(cur); prevCmd = 'L';
        } else if (u == 'H') {
            f32 x = 0; if (!parseNum(p, end, x)) break;
            cur.x = rel ? cur.x + x : x; sp.pts.push_back(cur); prevCmd = 'H';
        } else if (u == 'V') {
            f32 y = 0; if (!parseNum(p, end, y)) break;
            cur.y = rel ? cur.y + y : y; sp.pts.push_back(cur); prevCmd = 'V';
        } else if (u == 'C') {
            f32 v[6]; bool ok = true;
            for (int i = 0; i < 6; ++i) ok &= parseNum(p, end, v[i]);
            if (!ok) break;
            Vec2 c1 = rel ? Vec2{ cur.x + v[0], cur.y + v[1] } : Vec2{ v[0], v[1] };
            Vec2 c2 = rel ? Vec2{ cur.x + v[2], cur.y + v[3] } : Vec2{ v[2], v[3] };
            Vec2 np = rel ? Vec2{ cur.x + v[4], cur.y + v[5] } : Vec2{ v[4], v[5] };
            flattenCubic(cur, c1, c2, np, sp.pts);
            prevCtrl = c2; cur = np; prevCmd = 'C';
        } else if (u == 'S') {
            f32 v[4]; bool ok = true;
            for (int i = 0; i < 4; ++i) ok &= parseNum(p, end, v[i]);
            if (!ok) break;
            Vec2 c1 = (prevCmd == 'C' || prevCmd == 'S') ? Vec2{ 2 * cur.x - prevCtrl.x, 2 * cur.y - prevCtrl.y } : cur;
            Vec2 c2 = rel ? Vec2{ cur.x + v[0], cur.y + v[1] } : Vec2{ v[0], v[1] };
            Vec2 np = rel ? Vec2{ cur.x + v[2], cur.y + v[3] } : Vec2{ v[2], v[3] };
            flattenCubic(cur, c1, c2, np, sp.pts);
            prevCtrl = c2; cur = np; prevCmd = 'S';
        } else if (u == 'Q') {
            f32 v[4]; bool ok = true;
            for (int i = 0; i < 4; ++i) ok &= parseNum(p, end, v[i]);
            if (!ok) break;
            Vec2 c = rel ? Vec2{ cur.x + v[0], cur.y + v[1] } : Vec2{ v[0], v[1] };
            Vec2 np = rel ? Vec2{ cur.x + v[2], cur.y + v[3] } : Vec2{ v[2], v[3] };
            flattenQuad(cur, c, np, sp.pts);
            prevCtrl = c; cur = np; prevCmd = 'Q';
        } else if (u == 'T') {
            f32 x = 0, y = 0;
            if (!parseNum(p, end, x) || !parseNum(p, end, y)) break;
            Vec2 c = (prevCmd == 'Q' || prevCmd == 'T') ? Vec2{ 2 * cur.x - prevCtrl.x, 2 * cur.y - prevCtrl.y } : cur;
            Vec2 np = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
            flattenQuad(cur, c, np, sp.pts);
            prevCtrl = c; cur = np; prevCmd = 'T';
        } else if (u == 'A') {
            f32 rx = 0, ry = 0, rot = 0, x = 0, y = 0;
            i32 la = 0, sw = 0;
            if (!parseNum(p, end, rx) || !parseNum(p, end, ry) || !parseNum(p, end, rot) ||
                !parseFlag(p, end, la) || !parseFlag(p, end, sw) || !parseNum(p, end, x) || !parseNum(p, end, y)) break;
            Vec2 np = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
            flattenArc(cur, rx, ry, rot, la, sw, np, sp.pts);
            cur = np; prevCmd = 'A';
        } else {
            break;
        }
    }
    flush();
}

void parsePoints(Str pts, bool closed, std::vector<SvgSubPath>& out) {
    const char* p = pts.data();
    const char* end = p + pts.size();
    SvgSubPath sp{};
    f32 x = 0, y = 0;
    while (parseNum(p, end, x) && parseNum(p, end, y)) sp.pts.push_back({ x, y });
    sp.closed = closed;
    if (!sp.pts.empty()) out.push_back(std::move(sp));
}

void makeRectPath(f32 x, f32 y, f32 w, f32 h, f32 rx, f32 ry, std::vector<SvgSubPath>& out) {
    if (w <= 0.0f || h <= 0.0f) return;
    SvgSubPath sp{};
    sp.closed = true;
    if (rx <= 0.0f && ry <= 0.0f) {
        sp.pts = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } };
        out.push_back(std::move(sp));
        return;
    }
    if (rx <= 0.0f) rx = ry;
    if (ry <= 0.0f) ry = rx;
    rx = std::min(rx, w * 0.5f);
    ry = std::min(ry, h * 0.5f);
    constexpr f32 k = 0.55228475f;
    f32 kx = rx * k, ky = ry * k;
    sp.pts.push_back({ x + rx, y });
    sp.pts.push_back({ x + w - rx, y });
    flattenCubic({ x + w - rx, y }, { x + w - rx + kx, y }, { x + w, y + ry - ky }, { x + w, y + ry }, sp.pts);
    sp.pts.push_back({ x + w, y + h - ry });
    flattenCubic({ x + w, y + h - ry }, { x + w, y + h - ry + ky }, { x + w - rx + kx, y + h }, { x + w - rx, y + h }, sp.pts);
    sp.pts.push_back({ x + rx, y + h });
    flattenCubic({ x + rx, y + h }, { x + rx - kx, y + h }, { x, y + h - ry + ky }, { x, y + h - ry }, sp.pts);
    sp.pts.push_back({ x, y + ry });
    flattenCubic({ x, y + ry }, { x, y + ry - ky }, { x + rx - kx, y }, { x + rx, y }, sp.pts);
    out.push_back(std::move(sp));
}

void makeEllipsePath(f32 cx, f32 cy, f32 rx, f32 ry, std::vector<SvgSubPath>& out) {
    if (rx <= 0.0f || ry <= 0.0f) return;
    SvgSubPath sp{};
    sp.closed = true;
    constexpr i32 kSegs = 48;
    sp.pts.reserve(kSegs);
    for (i32 i = 0; i < kSegs; ++i) {
        f32 a = (2.0f * kPi * static_cast<f32>(i)) / static_cast<f32>(kSegs);
        sp.pts.push_back({ cx + rx * std::cos(a), cy + ry * std::sin(a) });
    }
    out.push_back(std::move(sp));
}

void applyDashPattern(const std::vector<SvgSubPath>& in, const std::vector<f32>& dash, f32 offset, std::vector<SvgSubPath>& out) {
    out.clear();
    if (dash.empty()) { out = in; return; }
    std::vector<f32> pat = dash;
    if ((pat.size() & 1u) != 0u) pat.insert(pat.end(), dash.begin(), dash.end());
    f32 total = 0.0f;
    for (f32 v : pat) total += std::max(0.0f, v);
    if (total <= 1e-4f) { out = in; return; }

    f32 off = std::fmod(offset, total);
    if (off < 0.0f) off += total;

    for (const auto& sp : in) {
        size_t n = sp.pts.size();
        if (n < 2) continue;
        size_t segCnt = sp.closed ? n : n - 1;
        size_t patIdx = 0;
        f32 rem = off;
        while (rem >= pat[patIdx]) {
            rem -= pat[patIdx];
            patIdx = (patIdx + 1) % pat.size();
        }
        bool draw = ((patIdx & 1u) == 0u);
        f32 segLeft = std::max(0.0f, pat[patIdx] - rem);
        SvgSubPath cur{};
        for (size_t i = 0; i < segCnt; ++i) {
            Vec2 a = sp.pts[i];
            Vec2 b = sp.pts[(i + 1) % n];
            f32 dx = b.x - a.x, dy = b.y - a.y;
            f32 len = std::sqrt(dx * dx + dy * dy);
            if (len < 1e-4f) continue;
            f32 pos = 0.0f;
            while (pos < len - 1e-4f) {
                f32 step = std::min(len - pos, segLeft);
                Vec2 p0{ a.x + dx * (pos / len), a.y + dy * (pos / len) };
                Vec2 p1{ a.x + dx * ((pos + step) / len), a.y + dy * ((pos + step) / len) };
                if (draw) {
                    if (cur.pts.empty()) cur.pts.push_back(p0);
                    cur.pts.push_back(p1);
                }
                pos += step;
                segLeft -= step;
                if (segLeft <= 1e-4f) {
                    if (draw && cur.pts.size() >= 2) { out.push_back(std::move(cur)); cur = {}; }
                    patIdx = (patIdx + 1) % pat.size();
                    draw = ((patIdx & 1u) == 0u);
                    segLeft = std::max(1e-4f, pat[patIdx]);
                }
            }
        }
        if (draw && cur.pts.size() >= 2) out.push_back(std::move(cur));
    }
}

}
