#pragma once

#include <draw.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <string>
#include <vector>
#include <windows.h>

namespace laque::d3d12api {

struct D12ShaderSlot {
    ID3D12PipelineState* pso = nullptr;
};

struct D12TexSlot {
    ID3D12Resource* res = nullptr;
    ID3D12Resource* up = nullptr;
    u32 srvIdx = 0;
    u32 w = 0;
    u32 h = 0;
    bool uploaded = false;
    bool isFloat = false;
};

struct D12State {
    HWND hwnd = nullptr;
    ID3D12Device* dev = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGISwapChain3* swap = nullptr;
    ID3D12DescriptorHeap* rtvHeap = nullptr;
    ID3D12DescriptorHeap* srvHeap = nullptr;
    UINT rtvStep = 0;
    UINT srvStep = 0;
    u32 nextSrv = 4;
    ID3D12Resource* back[2] = {};
    ID3D12CommandAllocator* alloc[2] = {};
    UINT64 frameFence[2] = {};
    ID3D12Resource* vb[2] = {};
    UINT64 vbBytes[2] = {};
    u32 frameSlot = 0;
    ID3D12GraphicsCommandList* cmd = nullptr;
    ID3D12RootSignature* root = nullptr;
    ID3D12PipelineState* pso = nullptr;
    ID3D12RootSignature* fxRoot = nullptr;
    ID3D12PipelineState* blurPso = nullptr;
    ID3D12Resource* atlas = nullptr;
    ID3D12Resource* atlasUp = nullptr;
    u32 atlasW = 0, atlasH = 0;
    ID3D12Resource* sceneCopy = nullptr;
    ID3D12Resource* blurTex = nullptr;
    u32 blurW = 0, blurH = 0;
    bool blurValid = false;
    ID3D12Fence* fence = nullptr;
    UINT64 fenceVal = 0;
    HANDLE fenceEv = nullptr;
    UINT lastIdx = 0;
    u32 w = 1280, h = 800;
    std::vector<D12ShaderSlot> shaders;
    std::vector<D12TexSlot> textures;
    std::string lastShaderError;
    ID3D12Resource* fxCb = nullptr;
    u32 fxCbOffset = 0;
    ID3D12Resource* blurCb = nullptr;
};

inline constexpr u32 kMaxD12Srvs = 64;
inline constexpr u32 kD12FxCbSlots = 128;
inline constexpr u32 kD12FxCbAlign = 256;

bool initD12Fx(D12State& st);
void releaseD12Fx(D12State& st);
ShaderId createD12Shader(D12State& st, Str hlslPixelSrc, Str entry);
void destroyD12Shader(D12State& st, ShaderId shader);
void drawD12Shader(D12State& st, const DrawList& list, const ShaderCall& call, UINT bbIdx);
void runD12BackdropBlur(D12State& st, UINT bbIdx);
TextureId createD12TextureRgba(D12State& st, u32 width, u32 height, const u8* rgba);
bool updateD12TextureRgba(D12State& st, TextureId tex, u32 width, u32 height, const u8* rgba);
TextureId createD12TextureFloat(D12State& st, u32 width, u32 height, const f32* rgba);
bool updateD12TextureFloat(D12State& st, TextureId tex, u32 width, u32 height, const f32* rgba);
void destroyD12Texture(D12State& st, TextureId tex);
void uploadPendingD12Textures(D12State& st);
D3D12_GPU_DESCRIPTOR_HANDLE d12SrvGpu(const D12State& st, u32 idx);
D3D12_CPU_DESCRIPTOR_HANDLE d12SrvCpu(const D12State& st, u32 idx);
D3D12_CPU_DESCRIPTOR_HANDLE d12RtvCpu(const D12State& st, u32 idx);
D3D12_HEAP_PROPERTIES d12HeapProps(D3D12_HEAP_TYPE type);
D3D12_RESOURCE_DESC d12BufDesc(UINT64 size);
D3D12_RESOURCE_BARRIER d12Barrier(ID3D12Resource* res, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

}
