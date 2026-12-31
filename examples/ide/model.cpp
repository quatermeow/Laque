#include "chrome.h"
#include <algorithm>
#include <cctype>

namespace ide {

using namespace laque;

namespace {

bool isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool isIdentChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool isKeyword(Str w) {
    static const Str kList[] = {
        "alignas", "auto", "bool", "break", "case", "class", "const", "constexpr",
        "continue", "default", "delete", "do", "double", "else", "enum", "explicit",
        "false", "float", "for", "if", "inline", "int", "namespace", "new", "noexcept",
        "nullptr", "operator", "override", "private", "public", "return", "static",
        "struct", "switch", "template", "this", "true", "typename", "using", "virtual",
        "void", "while",
    };
    for (Str k : kList) {
        if (w == k) return true;
    }
    return false;
}

bool isTypeName(Str w) {
    static const Str tList[] = {
        "u8", "u16", "u32", "u64", "i32", "i64", "f32", "f64", "size_t", "Id", "Str",
        "Vec2", "Vec4", "Rect", "Color", "Size", "Pad", "Radius", "Border", "Shadow",
        "Gradient", "Style", "TextStyle", "Theme", "Context", "Response", "NodeTree",
        "LayoutNode", "AnimSpec", "Icon", "Justify", "Align", "Dir", "Position",
        "SizeKind", "Cursor", "Weight", "TextFamily", "QuadInst", "GlyphInst", "TriVert",
        "DrawList", "string", "vector", "Span", "ButtonStyle", "BtnVariant",
    };
    for (Str t : tList) {
        if (w == t) return true;
    }
    return false;
}

}

void syntaxCpp(Str line, int, const Theme& t, std::vector<SyntaxSpan>& out) {
    int n = static_cast<int>(line.size());
    int i = 0;
    while (i < n && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < n && line[i] == '#') {
        out.push_back({ i, n - i, t.synPreproc });
        return;
    }

    while (i < n) {
        char c = line[i];
        if (c == '/' && i + 1 < n && line[i + 1] == '/') {
            out.push_back({ i, n - i, t.synComment });
            return;
        }
        if (c == '"' || c == '\'') {
            char q = c;
            int start = i++;
            while (i < n) {
                if (line[i] == '\\' && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (line[i++] == q) break;
            }
            out.push_back({ start, i - start, t.synString });
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            int start = i++;
            while (i < n && (std::isalnum(static_cast<unsigned char>(line[i])) || line[i] == '.' || line[i] == 'x' || line[i] == 'X')) {
                ++i;
            }
            out.push_back({ start, i - start, t.synNumber });
            continue;
        }
        if (isIdentStart(c)) {
            int start = i++;
            while (i < n && isIdentChar(line[i])) ++i;
            Str word = line.substr(static_cast<size_t>(start), static_cast<size_t>(i - start));
            if (isKeyword(word)) {
                out.push_back({ start, i - start, t.synKeyword });
            } else if (isTypeName(word)) {
                out.push_back({ start, i - start, t.synType });
            } else if (i < n && line[i] == '(') {
                out.push_back({ start, i - start, t.synFunc });
            }
            continue;
        }
        if (c == '{' || c == '}' || c == '(' || c == ')' || c == '[' || c == ']' ||
            c == ';' || c == ':' || c == '.' || c == ',' || c == '=' || c == '<' ||
            c == '>' || c == '+' || c == '-' || c == '*' || c == '/' || c == '&' || c == '|') {
            out.push_back({ i, 1, t.synPunct });
        }
        ++i;
    }
}

void IdeState::init() {
    files.clear();

    auto addFile = [&](const char* name, const char* path, const char* folder, Icon ic,
                       Color tint, const char* git, int add, int rem, bool cpp, const char* content) {
        IdeFile f{};
        f.name = name;
        f.path = path;
        f.folder = folder;
        f.icon = ic;
        f.iconTint = tint;
        f.gitStatus = git;
        f.added = add;
        f.removed = rem;
        f.isCpp = cpp;
        f.editor.buf.load(content);
        f.editor.buf.modified = false;
        files.push_back(std::move(f));
    };

    addFile("style.h", "include/style.h", "include", Icon::FileCode, Color::hex(0x72C4FF), "M", 18, 4, true,
        "#pragma once\n"
        "\n"
        "#include <geom.h>\n"
        "\n"
        "namespace laque {\n"
        "\n"
        "enum class Dir : u8 { Col, Row };\n"
        "enum class Justify : u8 { Start, Center, End, Between, Around, Evenly };\n"
        "enum class Align : u8 { Start, Center, End, Stretch };\n"
        "enum class SizeKind : u8 { Fit, Px, Pct, Grow };\n"
        "\n"
        "struct Size {\n"
        "    SizeKind kind = SizeKind::Fit;\n"
        "    f32 value = 0.0f;\n"
        "\n"
        "    static constexpr Size fit() { return { SizeKind::Fit, 0.0f }; }\n"
        "    static constexpr Size px(f32 v) { return { SizeKind::Px, v }; }\n"
        "    static constexpr Size pct(f32 f) { return { SizeKind::Pct, f }; }\n"
        "    static constexpr Size grow(f32 w = 1.0f) { return { SizeKind::Grow, w }; }\n"
        "};\n"
        "\n"
        "struct Radius {\n"
        "    f32 tl = 0.0f;\n"
        "    f32 tr = 0.0f;\n"
        "    f32 br = 0.0f;\n"
        "    f32 bl = 0.0f;\n"
        "\n"
        "    static constexpr Radius all(f32 r) { return { r, r, r, r }; }\n"
        "    static constexpr Radius top(f32 r) { return { r, r, 0.0f, 0.0f }; }\n"
        "    static constexpr Radius pill() { return { 9999.0f, 9999.0f, 9999.0f, 9999.0f }; }\n"
        "};\n"
        "\n"
        "struct Border {\n"
        "    f32 t = 0.0f, r = 0.0f, b = 0.0f, l = 0.0f;\n"
        "    Color color = Color::transparent();\n"
        "\n"
        "    static constexpr Border all(f32 w, Color c) { return { w, w, w, w, c }; }\n"
        "    static constexpr Border right(f32 w, Color c) { return { 0.0f, w, 0.0f, 0.0f, c }; }\n"
        "    static constexpr Border bottom(f32 w, Color c) { return { 0.0f, 0.0f, w, 0.0f, c }; }\n"
        "};\n"
        "\n"
        "struct Shadow {\n"
        "    f32 ox = 0.0f, oy = 0.0f, blur = 0.0f, spread = 0.0f;\n"
        "    Color color = Color::transparent();\n"
        "\n"
        "    static constexpr Shadow drop(f32 x, f32 y, f32 b, f32 s, Color c) {\n"
        "        return { x, y, b, s, c };\n"
        "    }\n"
        "    static constexpr Shadow soft(f32 b, f32 a = 0.42f) {\n"
        "        return { 0.0f, b * 0.35f, b, 0.0f, Color::black(a) };\n"
        "    }\n"
        "    static constexpr Shadow inset(f32 x, f32 y, f32 b, f32 s, Color c) {\n"
        "        return { x, y, b, s, c };\n"
        "    }\n"
        "};\n"
        "\n"
        "struct Style {\n"
        "    Dir dir = Dir::Col;\n"
        "    bool wrap = false;\n"
        "    Size w = Size::fit();\n"
        "    Size h = Size::fit();\n"
        "    Pad pad = {};\n"
        "    f32 gap = 0.0f;\n"
        "    Justify justify = Justify::Start;\n"
        "    Align align = Align::Start;\n"
        "    Color bg = Color::transparent();\n"
        "    Gradient grad = {};\n"
        "    Radius radius = {};\n"
        "    Border border = {};\n"
        "    Shadow shadow = {};\n"
        "    Shadow insetShadow = {};\n"
        "    f32 blur = 0.0f;\n"
        "    bool clip = false;\n"
        "    bool scrollY = false;\n"
        "    f32 opacity = 1.0f;\n"
        "};\n"
        "\n"
        "}\n"
    );

    addFile("arrange.cpp", "src/layout/arrange.cpp", "src/layout", Icon::FileCode, Color::hex(0xC792EA), "A", 42, 0, true,
        "#include \"layout/node.h\"\n"
        "#include <vector>\n"
        "\n"
        "namespace laque {\n"
        "\n"
        "static void computeJustify(Justify j, f32 freeSpace, u32 count,\n"
        "                           f32 baseGap, f32& startOff, f32& stepGap) {\n"
        "    startOff = 0.0f;\n"
        "    stepGap = baseGap;\n"
        "    if (freeSpace <= 0.0f || count == 0) return;\n"
        "    switch (j) {\n"
        "    case Justify::Start:\n"
        "        break;\n"
        "    case Justify::Center:\n"
        "        startOff = freeSpace * 0.5f;\n"
        "        break;\n"
        "    case Justify::End:\n"
        "        startOff = freeSpace;\n"
        "        break;\n"
        "    case Justify::Between:\n"
        "        if (count > 1) {\n"
        "            stepGap = baseGap + freeSpace / static_cast<f32>(count - 1);\n"
        "        }\n"
        "        break;\n"
        "    case Justify::Around: {\n"
        "        f32 unit = freeSpace / static_cast<f32>(count);\n"
        "        startOff = unit * 0.5f;\n"
        "        stepGap = baseGap + unit;\n"
        "        break;\n"
        "    }\n"
        "    case Justify::Evenly: {\n"
        "        f32 unit = freeSpace / static_cast<f32>(count + 1);\n"
        "        startOff = unit;\n"
        "        stepGap = baseGap + unit;\n"
        "        break;\n"
        "    }\n"
        "    }\n"
        "}\n"
        "\n"
        "void arrangePanel(Context& ui, const Theme& t) {\n"
        "    ui.row(Style{\n"
        "        .w = Size::grow(),\n"
        "        .h = Size::px(42),\n"
        "        .pad = Pad::xy(14, 0),\n"
        "        .gap = 10,\n"
        "        .justify = Justify::Between,\n"
        "        .align = Align::Center,\n"
        "        .bg = t.surface,\n"
        "        .border = Border::bottom(1, t.border),\n"
        "    }, [&] {\n"
        "        ui.text(\"Flexbox Ready\", TextStyle{\n"
        "            .size = 13,\n"
        "            .weight = Weight::SemiBold,\n"
        "            .color = t.text,\n"
        "        });\n"
        "        ui.button(\"Build\", ButtonStyle{\n"
        "            .variant = BtnVariant::Primary,\n"
        "            .icon = Icon::Play,\n"
        "        });\n"
        "    });\n"
        "}\n"
        "\n"
        "}\n"
    );

    addFile("shaders.h", "src/render/d3d11/shaders.h", "src/render/d3d11", Icon::Sparkle, Color::hex(0xF5B942), "M", 29, 7, true,
        "#pragma once\n"
        "\n"
        "namespace laque {\n"
        "\n"
        "constexpr const char* kSdfPipeline = \"D3D11 + Linear sRGB\";\n"
        "\n"
        "float sdRoundBox(float2 p, float2 b, float4 r) {\n"
        "    r.xy = (p.x > 0.0) ? r.yz : r.xw;\n"
        "    r.x  = (p.y > 0.0) ? r.y  : r.x;\n"
        "    float2 q = abs(p) - b + r.x;\n"
        "    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;\n"
        "}\n"
        "\n"
        "float2 erfApprox(float2 x) {\n"
        "    float2 s = sign(x);\n"
        "    float2 a = abs(x);\n"
        "    x = 1.0 + (0.278393 + (0.230389 + 0.078108 * (a * a)) * a) * a;\n"
        "    x *= x;\n"
        "    return s - s / (x * x);\n"
        "}\n"
        "\n"
        "}\n"
    );

    addFile("anim.cpp", "src/ui/anim.cpp", "src/ui", Icon::FileCode, Color::hex(0x3DD68C), "", 0, 0, true,
        "#include \"ui/internal.h\"\n"
        "#include <cmath>\n"
        "\n"
        "namespace laque {\n"
        "\n"
        "f32 stepSpring(f32& value, f32& vel, f32 target, f32 k, f32 d, f32 dt) {\n"
        "    f32 force = (target - value) * k - vel * d;\n"
        "    vel += force * dt;\n"
        "    value += vel * dt;\n"
        "    if (std::fabs(target - value) < 0.002f && std::fabs(vel) < 0.01f) {\n"
        "        value = target;\n"
        "        vel = 0.0f;\n"
        "    }\n"
        "    return value;\n"
        "}\n"
        "\n"
        "Color transitionOklab(Color a, Color b, f32 t) {\n"
        "    return Color::lerpOklab(a, b, evalEase(Ease::OutCubic, t));\n"
        "}\n"
        "\n"
        "}\n"
    );

    addFile("guide.md", "docs/specs/guide.md", "docs/specs", Icon::FileText, Color::hex(0x9099AD), "", 0, 0, false,
        "# Working with Laque\n"
        "\n"
        "Think in CSS Flexbox with C++20 designated initializers.\n"
        "\n"
        "1. Use a 4px spacing scale: 4, 6, 8, 10, 12, 16, 20, 24.\n"
        "2. Build depth with surface steps instead of heavy borders.\n"
        "3. Pair soft drop shadows with a 1px translucent top rim highlight.\n"
        "4. Use ui.overlay(layer, ...) for glass modals and command palettes.\n"
        "5. Enable .clip = true on rounded containers holding inner content.\n"
    );

    addFile("README.md", "README.md", "", Icon::FileText, Color::hex(0xA6E3A1), "", 0, 0, false,
        "# Laque\n"
        "\n"
        "Zero-dependency C++20 UI constructor.\n"
        "Add include/ and src/ directly to your project.\n"
        "Omit src/presets/ to build from raw primitives.\n"
    );

    files[0].editor.caret = { 54, 18 };
    files[0].editor.anchor = { 54, 18 };
    files[1].editor.caret = { 41, 0 };
    files[1].editor.anchor = { 41, 0 };

    openTabs = { 0, 1, 2 };
    activeTab = 0;
    splitFile = 1;

    problems = {
        { 0, 54, "info", "Consider using Radius::all(10) on floating inspector cards", "LQ104" },
        { 1, 38, "warn", "Unused local variable freeSpace in preview branch", "LQ201" },
        { 2, 13, "info", "Dual-Kawase blur activates only when blur > 0.5", "LQ109" },
    };

    terminal = {
        { "Workspace ready", Color::hex(0x3DD68C), false },
        { "build.bat", Color::hex(0x9099AD), true },
        { "Linking laqueide.exe", Color::hex(0x72C4FF), false },
        { "Build succeeded (0 warnings)", Color::hex(0x3DD68C), false },
        { "Type 'help' for commands", Color::hex(0x9099AD), false },
    };

    buildLog = {
        "[06:28:11] Compiling release configuration",
        "[06:28:12] Building core, layout, ui, text, platform, render",
        "[06:28:14] Shaders compiled cleanly",
        "[06:28:15] Build succeeded",
    };
}

void IdeState::applyTheme(Context& ui, int idx) {
    themeIdx = ((idx % 3) + 3) % 3;
    if (themeIdx == 0) ui.setTheme(obsidianDark());
    else if (themeIdx == 1) ui.setTheme(midnightIndigo());
    else ui.setTheme(paperLight());
}

void IdeState::openFile(int fileIdx) {
    if (fileIdx < 0 || fileIdx >= static_cast<int>(files.size())) return;
    for (int i = 0; i < static_cast<int>(openTabs.size()); ++i) {
        if (openTabs[i] == fileIdx) {
            activeTab = i;
            return;
        }
    }
    openTabs.push_back(fileIdx);
    activeTab = static_cast<int>(openTabs.size()) - 1;
}

void IdeState::closeTab(int tabPos) {
    if (tabPos < 0 || tabPos >= static_cast<int>(openTabs.size())) return;
    if (openTabs.size() <= 1) return;
    openTabs.erase(openTabs.begin() + tabPos);
    if (activeTab >= static_cast<int>(openTabs.size())) {
        activeTab = static_cast<int>(openTabs.size()) - 1;
    }
}

void IdeState::showToast(const std::string& title, const std::string& detail, Icon ic, Color col) {
    toast.title = title;
    toast.detail = detail;
    toast.icon = ic;
    toast.accent = col;
    toast.timer = toast.duration;
}

void IdeState::runTermCmd(Context& ui, const std::string& cmd) {
    const Theme& t = ui.theme();
    terminal.push_back({ cmd, t.text, true });
    if (cmd == "clear" || cmd == "cls") {
        terminal.clear();
    } else if (cmd == "help") {
        terminal.push_back({ "Commands: help, ls, build, theme, stats, version, clear", t.muted, false });
    } else if (cmd == "version") {
        terminal.push_back({ "Laque (MIT)", t.info, false });
    } else if (cmd == "ls") {
        std::string list;
        for (const auto& f : files) list += f.name + "  ";
        terminal.push_back({ list, t.synString, false });
    } else if (cmd == "theme") {
        applyTheme(ui, themeIdx + 1);
        terminal.push_back({ std::string("Theme switched to ") + std::string(ui.theme().name), t.accent, false });
    } else if (cmd == "build") {
        terminal.push_back({ "BUILD_OK v0.3 -> 0 errors, 0 warnings (/W4 /WX)", t.ok, false });
        showToast("Build Succeeded", "0 errors, 0 warnings in 1.8s", Icon::Check, t.ok);
    } else if (cmd == "stats") {
        auto fs = ui.stats();
        char buf[128];
        std::snprintf(buf, sizeof(buf), "nodes=%u quads=%u glyphs=%u tris=%u",
            fs.nodes, fs.quads, fs.glyphs, fs.tris);
        terminal.push_back({ buf, t.info, false });
    } else if (!cmd.empty()) {
        terminal.push_back({ "Unknown command: " + cmd + " (try 'help')", t.warn, false });
    }
}

IdeFile* IdeState::activeFile() {
    if (openTabs.empty()) return files.empty() ? nullptr : &files[0];
    int idx = std::clamp(activeTab, 0, static_cast<int>(openTabs.size()) - 1);
    return &files[openTabs[idx]];
}

}
