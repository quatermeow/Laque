#include "ui/internal.h"

namespace laque {

void Context::setCursor(Cursor c) { m_impl->activeCursor = c; }
void Context::setPlatform(Platform* p) { m_impl->platform = p; }

bool Context::hasClipboardText() const {
    return m_impl->platform ? m_impl->platform->hasClipboardText() : false;
}

Str Context::clipboard() const {
    if (!m_impl->platform) return {};
    return m_impl->platform->clipboard();
}

void Context::setClipboard(Str text) {
    if (m_impl->platform) m_impl->platform->setClipboard(text);
}

Span<const Str> Context::droppedFiles() const {
    return m_impl->platform ? m_impl->platform->droppedFiles() : Span<const Str>{};
}

void Context::clearDroppedFiles() {
    if (m_impl->platform) m_impl->platform->clearDroppedFiles();
}

Str Context::imeText() const {
    return m_impl->platform ? m_impl->platform->imeText() : Str{};
}

u32 Context::imeCursor() const {
    return m_impl->platform ? m_impl->platform->imeCursor() : 0;
}

void Context::setImeRect(Rect r) {
    if (m_impl->platform) m_impl->platform->setImeRect(r);
}

Str Context::openFileDialog(Str title, Str filter) {
    return m_impl->platform ? m_impl->platform->openFileDialog(title, filter) : Str{};
}

Str Context::saveFileDialog(Str title, Str defaultName, Str filter) {
    return m_impl->platform ? m_impl->platform->saveFileDialog(title, defaultName, filter) : Str{};
}

Str Context::pickFolderDialog(Str title) {
    return m_impl->platform ? m_impl->platform->pickFolderDialog(title) : Str{};
}

bool Context::openUrl(Str url) {
    return m_impl->platform ? m_impl->platform->openUrl(url) : false;
}

bool Context::revealPath(Str path) {
    return m_impl->platform ? m_impl->platform->revealPath(path) : false;
}

void Context::setWindowTitle(Str title) {
    if (m_impl->platform) m_impl->platform->setTitle(title);
}

void Context::setAlwaysOnTop(bool top) {
    if (m_impl->platform) m_impl->platform->setAlwaysOnTop(top);
}

void Context::setClickThrough(bool enabled) {
    if (m_impl->platform) m_impl->platform->setClickThrough(enabled);
}

void Context::setWindowOpacity(f32 opacity) {
    if (m_impl->platform) m_impl->platform->setWindowOpacity(opacity);
}

void Context::setWindowPos(i32 x, i32 y) {
    if (m_impl->platform) m_impl->platform->setWindowPos(x, y);
}

Vec2 Context::windowPos() const {
    return m_impl->platform ? m_impl->platform->windowPos() : Vec2{};
}

Vec2 Context::screenSize() const {
    return m_impl->platform ? m_impl->platform->screenSize() : viewport();
}

Rect Context::workArea() const {
    return m_impl->platform ? m_impl->platform->workArea() : Rect{ 0.0f, 0.0f, m_impl->viewW, m_impl->viewH };
}

void Context::minimizeWindow() {
    if (m_impl->platform) m_impl->platform->minimize();
}

void Context::toggleMaximizeWindow() {
    if (m_impl->platform) m_impl->platform->toggleMaximize();
}

bool Context::isWindowMaximized() const {
    return m_impl->platform ? m_impl->platform->isMaximized() : false;
}

bool Context::isWindowMinimized() const {
    return m_impl->platform ? m_impl->platform->isMinimized() : false;
}

bool Context::isWindowFocused() const {
    return m_impl->platform ? m_impl->platform->isFocused() : true;
}

void Context::focusWindow() {
    if (m_impl->platform) m_impl->platform->focusWindow();
}

void Context::setMinWindowSize(i32 w, i32 h) {
    if (m_impl->platform) m_impl->platform->setMinSize(w, h);
}

void Context::requestClose() {
    if (m_impl->platform) m_impl->platform->requestClose();
}

bool Context::loadFont(Str path, TextFamily slot) {
    bool ok = m_impl->text ? m_impl->text->loadFont(path, slot) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::loadFontFromMemory(Span<const u8> data, TextFamily slot) {
    bool ok = m_impl->text ? m_impl->text->loadFontFromMemory(data, slot) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::loadFontStyled(Str path, TextFamily slot, Weight weight, bool italic) {
    bool ok = m_impl->text ? m_impl->text->loadFontStyled(path, slot, weight, italic) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::loadFontStyledFromMemory(Span<const u8> data, TextFamily slot, Weight weight, bool italic) {
    bool ok = m_impl->text ? m_impl->text->loadFontStyledFromMemory(data, slot, weight, italic) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::loadFontFamily(Str familyName, TextFamily slot) {
    bool ok = m_impl->text ? m_impl->text->loadFontFamily(familyName, slot) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::addFallbackFont(Str path) {
    bool ok = m_impl->text ? m_impl->text->addFallbackFont(path) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

bool Context::addFallbackFontFromMemory(Span<const u8> data) {
    bool ok = m_impl->text ? m_impl->text->addFallbackFontFromMemory(data) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}

void Context::clearCustomFonts(TextFamily slot) {
    if (m_impl->text) {
        m_impl->text->clearCustomFonts(slot);
        m_impl->redrawRequested = true;
    }
}

void Context::setFontRenderMode(FontRenderMode mode) {
    if (m_impl->text) {
        m_impl->text->setRenderMode(mode);
        m_impl->redrawRequested = true;
    }
}

FontRenderMode Context::fontRenderMode() const {
    return m_impl->text ? m_impl->text->renderMode() : FontRenderMode::Auto;
}

}
