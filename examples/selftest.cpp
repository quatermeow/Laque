#include "platform/null/platform.h"
#include "render/null/renderer.h"
#include "text/ttf/fallback.h"
#include "text/ttf/font.h"
#include <laque.h>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace laque;

static void testFlexAndGrid() {
    Platform* plat = createNullPlatform();
    Renderer* ren = createNullRenderer();
    TextEngine* txt = createNullTextEngine();
    plat->create({ .width = 800, .height = 600 });
    txt->init(1.0f);
    ren->init(nullptr, 800, 600, false);

    Context ui(*plat, *ren, *txt);
    Id idA = kNoId, idB = kNoId, idG0 = kNoId, idG1 = kNoId;

    ui.beginFrame(800, 600, 1.0f, 1.0f / 60.0f);
    ui.col(Style{}.grow(), [&] {
        ui.row("flex", Style{}.size(400, 100).spaced(20), [&] {
            idA = ui.makeId("a");
            idB = ui.makeId("b");
            ui.box(idA, Style{}.grow().height(40));
            ui.box(idB, Style{}.grow().height(40));
        });
        const GridTrack cols[] = { GridTrack::fr(1.0f), GridTrack::fr(2.0f) };
        const GridTrack rows[] = { GridTrack::px(50.0f) };
        ui.gridBox("g", Style{}.width(300).height(50), { cols, 2 }, { rows, 1 }, [&] {
            idG0 = ui.makeId("g0");
            idG1 = ui.makeId("g1");
            ui.box(idG0, Style{}.grow());
            ui.box(idG1, Style{}.grow());
        });
    });
    ui.endFrame();

    Rect boxA = ui.prevRect(idA);
    Rect boxB = ui.prevRect(idB);
    Rect grid0 = ui.prevRect(idG0);
    Rect grid1 = ui.prevRect(idG1);
    assert(boxA.w > 189.0f && boxA.w < 191.0f);
    assert(boxB.w > 189.0f && boxB.w < 191.0f);
    assert(grid0.w > 99.0f && grid0.w < 101.0f);
    assert(grid1.w > 199.0f && grid1.w < 201.0f);

    ren->shutdown();
    txt->shutdown();
    plat->destroy();
    delete ren;
    delete txt;
    delete plat;
}

static void testAiAuditAndInjection() {
    Platform* plat = createNullPlatform();
    Renderer* ren = createNullRenderer();
    TextEngine* txt = createNullTextEngine();
    plat->create({ .width = 800, .height = 600 });
    txt->init(1.0f);
    ren->init(nullptr, 800, 600, false);

    Context ui(*plat, *ren, *txt);
    ui.setA11yEnabled(true);
    ui.setStrictIds(true);

    int clicks = 0;
    auto build = [&]() {
        ui.beginFrame(800, 600, 1.0f, 1.0f / 60.0f);
        ui.col("panel", Style{}.grow().padAll(24).spaced(12), [&] {
            if (button(ui, "Apply", ButtonStyle{ .variant = BtnVariant::Primary }).clicked) {
                ++clicks;
            }
        });
        ui.endFrame();
    };

    build();
    std::string dump, audit;
    ui.dumpA11yJson(dump);
    ui.auditUiJson(audit);
    assert(dump.find("\"interactableCount\":1") != std::string::npos);
    assert(audit.find("\"score\":100") != std::string::npos);

    A11yNode node{};
    assert(ui.findA11yByName("apply", node, A11yRole::Button));
    ui.injectHover(node.id);
    assert(ui.injectClickByName("APPLY", A11yRole::Button));
    build();
    assert(clicks == 1);

    ren->shutdown();
    txt->shutdown();
    plat->destroy();
    delete ren;
    delete txt;
    delete plat;
}

static void testTtfBidiAndFallback() {
    assert(ttf::isRtlCodepoint(0x05D0));
    assert(ttf::isRtlCodepoint(0x0627));
    assert(!ttf::isRtlCodepoint('A'));
    assert(ttf::hasRtlText("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D"));
    assert(ttf::mirrorBracket('(') == ')');

    const u32 line[] = { 0x05D0, 0x05D1, ' ', '1', '2', ' ', '(', 0x05D2, ')' };
    std::vector<u32> out;
    ttf::reorderBidiLine(line, 9, out);
    assert(out.size() == 9);
    assert(out[0] == '(' && out[1] == 0x05D2 && out[2] == ')');
    assert(out[4] == '1' && out[5] == '2');
    assert(out[7] == 0x05D1 && out[8] == 0x05D0);

    TextEngine* te = createTtfTextEngine();
    assert(te && te->init(1.0f));
    TextStyle st{};
    st.size = 16.0f;
    TextMetrics m = te->measure("Hello Laque", st);
    assert(m.width > 10.0f && m.height > 10.0f);
    assert(te->glyphStyled('A', TextFamily::Sans, 16.0f, Weight::Bold, false).valid);
    assert(te->glyphStyled('A', TextFamily::Sans, 16.0f, Weight::Regular, true).valid);
    te->shutdown();
    delete te;
}

static void testSvgEngine() {
    static const char* kSvg = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">
  <defs>
    <linearGradient id="g" x1="0%" y1="0%" x2="100%" y2="0%">
      <stop offset="0%" stop-color="crimson"/>
      <stop offset="100%" stop-color="deepskyblue"/>
    </linearGradient>
    <clipPath id="cp">
      <rect x="0" y="0" width="64" height="128"/>
    </clipPath>
  </defs>
  <rect x="8" y="8" width="112" height="112" rx="16" fill="url(#g)" clip-path="url(#cp)"/>
  <path d="M16 112 L112 112" fill="none" stroke="gold" stroke-width="6" stroke-dasharray="10 6" stroke-dashoffset="2"/>
  <path d="M88 32 A26 26 0 1 1 87.9 32 Z M88 46 A12 12 0 1 1 87.9 46 Z" fill="white" fill-rule="evenodd"/>
</svg>
)svg";
    SvgDoc doc;
    assert(parseSvg(kSvg, doc) && doc.valid());
    assert(doc.clipPaths.size() == 1);
    std::vector<u8> rgba;
    auto t0 = std::chrono::steady_clock::now();
    assert(rasterizeSvg(doc, 128, 128, rgba));
    auto t1 = std::chrono::steady_clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    auto px = [&](u32 x, u32 y) { return rgba.data() + (static_cast<size_t>(y) * 128u + x) * 4u; };
    assert(px(24, 24)[3] > 200);
    assert(px(100, 16)[3] == 0);
    assert(px(88, 58)[3] == 0);
    assert(px(88, 38)[3] > 200);
    assert(px(20, 112)[3] > 200);
    std::printf("SVG_BENCH_US=%lld\n", static_cast<long long>(us));
}

int main() {
    testFlexAndGrid();
    testAiAuditAndInjection();
    testTtfBidiAndFallback();
    testSvgEngine();
    std::printf("SELFTEST_OK\n");
    return 0;
}
