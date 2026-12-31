#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(LAQUE_BUILD_DLL)
#define LAQUE_API __declspec(dllexport)
#elif defined(LAQUE_USE_DLL)
#define LAQUE_API __declspec(dllimport)
#else
#define LAQUE_API
#endif
#elif defined(LAQUE_BUILD_SHARED)
#define LAQUE_API __attribute__((visibility("default")))
#else
#define LAQUE_API
#endif

#define LAQUE_C_ABI_VERSION 2u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LqApp LqApp;
typedef struct LqContext LqContext;
typedef struct LqHeadless LqHeadless;

typedef struct LqStr {
    const char* data;
    size_t len;
} LqStr;

typedef struct LqColor {
    float r;
    float g;
    float b;
    float a;
} LqColor;

typedef struct LqRect {
    float x;
    float y;
    float w;
    float h;
} LqRect;

typedef struct LqPad {
    float t;
    float r;
    float b;
    float l;
} LqPad;

typedef struct LqShadow {
    float ox;
    float oy;
    float blur;
    float spread;
    LqColor color;
} LqShadow;

typedef struct LqAppConfig {
    uint32_t structSize;
    const char* title;
    int32_t width;
    int32_t height;
    int32_t minWidth;
    int32_t minHeight;
    int32_t frameless;
    int32_t vsync;
    int32_t darkTitlebar;
    int32_t resizable;
    int32_t overlay;
    int32_t alwaysOnTop;
    int32_t clickThrough;
    int32_t startMaximized;
    uint8_t backend;
} LqAppConfig;

typedef struct LqEvent {
    uint8_t kind;
    float x;
    float y;
    float dx;
    float dy;
    uint8_t button;
    uint16_t key;
    uint8_t mods;
    uint32_t codepoint;
    int32_t repeat;
    int32_t pointerId;
    float pressure;
} LqEvent;

typedef struct LqFrameStats {
    float frameMs;
    float fps;
    uint32_t nodes;
    uint32_t quads;
    uint32_t glyphs;
    uint32_t tris;
    uint32_t blurPasses;
    uint32_t drawCmds;
    uint32_t dupIds;
} LqFrameStats;

typedef struct LqStyle {
    uint32_t structSize;
    uint8_t dir;
    uint8_t layout;
    uint8_t wrap;
    uint8_t justify;
    uint8_t align;
    uint8_t alignSelf;
    uint8_t pos;
    uint8_t blendMode;
    uint8_t cursor;
    uint8_t layer;
    uint8_t gridCols;
    uint8_t gridRows;
    uint8_t colSpan;
    uint8_t rowSpan;
    float w;
    float h;
    float minW;
    float minH;
    float maxW;
    float maxH;
    float flexGrow;
    float flexShrink;
    int32_t growW;
    int32_t growH;
    float padT;
    float padR;
    float padB;
    float padL;
    float marginT;
    float marginR;
    float marginB;
    float marginL;
    float gap;
    float rowGap;
    float colGap;
    float left;
    float top;
    float right;
    float bottom;
    int32_t hasLeft;
    int32_t hasTop;
    int32_t hasRight;
    int32_t hasBottom;
    float stickyTop;
    float stickyBottom;
    float stickyLeft;
    float stickyRight;
    int32_t hasStickyTop;
    int32_t hasStickyBottom;
    int32_t hasStickyLeft;
    int32_t hasStickyRight;
    float radius;
    float cornerSmooth;
    float borderW;
    LqColor bg;
    LqColor borderColor;
    uint8_t gradKind;
    float gradAngleDeg;
    LqColor gradFrom;
    LqColor gradTo;
    float outlineW;
    float outlineOffset;
    LqColor outlineColor;
    LqShadow shadow;
    LqShadow insetShadow;
    float blur;
    float opacity;
    int32_t clip;
    int32_t scrollX;
    int32_t scrollY;
    int32_t interactive;
    int32_t focusable;
    int32_t displayNone;
    int32_t visibilityHidden;
    int32_t pointerEventsNone;
} LqStyle;

typedef struct LqTextStyle {
    uint32_t structSize;
    float size;
    uint8_t family;
    uint8_t weight;
    uint8_t align;
    int32_t wrap;
    int32_t ellipsis;
    LqColor color;
} LqTextStyle;

typedef struct LqResponse {
    uint64_t id;
    LqRect rect;
    int32_t hovered;
    int32_t pressed;
    int32_t clicked;
    int32_t rightClicked;
    int32_t focused;
    int32_t changed;
} LqResponse;

typedef void (*LqFrameFn)(LqContext* ui, void* user);

LAQUE_API uint32_t lqAbiVersion(void);
LAQUE_API LqAppConfig lqDefaultAppConfig(void);
LAQUE_API LqStyle lqDefaultStyle(void);
LAQUE_API LqTextStyle lqDefaultTextStyle(void);
LAQUE_API LqColor lqColorHex(uint32_t rgb, float alpha);
LAQUE_API LqStr lqStrFromCStr(const char* s);

LAQUE_API LqApp* lqAppCreate(void);
LAQUE_API void lqAppDestroy(LqApp* app);
LAQUE_API int32_t lqAppInit(LqApp* app, const LqAppConfig* config);
LAQUE_API void lqAppRun(LqApp* app, LqFrameFn build, void* user);
LAQUE_API void lqAppRenderFrame(LqApp* app, LqFrameFn build, void* user);
LAQUE_API LqContext* lqAppContext(LqApp* app);
LAQUE_API uint8_t lqAppActiveBackend(const LqApp* app);
LAQUE_API void lqAppRequestClose(LqApp* app);
LAQUE_API int32_t lqAppSaveSnapshot(LqApp* app, const char* path);

LAQUE_API LqHeadless* lqHeadlessCreate(float width, float height, float dpiScale);
LAQUE_API void lqHeadlessDestroy(LqHeadless* h);
LAQUE_API LqContext* lqHeadlessContext(LqHeadless* h);
LAQUE_API void lqHeadlessSetSize(LqHeadless* h, float width, float height, float dpiScale);
LAQUE_API void lqBeginFrame(LqContext* ui, float width, float height, float dpiScale, float dt);
LAQUE_API void lqEndFrame(LqContext* ui);
LAQUE_API void lqPushEvent(LqContext* ui, const LqEvent* ev);

LAQUE_API const char* lqPlatformName(void);
LAQUE_API const char* lqBackendName(uint8_t backend);
LAQUE_API int32_t lqIsBackendSupported(uint8_t backend);
LAQUE_API int32_t lqNeedsRedraw(const LqContext* ui);
LAQUE_API void lqViewport(const LqContext* ui, float* outW, float* outH);
LAQUE_API float lqDpiScale(const LqContext* ui);
LAQUE_API double lqTimeSeconds(const LqContext* ui);
LAQUE_API LqFrameStats lqGetFrameStats(const LqContext* ui);
LAQUE_API void lqSetThemePreset(LqContext* ui, int32_t preset);
LAQUE_API void lqSetWindowTitle(LqContext* ui, const char* title);
LAQUE_API LqStr lqGetClipboard(const LqContext* ui);
LAQUE_API void lqSetClipboard(LqContext* ui, const char* text);
LAQUE_API int32_t lqIsTouchActive(const LqContext* ui);
LAQUE_API float lqPinchDelta(const LqContext* ui);
LAQUE_API LqPad lqSafeAreaInsets(const LqContext* ui);

LAQUE_API void lqSetA11yEnabled(LqContext* ui, int32_t enabled);
LAQUE_API size_t lqDumpA11yJson(const LqContext* ui, char* outBuf, size_t outCap);
LAQUE_API size_t lqAuditUiJson(const LqContext* ui, char* outBuf, size_t outCap);
LAQUE_API uint64_t lqFindA11yIdByName(const LqContext* ui, const char* name, uint8_t role);
LAQUE_API void lqInjectClick(LqContext* ui, uint64_t id);
LAQUE_API int32_t lqInjectClickByName(LqContext* ui, const char* name, uint8_t role);
LAQUE_API void lqInjectHover(LqContext* ui, uint64_t id);
LAQUE_API void lqInjectMove(LqContext* ui, float x, float y);
LAQUE_API void lqInjectScroll(LqContext* ui, float x, float y, float dy, float dx);
LAQUE_API void lqInjectDrag(LqContext* ui, float x0, float y0, float x1, float y1, int32_t steps);
LAQUE_API void lqInjectKey(LqContext* ui, uint16_t key, uint8_t mods);
LAQUE_API void lqInjectText(LqContext* ui, const char* utf8);
LAQUE_API void lqSetStrictIds(LqContext* ui, int32_t enabled);

LAQUE_API void lqPushId(LqContext* ui, const char* key);
LAQUE_API void lqPushIdInt(LqContext* ui, int32_t index);
LAQUE_API void lqPopId(LqContext* ui);
LAQUE_API uint64_t lqMakeId(LqContext* ui, const char* key);
LAQUE_API LqResponse lqLastResponse(const LqContext* ui);
LAQUE_API void lqSetFocus(LqContext* ui, uint64_t id);
LAQUE_API void lqClearFocus(LqContext* ui);
LAQUE_API float lqScrollY(const LqContext* ui, uint64_t id);
LAQUE_API void lqSetScrollY(LqContext* ui, uint64_t id, float y);

LAQUE_API void lqBeginBox(LqContext* ui, const char* key, const LqStyle* style);
LAQUE_API void lqBeginRow(LqContext* ui, const char* key, const LqStyle* style);
LAQUE_API void lqBeginCol(LqContext* ui, const char* key, const LqStyle* style);
LAQUE_API void lqBeginGrid(LqContext* ui, const char* key, const LqStyle* style);
LAQUE_API void lqBeginScroll(LqContext* ui, const char* key, const LqStyle* style);
LAQUE_API void lqEnd(LqContext* ui);
LAQUE_API void lqSpacer(LqContext* ui, float weight);
LAQUE_API void lqDivider(LqContext* ui, int32_t vertical, float thickness);

LAQUE_API void lqText(LqContext* ui, const char* text, const LqTextStyle* style);
LAQUE_API LqResponse lqButton(LqContext* ui, const char* label, int32_t variant);
LAQUE_API LqResponse lqIconButton(LqContext* ui, const char* key, uint16_t icon, float size, int32_t active);
LAQUE_API int32_t lqToggle(LqContext* ui, const char* label, int32_t* value);
LAQUE_API int32_t lqCheckbox(LqContext* ui, const char* label, int32_t* value);
LAQUE_API int32_t lqSlider(LqContext* ui, const char* key, float* value, float minV, float maxV, float width);
LAQUE_API int32_t lqRangeSlider(LqContext* ui, const char* key, float* lo, float* hi, float minV, float maxV, float width);
LAQUE_API void lqProgressBar(LqContext* ui, float value01, float height, LqColor color);
LAQUE_API int32_t lqInput(LqContext* ui, const char* key, char* buf, size_t cap, const char* placeholder, float width);
LAQUE_API int32_t lqCombo(LqContext* ui, const char* key, int32_t* selected, const char* const* items, int32_t count, float height);
LAQUE_API int32_t lqSegmented(LqContext* ui, const char* key, int32_t* selected, const char* const* items, int32_t count, float height);
LAQUE_API void lqBadge(LqContext* ui, const char* label, LqColor bg, LqColor fg);
LAQUE_API void lqSpinner(LqContext* ui, float size, LqColor color, float stroke);
LAQUE_API int32_t lqAlert(LqContext* ui, const char* key, int32_t kind, const char* title, const char* detail, int32_t closable);
LAQUE_API int32_t lqChip(LqContext* ui, const char* key, const char* text, int32_t* selected);

LAQUE_API uint32_t lqLoadTexture(LqContext* ui, const char* path);
LAQUE_API uint32_t lqCreateTextureRgba(LqContext* ui, uint32_t w, uint32_t h, const uint8_t* rgba);
LAQUE_API void lqDestroyTexture(LqContext* ui, uint32_t tex);
LAQUE_API int32_t lqLoadFont(LqContext* ui, const char* path, uint8_t family);
LAQUE_API int32_t lqLoadFontStyled(LqContext* ui, const char* path, uint8_t family, uint8_t weight, int32_t italic);
LAQUE_API int32_t lqLoadFontMemory(LqContext* ui, const uint8_t* data, uint32_t size, uint8_t family);
LAQUE_API int32_t lqLoadFontFamily(LqContext* ui, const char* familyName, uint8_t family);
LAQUE_API int32_t lqAddFallbackFont(LqContext* ui, const char* path);
LAQUE_API void lqClearCustomFonts(LqContext* ui, uint8_t family);
LAQUE_API void lqSetFontRenderMode(LqContext* ui, uint8_t mode);

LAQUE_API void lqEmitRect(LqContext* ui, LqRect rect, LqColor bg, float radius, float cornerSmooth, uint8_t layer);
LAQUE_API void lqEmitGradientRect(LqContext* ui, LqRect rect, uint8_t gradKind, float angleDeg, LqColor from, LqColor to, float radius, uint8_t layer);
LAQUE_API void lqEmitBorderRect(LqContext* ui, LqRect rect, float borderW, LqColor borderColor, float radius, uint8_t layer);
LAQUE_API void lqEmitShadow(LqContext* ui, LqRect rect, LqShadow shd, float radius, int32_t inset, uint8_t layer);
LAQUE_API void lqEmitLine(LqContext* ui, float x0, float y0, float x1, float y1, float width, LqColor color, uint8_t layer);
LAQUE_API void lqEmitCircle(LqContext* ui, float cx, float cy, float radius, LqColor color, uint8_t layer);
LAQUE_API void lqEmitRing(LqContext* ui, float cx, float cy, float radius, float width, LqColor color, uint8_t layer);
LAQUE_API void lqEmitText(LqContext* ui, const char* text, float x, float y, const LqTextStyle* style, uint8_t layer);
LAQUE_API void lqEmitImage(LqContext* ui, uint32_t tex, LqRect rect, float radius, uint8_t fit, LqColor tint, uint8_t layer);

#ifdef __cplusplus
}
#endif
