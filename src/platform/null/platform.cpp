#include "platform/null/platform.h"
#include <string>
#include <vector>

namespace laque {

namespace {

class NullPlatform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        m_w = static_cast<f32>(desc.width);
        m_h = static_cast<f32>(desc.height);
        return true;
    }
    void destroy() override {}
    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override {}
    void toggleMaximize() override { m_max = !m_max; }
    bool isMaximized() const override { return m_max; }
    void pollEvents() override {}
    void waitEvents(u32) override {}
    u32 popEvents(Event*, u32) override { return 0; }
    Vec2 clientSize() const override { return { m_w, m_h }; }
    f32 dpiScale() const override { return 1.0f; }
    void setCursor(Cursor) override {}
    void setTitle(Str) override {}
    Str clipboard() override { return m_clip; }
    void setClipboard(Str text) override { m_clip.assign(text.data(), text.size()); }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return nullptr; }
    f64 timeSeconds() const override { return m_time; }

private:
    f32 m_w = 1280.0f;
    f32 m_h = 800.0f;
    f64 m_time = 0.0;
    bool m_closed = false;
    bool m_max = false;
    std::string m_clip;
};

}

Platform* createNullPlatform() {
    return new NullPlatform();
}

}
