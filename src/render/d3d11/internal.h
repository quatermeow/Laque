#pragma once

#include <backend.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <windows.h>

namespace laque {

struct FrameConstants {
    f32 viewW;
    f32 viewH;
    f32 dpi;
    f32 time;
};

struct BlurConstants {
    f32 invW;
    f32 invH;
    f32 offset;
    f32 pad;
};

struct DrawConstants {
    u32 baseInst;
    u32 pad0;
    u32 pad1;
    u32 pad2;
};

struct D3D11State {
    HWND hwnd = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain1* swap = nullptr;
    ID3D11Texture2D* backBuf = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    IDCompositionDevice* dcompDev = nullptr;
    IDCompositionTarget* dcompTarget = nullptr;
    IDCompositionVisual* dcompVisual = nullptr;
    bool transparent = false;

    ID3D11Texture2D* sceneCopy = nullptr;
    ID3D11ShaderResourceView* sceneSrv = nullptr;
    ID3D11Texture2D* blurTex[3] = {};
    ID3D11RenderTargetView* blurRtv[3] = {};
    ID3D11ShaderResourceView* blurSrv[3] = {};
    u32 blurW[3] = {};
    u32 blurH[3] = {};

    ID3D11Texture2D* atlasTex = nullptr;
    ID3D11ShaderResourceView* atlasSrv = nullptr;
    u32 atlasW = 0;
    u32 atlasH = 0;

    ID3D11VertexShader* quadVS = nullptr;
    ID3D11PixelShader* quadPS = nullptr;
    ID3D11VertexShader* glyphVS = nullptr;
    ID3D11PixelShader* glyphPS = nullptr;
    ID3D11VertexShader* triVS = nullptr;
    ID3D11PixelShader* triPS = nullptr;
    ID3D11InputLayout* triLayout = nullptr;
    ID3D11VertexShader* fullVS = nullptr;
    ID3D11PixelShader* blurDownPS = nullptr;
    ID3D11PixelShader* blurUpPS = nullptr;

    ID3D11BlendState* blendPremul = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11DepthStencilState* depthOff = nullptr;
    ID3D11SamplerState* linearClamp = nullptr;

    ID3D11Buffer* frameCB = nullptr;
    ID3D11Buffer* blurCB = nullptr;
    ID3D11Buffer* drawCB = nullptr;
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
};

bool createD3D11Targets(D3D11State& st, u32 width, u32 height);
void releaseD3D11Targets(D3D11State& st);
bool initD3D11Pipelines(D3D11State& st);
void releaseD3D11Pipelines(D3D11State& st);
bool ensureD3D11BlurTargets(D3D11State& st);
void releaseD3D11BlurTargets(D3D11State& st);
void runD3D11BackdropBlur(D3D11State& st, f32 radius);
void renderD3D11Frame(D3D11State& st, const DrawList& list);
bool saveD3D11Snapshot(D3D11State& st, Str path);

Renderer* createD3D11Renderer();

}
