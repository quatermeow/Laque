#include <svg.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <utility>

namespace laque {

namespace {

using Attrs = std::unordered_map<std::string, std::string>;

std::string trimCopy(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && static_cast<unsigned char>(s[a]) <= 32) ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= 32) --b;
    return s.substr(a, b - a);
}

std::string decodeEntities(Str raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] != '&') { out.push_back(raw[i]); continue; }
        size_t semi = raw.find(';', i + 1);
        if (semi == Str::npos || semi - i > 10) { out.push_back(raw[i]); continue; }
        Str ent = raw.substr(i + 1, semi - i - 1);
        if (ent == "amp") out.push_back('&');
        else if (ent == "lt") out.push_back('<');
        else if (ent == "gt") out.push_back('>');
        else if (ent == "quot") out.push_back('"');
        else if (ent == "apos") out.push_back('\'');
        else if (ent.size() > 1 && ent[0] == '#') {
            std::string num(ent.substr(ent[1] == 'x' || ent[1] == 'X' ? 2 : 1));
            unsigned long cp = std::strtoul(num.c_str(), nullptr, (ent[1] == 'x' || ent[1] == 'X') ? 16 : 10);
            if (cp < 0x80) out.push_back(static_cast<char>(cp));
            else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
            else if (cp < 0x10000) { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        }
        i = semi;
    }
    return out;
}

f32 parseLen(const std::string& s, f32 ref = 0.0f, f32 defVal = 0.0f) {
    if (s.empty()) return defVal;
    char* endp = nullptr;
    f32 v = static_cast<f32>(std::strtod(s.c_str(), &endp));
    if (endp == s.c_str()) return defVal;
    if (endp && *endp == '%') return ref > 0.0f ? (v * 0.01f * ref) : (v * 0.01f);
    if (endp && endp[0] == 'p' && endp[1] == 't') return v * (96.0f / 72.0f);
    return v;
}

std::string extractUrlId(const std::string& s) {
    size_t u = s.find("url(");
    if (u == std::string::npos) return {};
    size_t h = s.find('#', u + 4);
    size_t c = s.find(')', u + 4);
    if (h == std::string::npos || c == std::string::npos || h >= c) return {};
    return trimCopy(s.substr(h + 1, c - h - 1));
}

struct XmlNode {
    std::string tag;
    Attrs attrs;
    std::vector<XmlNode> children;
    const std::string& attr(const char* k) const {
        static const std::string kEmpty;
        auto it = attrs.find(k);
        return it != attrs.end() ? it->second : kEmpty;
    }
};

void parseStyleDecl(const std::string& css, Attrs& out) {
    size_t i = 0;
    while (i < css.size()) {
        size_t semi = css.find(';', i);
        if (semi == std::string::npos) semi = css.size();
        size_t col = css.find(':', i);
        if (col != std::string::npos && col < semi) {
            std::string k = trimCopy(css.substr(i, col - i));
            std::string v = trimCopy(css.substr(col + 1, semi - col - 1));
            for (char& ch : k) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (!k.empty()) out[k] = v;
        }
        i = semi + 1;
    }
}

void parseXml(const char*& p, const char* end, std::vector<XmlNode>& out) {
    while (p < end) {
        const char* lt = static_cast<const char*>(std::memchr(p, '<', static_cast<size_t>(end - p)));
        if (!lt) { p = end; return; }
        p = lt + 1;
        if (p >= end) return;
        if (*p == '?') {
            const char* q = std::strstr(p, "?>");
            p = (q && q < end) ? q + 2 : end;
            continue;
        }
        if (p + 2 < end && p[0] == '!' && p[1] == '-' && p[2] == '-') {
            const char* q = std::strstr(p + 3, "-->");
            p = (q && q < end) ? q + 3 : end;
            continue;
        }
        if (*p == '!') {
            const char* q = static_cast<const char*>(std::memchr(p, '>', static_cast<size_t>(end - p)));
            p = q ? q + 1 : end;
            continue;
        }
        if (*p == '/') {
            const char* q = static_cast<const char*>(std::memchr(p, '>', static_cast<size_t>(end - p)));
            p = q ? q + 1 : end;
            return;
        }
        XmlNode node;
        const char* ts = p;
        while (p < end && *p != '>' && *p != '/' && static_cast<unsigned char>(*p) > 32) ++p;
        node.tag.assign(ts, p);
        bool selfClose = false;
        while (p < end) {
            while (p < end && static_cast<unsigned char>(*p) <= 32) ++p;
            if (p >= end) break;
            if (*p == '/') { selfClose = true; ++p; if (p < end && *p == '>') ++p; break; }
            if (*p == '>') { ++p; break; }
            const char* ks = p;
            while (p < end && *p != '=' && *p != '>' && *p != '/' && static_cast<unsigned char>(*p) > 32) ++p;
            std::string key(ks, p);
            while (p < end && static_cast<unsigned char>(*p) <= 32) ++p;
            if (p < end && *p == '=') {
                ++p;
                while (p < end && static_cast<unsigned char>(*p) <= 32) ++p;
                if (p < end && (*p == '"' || *p == '\'')) {
                    char q = *p++;
                    const char* vs = p;
                    while (p < end && *p != q) ++p;
                    node.attrs[key] = decodeEntities({ vs, static_cast<size_t>(p - vs) });
                    if (p < end && *p == q) ++p;
                }
            }
        }
        if (!selfClose && node.tag == "style") {
            const char* close = std::strstr(p, "</style");
            if (close && close < end) {
                node.attrs["_text"].assign(p, close);
                const char* gt = static_cast<const char*>(std::memchr(close, '>', static_cast<size_t>(end - close)));
                p = gt ? gt + 1 : end;
            }
        } else if (!selfClose) {
            parseXml(p, end, node.children);
        }
        out.push_back(std::move(node));
    }
}

struct Inherited {
    SvgPaint fill{ SvgPaint::Solid, Color::black(), {} };
    SvgPaint stroke{ SvgPaint::None, Color::transparent(), {} };
    Color current = Color::black();
    f32 strokeWidth = 1.0f;
    f32 fillOpacity = 1.0f;
    f32 strokeOpacity = 1.0f;
    f32 opacity = 1.0f;
    f32 miterLimit = 4.0f;
    f32 dashOffset = 0.0f;
    std::vector<f32> dashArray;
    SvgFillRule fillRule = SvgFillRule::NonZero;
    SvgLineCap lineCap = SvgLineCap::Butt;
    SvgLineJoin lineJoin = SvgLineJoin::Miter;
    SvgMat xform = SvgMat::identity();
    bool visible = true;
    std::string clipId;
};

struct SvgCtx {
    SvgDoc* doc = nullptr;
    std::unordered_map<std::string, const XmlNode*> byId;
    std::unordered_map<std::string, Attrs> cssRules;

    void indexIds(const XmlNode& n) {
        const auto& id = n.attr("id");
        if (!id.empty()) byId[id] = &n;
        if (n.tag == "style") {
            const std::string& css = n.attr("_text");
            size_t i = 0;
            while (i < css.size()) {
                size_t lb = css.find('{', i), rb = css.find('}', lb == std::string::npos ? i : lb);
                if (lb == std::string::npos || rb == std::string::npos) break;
                std::string sel = trimCopy(css.substr(i, lb - i));
                Attrs decl;
                parseStyleDecl(css.substr(lb + 1, rb - lb - 1), decl);
                cssRules[sel] = std::move(decl);
                i = rb + 1;
            }
        }
        for (const auto& c : n.children) indexIds(c);
    }

    void collectGrad(const XmlNode& n) {
        SvgGrad g{};
        g.id = n.attr("id");
        const auto& hr = !n.attr("href").empty() ? n.attr("href") : n.attr("xlink:href");
        if (!hr.empty() && hr[0] == '#') g.href = hr.substr(1);
        g.kind = (n.tag == "radialGradient") ? SvgGradKind::Radial : SvgGradKind::Linear;
        g.userSpace = (n.attr("gradientUnits") == "userSpaceOnUse");
        const auto& sp = n.attr("spreadMethod");
        if (sp == "reflect") g.spread = SvgSpread::Reflect;
        else if (sp == "repeat") g.spread = SvgSpread::Repeat;
        if (g.kind == SvgGradKind::Linear) {
            g.x1 = parseLen(n.attr("x1"), 1.0f, 0.0f);
            g.y1 = parseLen(n.attr("y1"), 1.0f, 0.0f);
            g.x2 = parseLen(n.attr("x2"), 1.0f, 1.0f);
            g.y2 = parseLen(n.attr("y2"), 1.0f, 0.0f);
        } else {
            g.cx = parseLen(n.attr("cx"), 1.0f, 0.5f);
            g.cy = parseLen(n.attr("cy"), 1.0f, 0.5f);
            g.r = parseLen(n.attr("r"), 1.0f, 0.5f);
            g.fx = parseLen(n.attr("fx"), 1.0f, g.cx);
            g.fy = parseLen(n.attr("fy"), 1.0f, g.cy);
        }
        if (!n.attr("gradientTransform").empty()) g.xform = svg::parseTransform(n.attr("gradientTransform"));
        for (const auto& c : n.children) {
            if (c.tag != "stop") continue;
            Attrs st = c.attrs;
            if (!c.attr("style").empty()) parseStyleDecl(c.attr("style"), st);
            SvgStop s{};
            s.offset = clampf(parseLen(st["offset"], 1.0f, 0.0f), 0.0f, 1.0f);
            Color col = Color::black();
            svg::parseColor(st["stop-color"], Color::black(), col);
            if (!st["stop-opacity"].empty()) col.a *= clampf(parseLen(st["stop-opacity"], 1.0f, 1.0f), 0.0f, 1.0f);
            s.color = col;
            g.stops.push_back(s);
        }
        doc->grads.push_back(std::move(g));
    }

    void collectClip(const XmlNode& n) {
        SvgClipPath cp{};
        cp.id = n.attr("id");
        if (cp.id.empty()) return;
        if (!n.attr("transform").empty()) cp.xform = svg::parseTransform(n.attr("transform"));
        for (const auto& c : n.children) {
            if (c.attr("clip-rule") == "evenodd") cp.fillRule = SvgFillRule::EvenOdd;
            if (c.tag == "path") svg::parsePathData(c.attr("d"), cp.subpaths);
            else if (c.tag == "rect") svg::makeRectPath(parseLen(c.attr("x")), parseLen(c.attr("y")), parseLen(c.attr("width")), parseLen(c.attr("height")), parseLen(c.attr("rx")), parseLen(c.attr("ry")), cp.subpaths);
            else if (c.tag == "circle") { f32 r = parseLen(c.attr("r")); svg::makeEllipsePath(parseLen(c.attr("cx")), parseLen(c.attr("cy")), r, r, cp.subpaths); }
            else if (c.tag == "ellipse") svg::makeEllipsePath(parseLen(c.attr("cx")), parseLen(c.attr("cy")), parseLen(c.attr("rx")), parseLen(c.attr("ry")), cp.subpaths);
            else if (c.tag == "polygon") svg::parsePoints(c.attr("points"), true, cp.subpaths);
        }
        if (!cp.subpaths.empty()) doc->clipPaths.push_back(std::move(cp));
    }

    void collectDefs(const XmlNode& n) {
        if (n.tag == "linearGradient" || n.tag == "radialGradient") { collectGrad(n); return; }
        if (n.tag == "clipPath") { collectClip(n); return; }
        for (const auto& c : n.children) collectDefs(c);
    }

    Inherited applyProps(const XmlNode& n, Inherited st) const {
        Attrs merged;
        if (auto it = cssRules.find(n.tag); it != cssRules.end()) {
            for (const auto& kv : it->second) merged[kv.first] = kv.second;
        }
        const auto& cls = n.attr("class");
        if (!cls.empty()) {
            if (auto it = cssRules.find("." + cls); it != cssRules.end()) {
                for (const auto& kv : it->second) merged[kv.first] = kv.second;
            }
        }
        if (!n.attr("id").empty()) {
            if (auto it = cssRules.find("#" + n.attr("id")); it != cssRules.end()) {
                for (const auto& kv : it->second) merged[kv.first] = kv.second;
            }
        }
        for (const auto& kv : n.attrs) merged[kv.first] = kv.second;
        if (!n.attr("style").empty()) parseStyleDecl(n.attr("style"), merged);

        auto applyPaint = [&](const std::string& v, SvgPaint& dst) {
            if (v == "none") { dst = { SvgPaint::None, Color::transparent(), {} }; return; }
            std::string url = extractUrlId(v);
            if (!url.empty()) { dst = { SvgPaint::Grad, Color::white(), std::move(url) }; return; }
            Color col = st.current;
            if (svg::parseColor(v, st.current, col)) dst = { SvgPaint::Solid, col, {} };
        };
        if (auto it = merged.find("color"); it != merged.end()) svg::parseColor(it->second, st.current, st.current);
        if (auto it = merged.find("fill"); it != merged.end()) applyPaint(it->second, st.fill);
        if (auto it = merged.find("stroke"); it != merged.end()) applyPaint(it->second, st.stroke);
        if (auto it = merged.find("stroke-width"); it != merged.end()) st.strokeWidth = std::max(0.0f, parseLen(it->second, 1.0f, st.strokeWidth));
        if (auto it = merged.find("fill-opacity"); it != merged.end()) st.fillOpacity *= clampf(parseLen(it->second, 1.0f, 1.0f), 0.0f, 1.0f);
        if (auto it = merged.find("stroke-opacity"); it != merged.end()) st.strokeOpacity *= clampf(parseLen(it->second, 1.0f, 1.0f), 0.0f, 1.0f);
        if (auto it = merged.find("opacity"); it != merged.end()) st.opacity *= clampf(parseLen(it->second, 1.0f, 1.0f), 0.0f, 1.0f);
        if (auto it = merged.find("stroke-miterlimit"); it != merged.end()) st.miterLimit = std::max(1.0f, parseLen(it->second, 1.0f, 4.0f));
        if (auto it = merged.find("stroke-dashoffset"); it != merged.end()) st.dashOffset = parseLen(it->second, 1.0f, 0.0f);
        if (auto it = merged.find("stroke-dasharray"); it != merged.end()) {
            st.dashArray.clear();
            if (it->second != "none" && !it->second.empty()) {
                const char* q = it->second.c_str();
                char* ep = nullptr;
                while (*q) {
                    while (*q == ',' || static_cast<unsigned char>(*q) <= 32) { if (!*q) break; ++q; }
                    if (!*q) break;
                    f32 v = static_cast<f32>(std::strtod(q, &ep));
                    if (ep == q) break;
                    if (v >= 0.0f) st.dashArray.push_back(v);
                    q = ep;
                }
            }
        }
        if (auto it = merged.find("fill-rule"); it != merged.end()) st.fillRule = (it->second == "evenodd") ? SvgFillRule::EvenOdd : SvgFillRule::NonZero;
        if (auto it = merged.find("stroke-linecap"); it != merged.end()) {
            if (it->second == "round") st.lineCap = SvgLineCap::Round;
            else if (it->second == "square") st.lineCap = SvgLineCap::Square;
            else st.lineCap = SvgLineCap::Butt;
        }
        if (auto it = merged.find("stroke-linejoin"); it != merged.end()) {
            if (it->second == "round") st.lineJoin = SvgLineJoin::Round;
            else if (it->second == "bevel") st.lineJoin = SvgLineJoin::Bevel;
            else st.lineJoin = SvgLineJoin::Miter;
        }
        if (auto it = merged.find("display"); it != merged.end() && it->second == "none") st.visible = false;
        if (auto it = merged.find("visibility"); it != merged.end() && it->second == "hidden") st.visible = false;
        if (auto it = merged.find("clip-path"); it != merged.end()) {
            std::string cid = extractUrlId(it->second);
            if (!cid.empty()) st.clipId = std::move(cid);
        }
        if (!n.attr("transform").empty()) st.xform = SvgMat::mul(st.xform, svg::parseTransform(n.attr("transform")));
        return st;
    }

    void walk(const XmlNode& n, const Inherited& parentSt, i32 depth) {
        if (depth > 24 || n.tag == "defs" || n.tag == "style" || n.tag == "linearGradient" ||
            n.tag == "radialGradient" || n.tag == "clipPath" || n.tag == "mask" || n.tag == "title" || n.tag == "desc") return;
        Inherited st = applyProps(n, parentSt);
        if (!st.visible) return;

        if (n.tag == "use") {
            const auto& hr = !n.attr("href").empty() ? n.attr("href") : n.attr("xlink:href");
            if (!hr.empty() && hr[0] == '#') {
                auto it = byId.find(hr.substr(1));
                if (it != byId.end()) {
                    f32 tx = parseLen(n.attr("x")), ty = parseLen(n.attr("y"));
                    st.xform = SvgMat::mul(st.xform, { 1, 0, 0, 1, tx, ty });
                    walk(*it->second, st, depth + 1);
                }
            }
            return;
        }

        SvgShape sh{};
        sh.fill = st.fill; sh.stroke = st.stroke;
        sh.strokeWidth = st.strokeWidth; sh.fillOpacity = st.fillOpacity;
        sh.strokeOpacity = st.strokeOpacity; sh.opacity = st.opacity;
        sh.miterLimit = st.miterLimit; sh.dashOffset = st.dashOffset; sh.dashArray = st.dashArray;
        sh.fillRule = st.fillRule;
        sh.lineCap = st.lineCap; sh.lineJoin = st.lineJoin;
        sh.xform = st.xform; sh.visible = st.visible; sh.clipId = st.clipId;

        if (n.tag == "path") svg::parsePathData(n.attr("d"), sh.subpaths);
        else if (n.tag == "rect") svg::makeRectPath(parseLen(n.attr("x")), parseLen(n.attr("y")), parseLen(n.attr("width")), parseLen(n.attr("height")), parseLen(n.attr("rx")), parseLen(n.attr("ry")), sh.subpaths);
        else if (n.tag == "circle") { f32 r = parseLen(n.attr("r")); svg::makeEllipsePath(parseLen(n.attr("cx")), parseLen(n.attr("cy")), r, r, sh.subpaths); }
        else if (n.tag == "ellipse") svg::makeEllipsePath(parseLen(n.attr("cx")), parseLen(n.attr("cy")), parseLen(n.attr("rx")), parseLen(n.attr("ry")), sh.subpaths);
        else if (n.tag == "line") {
            SvgSubPath sp{};
            sp.pts.push_back({ parseLen(n.attr("x1")), parseLen(n.attr("y1")) });
            sp.pts.push_back({ parseLen(n.attr("x2")), parseLen(n.attr("y2")) });
            sh.subpaths.push_back(std::move(sp));
        } else if (n.tag == "polyline") svg::parsePoints(n.attr("points"), false, sh.subpaths);
        else if (n.tag == "polygon") svg::parsePoints(n.attr("points"), true, sh.subpaths);

        if (!sh.subpaths.empty()) doc->shapes.push_back(std::move(sh));
        for (const auto& c : n.children) walk(c, st, depth + 1);
    }
};

}

bool parseSvg(Str xml, SvgDoc& out) {
    out = {};
    if (xml.empty()) return false;
    const char* p = xml.data();
    const char* end = p + xml.size();
    std::vector<XmlNode> roots;
    parseXml(p, end, roots);
    const XmlNode* root = nullptr;
    for (const auto& r : roots) {
        if (r.tag == "svg") { root = &r; break; }
    }
    if (!root) return false;

    out.width = parseLen(root->attr("width"));
    out.height = parseLen(root->attr("height"));
    const auto& vb = root->attr("viewBox");
    if (!vb.empty()) {
        f32 v[4] = {};
        const char* q = vb.c_str();
        char* ep = nullptr;
        for (int i = 0; i < 4; ++i) {
            v[i] = static_cast<f32>(std::strtod(q, &ep));
            if (ep == q) break;
            q = ep;
            while (*q == ',' || static_cast<unsigned char>(*q) <= 32) { if (!*q) break; ++q; }
        }
        if (v[2] > 0.0f && v[3] > 0.0f) {
            out.viewBox = { v[0], v[1], v[2], v[3] };
            out.hasViewBox = true;
        }
    }
    const auto& par = root->attr("preserveAspectRatio");
    if (par == "none") out.aspect = SvgAspect::None;
    else if (par.find("slice") != std::string::npos) out.aspect = SvgAspect::Slice;

    SvgCtx ctx{ &out, {}, {} };
    ctx.indexIds(*root);
    ctx.collectDefs(*root);
    for (auto& g : out.grads) {
        if (g.stops.empty() && !g.href.empty()) {
            if (const SvgGrad* ref = out.findGrad(g.href)) g.stops = ref->stops;
        }
        std::sort(g.stops.begin(), g.stops.end(), [](const SvgStop& a, const SvgStop& b) { return a.offset < b.offset; });
    }
    Inherited base{};
    ctx.walk(*root, base, 0);
    return !out.shapes.empty();
}

bool loadSvgFile(Str path, SvgDoc& out) {
    std::string p(path);
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    auto sz = ifs.tellg();
    if (sz <= 0 || sz > 16 * 1024 * 1024) return false;
    std::string data(static_cast<size_t>(sz), '\0');
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(data.data(), sz)) return false;
    return parseSvg(data, out);
}

}
