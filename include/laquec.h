#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LqApp LqApp;
typedef struct LqContext LqContext;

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

typedef struct LqAppConfig {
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

typedef struct LqStyle {
    uint8_t dir;
    uint8_t layout;
    uint8_t wrap;
    uint8_t justify;
    uint8_t align;
    uint8_t gridCols;
    uint8_t gridRows;
    uint8_t colSpan;
    uint8_t rowSpan;
    float w;
    float h;
    int32_t growW;
    int32_t growH;
    float padT;
    float padR;
    float padB;
    float padL;
    float gap;
    float rowGap;
    float colGap;
    float radius;
    float cornerSmooth;
    float borderW;
    LqColor bg;
    LqColor borderColor;
    float blur;
    float opacity;
    int32_t clip;
    int32_t interactive;
} LqStyle;

typedef struct LqTextStyle {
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
    int32_t focused;
    int32_t changed;
} LqResponse;

typedef void (*LqFrameFn)(LqContext* ui, void* user);

LqAppConfig lqDefaultAppConfig(void);
LqStyle lqDefaultStyle(void);
LqTextStyle lqDefaultTextStyle(void);
LqColor lqColorHex(uint32_t rgb, float alpha);

LqApp* lqAppCreate(void);
void lqAppDestroy(LqApp* app);
int32_t lqAppInit(LqApp* app, const LqAppConfig* config);
void lqAppRun(LqApp* app, LqFrameFn build, void* user);
void lqAppRenderFrame(LqApp* app, LqFrameFn build, void* user);
LqContext* lqAppContext(LqApp* app);
uint8_t lqAppActiveBackend(const LqApp* app);
void lqAppRequestClose(LqApp* app);

const char* lqPlatformName(void);
const char* lqBackendName(uint8_t backend);
int32_t lqNeedsRedraw(const LqContext* ui);
void lqViewport(const LqContext* ui, float* outW, float* outH);
void lqSetThemePreset(LqContext* ui, int32_t preset);

void lqBeginBox(LqContext* ui, const char* key, const LqStyle* style);
void lqBeginRow(LqContext* ui, const char* key, const LqStyle* style);
void lqBeginCol(LqContext* ui, const char* key, const LqStyle* style);
void lqBeginGrid(LqContext* ui, const char* key, const LqStyle* style);
void lqBeginScroll(LqContext* ui, const char* key, const LqStyle* style);
void lqEnd(LqContext* ui);
void lqSpacer(LqContext* ui, float weight);
void lqDivider(LqContext* ui, int32_t vertical, float thickness);

void lqText(LqContext* ui, const char* text, const LqTextStyle* style);
LqResponse lqButton(LqContext* ui, const char* label, int32_t variant);
int32_t lqToggle(LqContext* ui, const char* label, int32_t* value);
int32_t lqCheckbox(LqContext* ui, const char* label, int32_t* value);
int32_t lqSlider(LqContext* ui, const char* key, float* value, float minV, float maxV, float width);
void lqProgressBar(LqContext* ui, float value01, float height, LqColor color);

void lqEmitRect(LqContext* ui, LqRect rect, LqColor bg, float radius, float cornerSmooth, uint8_t layer);
void lqEmitLine(LqContext* ui, float x0, float y0, float x1, float y1, float width, LqColor color, uint8_t layer);
void lqEmitCircle(LqContext* ui, float cx, float cy, float radius, LqColor color, uint8_t layer);

#ifdef __cplusplus
}
#endif
