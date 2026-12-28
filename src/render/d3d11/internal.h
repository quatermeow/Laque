#pragma once

#include <backend.h>
#include <d3d11_1.h>
#include <dcomp.h>
#include <dxgi1_4.h>
#include <string>
#include <vector>
#include <windows.h>

namespace laque {

constexpr u32 kBlurLevels = 5;
constexpr u32 kMaxLayerDepth = 4;

struct FrameConstants {
    f32 viewW;
    f32 viewH;
    f32 dpi;
    f32 time;
    f32 mouseX;
    f32 mouseY;
    f32 pad0;
    f32 pad1;
};

struct BlurConstants {
    f32 invW;
    f32 invH;
    f32 offset;
    f32 mode;
};

struct BloomConstants {
    f32 threshold;
    f32 knee;
    f32 intensity;
    f32 pad;
};

struct DrawConstants {
    u32 baseInst;
    u32 pad0;
    u32 pad1;
    u32 pad2;
};

struct ShaderCallConstants {
    f32 rectX;
    f32 rectY;
    f32 rectW;
    f32 rectH;
    f32 clipX;
    f32 clipY;
    f32 clipW;
    f32 clipH;
    f32 clipRadTL;
    f32 clipRadTR;
    f32 clipRadBR;
    f32 clipRadBL;
    f32 radTL;
    f32 radTR;
    f32 radBR;
    f32 radBL;
    f32 opacity;
    f32 emissive;
    f32 pad0;
    f32 pad1;
    Vec4 p0;
    Vec4 p1;
    Vec4 p2;
    Vec4 p3;
};

struct TextureSlot {
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    u32 width = 0;
    u32 height = 0;
    bool dynamicSingleMip = false;
    bool isFloat = false;
};

struct ShaderSlot {
    ID3D11PixelShader* ps = nullptr;
};

struct D3D11State {
    HWND hwnd = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    ID3D11DeviceContext1* ctx1 = nullptr;
    IDXGISwapChain1* swap = nullptr;
    HANDLE frameLatencyWait = nullptr;
    bool latencySignaled = true;
    ID3D11Texture2D* backBuf = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    IDCompositionDevice* dcompDev = nullptr;
    IDCompositionTarget* dcompTarget = nullptr;
    IDCompositionVisual* dcompVisual = nullptr;
    bool transparent = false;
    bool isChild = false;
    D3D11State* sharedOwner = nullptr;

    ID3D11Texture2D* sceneCopy = nullptr;
    ID3D11ShaderResourceView* sceneSrv = nullptr;
    ID3D11Texture2D* blurTex[kBlurLevels] = {};
    ID3D11RenderTargetView* blurRtv[kBlurLevels] = {};
    ID3D11ShaderResourceView* blurSrv[kBlurLevels] = {};
    ID3D11Texture2D* blurOutTex[kBlurLevels] = {};
    ID3D11RenderTargetView* blurOutRtv[kBlurLevels] = {};
    ID3D11ShaderResourceView* blurOutSrv[kBlurLevels] = {};
    u32 blurW[kBlurLevels] = {};
    u32 blurH[kBlurLevels] = {};

    ID3D11Texture2D* emissiveTex = nullptr;
    ID3D11RenderTargetView* emissiveRtv = nullptr;
    ID3D11ShaderResourceView* emissiveSrv = nullptr;
    ID3D11Texture2D* bloomTex[kBlurLevels] = {};
    ID3D11RenderTargetView* bloomRtv[kBlurLevels] = {};
    ID3D11ShaderResourceView* bloomSrv[kBlurLevels] = {};
    u32 bloomW[kBlurLevels] = {};
    u32 bloomH[kBlurLevels] = {};

    ID3D11Texture2D* atlasTex = nullptr;
    ID3D11ShaderResourceView* atlasSrv = nullptr;
    u32 atlasW = 0;
    u32 atlasH = 0;

    ID3D11Texture2D* layerTex[kMaxLayerDepth] = {};
    ID3D11RenderTargetView* layerRtv[kMaxLayerDepth] = {};
    ID3D11ShaderResourceView* layerSrv[kMaxLayerDepth] = {};
    f32 layerOpacity[kMaxLayerDepth] = {};
    u8 layerBlend[kMaxLayerDepth] = {};
    u32 layerDepth = 0;
    bool externalMode = false;

    std::vector<TextureSlot> textures;
    std::vector<ShaderSlot> shaders;
    std::string lastShaderError;

    ID3D11VertexShader* quadVS = nullptr;
    ID3D11PixelShader* quadSolidPS = nullptr;
    ID3D11PixelShader* quadSolidNBPS = nullptr;
    ID3D11PixelShader* quadShadowPS = nullptr;
    ID3D11PixelShader* quadInsetPS = nullptr;
    ID3D11PixelShader* quadImagePS = nullptr;
    ID3D11PixelShader* quadBackdropPS = nullptr;
    ID3D11VertexShader* glyphVS = nullptr;
    ID3D11PixelShader* glyphPS = nullptr;
    ID3D11VertexShader* triVS = nullptr;
    ID3D11PixelShader* triPS = nullptr;
    ID3D11InputLayout* triLayout = nullptr;
    ID3D11VertexShader* fullVS = nullptr;
    ID3D11VertexShader* shaderBoxVS = nullptr;
    ID3D11PixelShader* blurDownPS = nullptr;
    ID3D11PixelShader* blurUpPS = nullptr;
    ID3D11PixelShader* bloomThreshPS = nullptr;
    ID3D11PixelShader* bloomCompPS = nullptr;
    ID3D11PixelShader* layerCompPS = nullptr;

    ID3D11BlendState* blendPremul = nullptr;
    ID3D11BlendState* blendAdditive = nullptr;
    ID3D11BlendState* blendScreen = nullptr;
    ID3D11BlendState* blendMultiply = nullptr;
    ID3D11BlendState* blendReplace = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11DepthStencilState* depthOff = nullptr;
    ID3D11SamplerState* linearClamp = nullptr;

    ID3D11Buffer* frameCB = nullptr;
    ID3D11Buffer* blurCB = nullptr;
    ID3D11Buffer* bloomCB = nullptr;
    ID3D11Buffer* drawCB = nullptr;
    ID3D11Buffer* drawRingCB = nullptr;
    u32 drawRingCursor = 0;
    u32 drawRingCap = 0;
    ID3D11Buffer* shaderCB = nullptr;
    ID3D11Buffer* layerCB = nullptr;
    ID3D11Buffer* quadBuf = nullptr;
    ID3D11ShaderResourceView* quadSrv = nullptr;
    u32 quadCap = 0;
    ID3D11Buffer* glyphBuf = nullptr;
    ID3D11ShaderResourceView* glyphSrv = nullptr;
    u32 glyphCap = 0;
    ID3D11Buffer* triBuf = nullptr;
    u32 triCap = 0;

    u32 width = 1280;
    u32 height = 800;
    bool blurValid = false;
    u32 blurBuiltLevels = 0;
    bool bloomActive = false;
};

bool createD3D11Targets(D3D11State& st, u32 width, u32 height);
void releaseD3D11Targets(D3D11State& st);
bool initD3D11Pipelines(D3D11State& st);
void releaseD3D11Pipelines(D3D11State& st);

bool ensureD3D11BlurTargets(D3D11State& st);
void releaseD3D11BlurTargets(D3D11State& st);
void runD3D11BackdropBlur(D3D11State& st, f32 radius);

bool ensureD3D11BloomTargets(D3D11State& st);
void releaseD3D11BloomTargets(D3D11State& st);
void clearD3D11Emissive(D3D11State& st);
void runD3D11Bloom(D3D11State& st, const BloomConfig& cfg);

void bindD3D11MainTargets(D3D11State& st);
void pushD3D11Layer(D3D11State& st, f32 opacity, u8 blendMode = 0);
void popD3D11Layer(D3D11State& st);
void releaseD3D11Layers(D3D11State& st);

TextureId createD3D11TextureRgba(D3D11State& st, u32 width, u32 height, const u8* rgba);
bool updateD3D11TextureRgba(D3D11State& st, TextureId tex, u32 width, u32 height, const u8* rgba);
TextureId createD3D11TextureFloat(D3D11State& st, u32 width, u32 height, const f32* rgba);
bool updateD3D11TextureFloat(D3D11State& st, TextureId tex, u32 width, u32 height, const f32* rgba);
TextureId loadD3D11Texture(D3D11State& st, Str path);
TextureId loadD3D11TextureFromMemory(D3D11State& st, Span<const u8> data);
Vec2 getD3D11TextureSize(const D3D11State& st, TextureId tex);
void destroyD3D11Texture(D3D11State& st, TextureId tex);
ID3D11ShaderResourceView* getD3D11TextureSrv(const D3D11State& st, TextureId tex);
void releaseAllD3D11Textures(D3D11State& st);

ShaderId createD3D11Shader(D3D11State& st, Str hlslPixelSrc, Str entry);
void destroyD3D11Shader(D3D11State& st, ShaderId shader);
void drawD3D11CustomShader(D3D11State& st, const ShaderCall& call);
void releaseAllD3D11Shaders(D3D11State& st);

void renderD3D11Frame(D3D11State& st, const DrawList& list);
bool saveD3D11Snapshot(D3D11State& st, Str path);

Renderer* createD3D11Renderer();

}
