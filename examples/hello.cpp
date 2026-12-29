#include <laque.h>

using namespace laque;

int main() {
    App app;
    if (!app.init({ .title = "Laque Hello", .width = 960, .height = 600 })) {
        return 1;
    }

    bool enabled = true;
    int clicks = 0;

    app.run([&](Context& ui) {
        const auto& t = ui.theme();
        auto card = Style{}.width(360).padAll(24).spaced(14).round(14)
            .squircle(0.6f).fill(t.surface).bdr(1, t.border)
            .shd(Shadow::soft(20, 0.45f)).rim(t.rim);

        ui.col(Style{}.grow().center().fill(t.bg), [&] {
            ui.col(card, [&] {
                ui.text("Welcome to Laque",
                    TextStyle{}.sz(20).wt(Weight::SemiBold).col(t.text));
                ui.text("GPU-rendered Flexbox & Grid UI in pure C++20.",
                    TextStyle{}.sz(13).col(t.muted));
                toggle(ui, "Live effects", enabled);
                ButtonStyle btn{ .variant = BtnVariant::Primary };
                if (button(ui, "Click me", btn).clicked) {
                    clicks++;
                }
                ui.textf(TextStyle{}.sz(12).col(t.muted), "Clicks: %d", clicks);
            });
        });
    });

    return 0;
}
