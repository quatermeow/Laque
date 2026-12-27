#include "platform/null/platform.h"
#include <chrono>
#include <string>

namespace laque {

namespace {

class NullPlatform final : public Platform {
public:
    NullPlatform() : m_start(std::chrono::steady_clock::now()) {}

    bool create(const WindowDesc& desc) override {
        m_w = static_cast<f32>(desc.width > 0 ? desc.width : 1280);
        m_h = static_cast<f32>(desc.height > 0 ? desc.height : 800);
        m_minW = desc.minWidth;
        m_minH = desc.minHeight;
        m_top = desc.alwaysOnTop;
        m_clickThrough = desc.clickThrough;
        m_max = desc.startMaximized;
        return true;
    }
    void destroy() override {}
    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override { m_min = true; }
    void toggleMaximize() override { m_max = !m_max; m_min = false; }
    bool isMaximized() const override { return m_max; }
    bool isMinimized() const override { return m_min; }
    bool isFocused() const override { return m_focused; }
    void focusWindow() override { m_focused = true; m_min = false; }
    void setMinSize(i32 w, i32 h) override { m_minW = w; m_minH = h; }
    void pollEvents() override {}
    void waitEvents(u32) override {}
    u32 popEvents(Event*, u32) override { return 0; }
    Vec2 clientSize() const override { return { m_w, m_h }; }
    f32 dpiScale() const override { return 1.0f; }
    void setCursor(Cursor) override {}
    void setTitle(Str title) override { m_title.assign(title.data(), title.size()); }
    bool hasClipboardText() override { return !m_clip.empty(); }
    Str clipboard() override { return m_clip; }
    void setClipboard(Str text) override { m_clip.assign(text.data(), text.size()); }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    void setAlwaysOnTop(bool top) override { m_top = top; }
    void setClickThrough(bool enabled) override { m_clickThrough = enabled; }
    void setWindowOpacity(f32 opacity) override {
        m_opacity = opacity < 0.0f ? 0.0f : (opacity > 1.0f ? 1.0f : opacity);
    }
    void setWindowPos(i32 x, i32 y) override { m_x = x; m_y = y; }
    Vec2 windowPos() const override { return { static_cast<f32>(m_x), static_cast<f32>(m_y) }; }
    Vec2 screenSize() const override { return { m_w, m_h }; }
    Rect workArea() const override { return { 0.0f, 0.0f, m_w, m_h }; }
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return nullptr; }
    f64 timeSeconds() const override {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<f64>(now - m_start).count();
    }

private:
    std::chrono::steady_clock::time_point m_start;
    f32 m_w = 1280.0f;
    f32 m_h = 800.0f;
    i32 m_x = 0;
    i32 m_y = 0;
    i32 m_minW = 640;
    i32 m_minH = 420;
    f32 m_opacity = 1.0f;
    bool m_closed = false;
    bool m_max = false;
    bool m_min = false;
    bool m_focused = true;
    bool m_top = false;
    bool m_clickThrough = false;
    std::string m_title;
    std::string m_clip;
};

}

Platform* createNullPlatform() {
    return new NullPlatform();
}

}
