#pragma once

#include <draw.h>
#include <d3d9.h>
#include <string>
#include <vector>
#include <windows.h>

namespace laque::d3d9api {

struct D9ShaderSlot {
    IDirect3DPixelShader9* ps = nullptr;
};

struct D9TexSlot {
    IDirect3DTexture9* tex = nullptr;
    u32 w = 0;
    u32 h = 0;
};

struct D9FxVert {
    f32 x, y, u, v;
};

struct D9State {
    HWND hwnd = nullptr;
    IDirect3D9* d3d = nullptr;
    IDirect3DDevice9* dev = nullptr;
    D3DPRESENT_PARAMETERS pp{};
    IDirect3DVertexShader9* fxVS = nullptr;
    IDirect3DVertexDeclaration9* fxDecl = nullptr;
    IDirect3DVertexBuffer9* fxVb = nullptr;
    IDirect3DPixelShader9* blurPS = nullptr;
    IDirect3DTexture9* sceneTex = nullptr;
    IDirect3DSurface9* sceneSurf = nullptr;
    IDirect3DTexture9* blurTex = nullptr;
    IDirect3DSurface9* blurSurf = nullptr;
    u32 blurW = 0, blurH = 0;
    bool blurValid = false;
    u32 w = 1280, h = 800;
    std::vector<D9ShaderSlot> shaders;
    std::vector<D9TexSlot> textures;
    std::string lastShaderError;
};

bool initD9Fx(D9State& st);
void releaseD9Fx(D9State& st);
ShaderId createD9Shader(D9State& st, Str hlslPixelSrc, Str entry);
ShaderId createD9BuiltinShader(D9State& st, u32 kind);
void destroyD9Shader(D9State& st, ShaderId shader);
void drawD9Shader(D9State& st, const DrawList& list, const ShaderCall& call);
void runD9BackdropBlur(D9State& st);
TextureId createD9TextureRgba(D9State& st, u32 width, u32 height, const u8* rgba);
void destroyD9Texture(D9State& st, TextureId tex);

}
