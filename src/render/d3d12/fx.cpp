#include "render/core/shaderx.h"
#include "render/d3d12/internal.h"
#include "render/d3d11/postshaders.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cstring>

namespace laque::d3d12api {

namespace {

constexpr const char* kD12BlurSrc = R"(
cbuffer BlurCB : register(b0) {
    float invW;
    float invH;
    float offset;
    float pad;
};
Texture2D gSrc : register(t0);
SamplerState gLinear : register(s0);
struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};
VSOut vsFull(uint vid : SV_VertexID) {
    float2 p = float2((vid << 1) & 2, vid & 2);
    VSOut o;
    o.uv = p;
    o.pos = float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
    return o;
}
float4 psBlur(VSOut i) : SV_Target {
    float2 o = float2(invW, invH) * offset;
    float4 s = gSrc.Sample(gLinear, i.uv) * 4.0;
    s += gSrc.Sample(gLinear, i.uv + float2(-o.x, -o.y));
    s += gSrc.Sample(gLinear, i.uv + float2(o.x, -o.y));
    s += gSrc.Sample(gLinear, i.uv + float2(-o.x, o.y));
    s += gSrc.Sample(gLinear, i.uv + float2(o.x, o.y));
    s += gSrc.Sample(gLinear, i.uv + float2(-o.x * 2.0, 0.0));
    s += gSrc.Sample(gLinear, i.uv + float2(o.x * 2.0, 0.0));
    s += gSrc.Sample(gLinear, i.uv + float2(0.0, -o.y * 2.0));
    s += gSrc.Sample(gLinear, i.uv + float2(0.0, o.y * 2.0));
    return s * (1.0 / 12.0);
}
)";

struct FxCbData {
    f32 viewW, viewH, dpi, time;
    f32 mouseX, mouseY, fpad0, fpad1;
    f32 rect[4];
    f32 clip[4];
    f32 clipRad[4];
    f32 rad[4];
    f32 meta[4];
    Vec4 p0, p1, p2, p3;
};

}

D3D12_HEAP_PROPERTIES d12HeapProps(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = type;
    return hp;
}

D3D12_RESOURCE_DESC d12BufDesc(UINT64 size) {
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = 1;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.Format = DXGI_FORMAT_UNKNOWN;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return d;
}

D3D12_RESOURCE_BARRIER d12Barrier(ID3D12Resource* res, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = res;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = after;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    return b;
}

D3D12_GPU_DESCRIPTOR_HANDLE d12SrvGpu(const D12State& st, u32 idx) {
    D3D12_GPU_DESCRIPTOR_HANDLE h = st.srvHeap->GetGPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<UINT64>(idx) * st.srvStep;
    return h;
}

D3D12_CPU_DESCRIPTOR_HANDLE d12SrvCpu(const D12State& st, u32 idx) {
    D3D12_CPU_DESCRIPTOR_HANDLE h = st.srvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(idx) * st.srvStep;
    return h;
}

D3D12_CPU_DESCRIPTOR_HANDLE d12RtvCpu(const D12State& st, u32 idx) {
    D3D12_CPU_DESCRIPTOR_HANDLE h = st.rtvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(idx) * st.rtvStep;
    return h;
}

bool initD12Fx(D12State& st) {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 3;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[3] = {};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister = 0;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[1].Descriptor.ShaderRegister = 1;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[2].DescriptorTable.NumDescriptorRanges = 1;
    params[2].DescriptorTable.pDescriptorRanges = &range;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 3;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;

    ID3DBlob* sig = nullptr;
    ID3DBlob* err = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err))) {
        if (err) err->Release();
        return false;
    }
    bool ok = SUCCEEDED(st.dev->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&st.fxRoot)));
    sig->Release();
    if (!ok) return false;

    auto hpUp = d12HeapProps(D3D12_HEAP_TYPE_UPLOAD);
    auto bd = d12BufDesc(static_cast<UINT64>(kD12FxCbSlots) * kD12FxCbAlign * 2u);
    st.dev->CreateCommittedResource(&hpUp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&st.fxCb));
    auto bbd = d12BufDesc(256u);
    st.dev->CreateCommittedResource(&hpUp, D3D12_HEAP_FLAG_NONE, &bbd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&st.blurCb));

    ID3DBlob* vs = nullptr;
    ID3DBlob* ps = nullptr;
    HRESULT h1 = D3DCompile(kD12BlurSrc, std::strlen(kD12BlurSrc), nullptr, nullptr, nullptr, "vsFull", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &err);
    if (err) { err->Release(); err = nullptr; }
    HRESULT h2 = D3DCompile(kD12BlurSrc, std::strlen(kD12BlurSrc), nullptr, nullptr, nullptr, "psBlur", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps, &err);
    if (err) err->Release();
    if (SUCCEEDED(h1) && SUCCEEDED(h2) && vs && ps) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = st.fxRoot;
        pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.NumRenderTargets = 1;
        pd.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        pd.SampleDesc.Count = 1;
        pd.SampleMask = UINT_MAX;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        st.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&st.blurPso));
    }
    if (vs) vs->Release();
    if (ps) ps->Release();
    return true;
}

void releaseD12Fx(D12State& st) {
    for (auto& s : st.shaders) if (s.pso) s.pso->Release();
    st.shaders.clear();
    for (auto& t : st.textures) {
        if (t.up) t.up->Release();
        if (t.res) t.res->Release();
    }
    st.textures.clear();
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.blurTex);
    rel(st.sceneCopy);
    rel(st.blurCb);
    rel(st.fxCb);
    rel(st.blurPso);
    rel(st.fxRoot);
}

ShaderId createD12Shader(D12State& st, Str hlslPixelSrc, Str entry) {
    st.lastShaderError.clear();
    if (!st.dev || !st.fxRoot || hlslPixelSrc.empty()) return kNoShader;
    std::string full = rcore::buildFxProgram(hlslPixelSrc, rcore::FxTarget::Hlsl5);
    std::string ep = entry.empty() ? std::string("psMain") : std::string(entry);
    ID3DBlob* vs = nullptr;
    ID3DBlob* ps = nullptr;
    ID3DBlob* err = nullptr;
    HRESULT h1 = D3DCompile(kShaderBoxVSSrc, std::strlen(kShaderBoxVSSrc), nullptr, nullptr, nullptr, "vsShaderBox", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &err);
    if (err) { err->Release(); err = nullptr; }
    HRESULT h2 = D3DCompile(full.data(), full.size(), nullptr, nullptr, nullptr, ep.c_str(), "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps, &err);
    if (err) {
        st.lastShaderError.assign(static_cast<const char*>(err->GetBufferPointer()), err->GetBufferSize());
        err->Release();
    }
    if (FAILED(h1) || FAILED(h2) || !vs || !ps) {
        if (vs) vs->Release();
        if (ps) ps->Release();
        return kNoShader;
    }
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = st.fxRoot;
    pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    pd.SampleDesc.Count = 1;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    auto& rt = pd.BlendState.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D12_BLEND_ONE;
    rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    rt.BlendOp = D3D12_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D12_BLEND_ONE;
    rt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    ID3D12PipelineState* pso = nullptr;
    HRESULT hr = st.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&pso));
    vs->Release();
    ps->Release();
    if (FAILED(hr) || !pso) return kNoShader;
    st.shaders.push_back({ pso });
    return static_cast<ShaderId>(st.shaders.size());
}

void destroyD12Shader(D12State& st, ShaderId shader) {
    if (shader == kNoShader || shader > st.shaders.size()) return;
    if (st.shaders[shader - 1].pso) { st.shaders[shader - 1].pso->Release(); st.shaders[shader - 1].pso = nullptr; }
}

void runD12BackdropBlur(D12State& st, UINT bbIdx) {
    if (!st.dev || !st.blurPso || !st.blurCb || !st.back[bbIdx]) return;
    u32 bw = std::max(1u, st.w / 2u);
    u32 bh = std::max(1u, st.h / 2u);
    if (!st.sceneCopy || !st.blurTex || st.blurW != bw || st.blurH != bh) {
        if (st.sceneCopy) { st.sceneCopy->Release(); st.sceneCopy = nullptr; }
        if (st.blurTex) { st.blurTex->Release(); st.blurTex = nullptr; }
        st.blurW = bw;
        st.blurH = bh;
        auto hp = d12HeapProps(D3D12_HEAP_TYPE_DEFAULT);
        D3D12_RESOURCE_DESC td{};
        td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        td.Width = st.w; td.Height = st.h; td.DepthOrArraySize = 1; td.MipLevels = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.SampleDesc.Count = 1;
        st.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&st.sceneCopy));
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Texture2D.MipLevels = 1;
        if (st.sceneCopy) st.dev->CreateShaderResourceView(st.sceneCopy, &sd, d12SrvCpu(st, 1));
        td.Width = bw; td.Height = bh; td.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        st.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&st.blurTex));
        if (st.blurTex) {
            D3D12_RENDER_TARGET_VIEW_DESC rvd{};
            rvd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            rvd.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
            st.dev->CreateRenderTargetView(st.blurTex, &rvd, d12RtvCpu(st, 2));
            st.dev->CreateShaderResourceView(st.blurTex, &sd, d12SrvCpu(st, 2));
        }
    }
    if (!st.sceneCopy || !st.blurTex) return;

    auto b1 = d12Barrier(st.back[bbIdx], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
    st.cmd->ResourceBarrier(1, &b1);
    st.cmd->CopyResource(st.sceneCopy, st.back[bbIdx]);
    D3D12_RESOURCE_BARRIER bs[3] = {
        d12Barrier(st.back[bbIdx], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
        d12Barrier(st.sceneCopy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        d12Barrier(st.blurTex, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
    };
    st.cmd->ResourceBarrier(3, bs);

    void* ptr = nullptr;
    if (SUCCEEDED(st.blurCb->Map(0, nullptr, &ptr)) && ptr) {
        f32 bc[4] = { 1.0f / static_cast<f32>(st.w), 1.0f / static_cast<f32>(st.h), 2.5f, 0.0f };
        std::memcpy(ptr, bc, sizeof(bc));
        st.blurCb->Unmap(0, nullptr);
    }
    st.cmd->SetPipelineState(st.blurPso);
    st.cmd->SetGraphicsRootSignature(st.fxRoot);
    st.cmd->SetGraphicsRootConstantBufferView(0, st.blurCb->GetGPUVirtualAddress());
    st.cmd->SetGraphicsRootConstantBufferView(1, st.blurCb->GetGPUVirtualAddress());
    st.cmd->SetGraphicsRootDescriptorTable(2, d12SrvGpu(st, 1));
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = d12RtvCpu(st, 2);
    st.cmd->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    D3D12_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(bw), static_cast<f32>(bh), 0.0f, 1.0f };
    D3D12_RECT sc{ 0, 0, static_cast<LONG>(bw), static_cast<LONG>(bh) };
    st.cmd->RSSetViewports(1, &vp);
    st.cmd->RSSetScissorRects(1, &sc);
    st.cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.cmd->DrawInstanced(3, 1, 0, 0);

    D3D12_RESOURCE_BARRIER bBack[2] = {
        d12Barrier(st.blurTex, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        d12Barrier(st.sceneCopy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST),
    };
    st.cmd->ResourceBarrier(2, bBack);

    D3D12_CPU_DESCRIPTOR_HANDLE mainRtv = d12RtvCpu(st, bbIdx);
    st.cmd->OMSetRenderTargets(1, &mainRtv, FALSE, nullptr);
    D3D12_VIEWPORT mvp{ 0.0f, 0.0f, static_cast<f32>(st.w), static_cast<f32>(st.h), 0.0f, 1.0f };
    D3D12_RECT msc{ 0, 0, static_cast<LONG>(st.w), static_cast<LONG>(st.h) };
    st.cmd->RSSetViewports(1, &mvp);
    st.cmd->RSSetScissorRects(1, &msc);
    st.blurValid = true;
}

void drawD12Shader(D12State& st, const DrawList& list, const ShaderCall& call, UINT) {
    if (!st.fxCb || !st.fxRoot || call.shader == kNoShader || call.shader > st.shaders.size()) return;
    ID3D12PipelineState* pso = st.shaders[call.shader - 1].pso;
    if (!pso || st.fxCbOffset >= kD12FxCbSlots) return;

    u32 slot = st.fxCbOffset++;
    D3D12_RANGE rng{ 0, 0 };
    u8* ptr = nullptr;
    if (SUCCEEDED(st.fxCb->Map(0, &rng, reinterpret_cast<void**>(&ptr))) && ptr) {
        size_t baseOff = static_cast<size_t>(slot) * 512u;
        f32 fc[8] = { list.width, list.height, list.dpiScale, list.time, list.mouse.x, list.mouse.y, 0.0f, 0.0f };
        std::memcpy(ptr + baseOff, fc, sizeof(fc));
        struct ShaderCbOnly {
            f32 rect[4], clip[4], clipRad[4], rad[4], meta[4];
            Vec4 p0, p1, p2, p3;
        } sc{};
        sc.rect[0] = call.rect.x; sc.rect[1] = call.rect.y; sc.rect[2] = call.rect.w; sc.rect[3] = call.rect.h;
        sc.clip[0] = call.clip.x; sc.clip[1] = call.clip.y; sc.clip[2] = call.clip.w; sc.clip[3] = call.clip.h;
        sc.clipRad[0] = call.clipRad.x; sc.clipRad[1] = call.clipRad.y; sc.clipRad[2] = call.clipRad.z; sc.clipRad[3] = call.clipRad.w;
        sc.rad[0] = call.radius.x; sc.rad[1] = call.radius.y; sc.rad[2] = call.radius.z; sc.rad[3] = call.radius.w;
        sc.meta[0] = call.opacity; sc.meta[1] = call.emissive;
        sc.p0 = call.params.p0; sc.p1 = call.params.p1; sc.p2 = call.params.p2; sc.p3 = call.params.p3;
        std::memcpy(ptr + baseOff + 256u, &sc, sizeof(sc));
        st.fxCb->Unmap(0, nullptr);
    }

    D3D12_GPU_VIRTUAL_ADDRESS baseAddr = st.fxCb->GetGPUVirtualAddress() + static_cast<UINT64>(slot) * 512u;
    st.cmd->SetPipelineState(pso);
    st.cmd->SetGraphicsRootSignature(st.fxRoot);
    st.cmd->SetGraphicsRootConstantBufferView(0, baseAddr);
    st.cmd->SetGraphicsRootConstantBufferView(1, baseAddr + 256u);
    st.cmd->SetGraphicsRootDescriptorTable(2, d12SrvGpu(st, 1));
    st.cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.cmd->DrawInstanced(6, 1, 0, 0);
}

TextureId createD12TextureRgba(D12State& st, u32 width, u32 height, const u8* rgba) {
    if (!st.dev || !rgba || width == 0 || height == 0 || st.nextSrv >= kMaxD12Srvs) return kNoTexture;
    D12TexSlot ts{};
    ts.w = width; ts.h = height; ts.srvIdx = st.nextSrv++;
    auto hpDef = d12HeapProps(D3D12_HEAP_TYPE_DEFAULT);
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = width; td.Height = height; td.DepthOrArraySize = 1; td.MipLevels = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; td.SampleDesc.Count = 1;
    if (FAILED(st.dev->CreateCommittedResource(&hpDef, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&ts.res)))) return kNoTexture;
    UINT pitch = (width * 4u + 255u) & ~255u;
    auto hpUp = d12HeapProps(D3D12_HEAP_TYPE_UPLOAD);
    auto bd = d12BufDesc(static_cast<UINT64>(pitch) * height);
    if (FAILED(st.dev->CreateCommittedResource(&hpUp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&ts.up)))) {
        ts.res->Release(); return kNoTexture;
    }
    void* ptr = nullptr;
    if (SUCCEEDED(ts.up->Map(0, nullptr, &ptr)) && ptr) {
        for (u32 y = 0; y < height; ++y) std::memcpy(static_cast<u8*>(ptr) + static_cast<size_t>(y) * pitch, rgba + static_cast<size_t>(y) * width * 4u, width * 4u);
        ts.up->Unmap(0, nullptr);
    }
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    st.dev->CreateShaderResourceView(ts.res, &sd, d12SrvCpu(st, ts.srvIdx));
    st.textures.push_back(ts);
    return static_cast<TextureId>(st.textures.size());
}

bool updateD12TextureRgba(D12State& st, TextureId tex, u32 width, u32 height, const u8* rgba) {
    if (!st.dev || tex == kNoTexture || tex > st.textures.size() || !rgba || width == 0 || height == 0) return false;
    D12TexSlot& ts = st.textures[tex - 1];
    if (!ts.res || !ts.up || ts.w != width || ts.h != height) return false;
    UINT pitch = (width * 4u + 255u) & ~255u;
    void* ptr = nullptr;
    if (FAILED(ts.up->Map(0, nullptr, &ptr)) || !ptr) return false;
    for (u32 y = 0; y < height; ++y) {
        std::memcpy(static_cast<u8*>(ptr) + static_cast<size_t>(y) * pitch, rgba + static_cast<size_t>(y) * width * 4u, width * 4u);
    }
    ts.up->Unmap(0, nullptr);
    ts.uploaded = false;
    return true;
}

TextureId createD12TextureFloat(D12State& st, u32 width, u32 height, const f32* rgba) {
    if (!st.dev || !rgba || width == 0 || height == 0 || st.nextSrv >= kMaxD12Srvs) return kNoTexture;
    D12TexSlot ts{}; ts.w = width; ts.h = height; ts.srvIdx = st.nextSrv++; ts.isFloat = true;
    auto hpDef = d12HeapProps(D3D12_HEAP_TYPE_DEFAULT);
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = width; td.Height = height; td.DepthOrArraySize = 1; td.MipLevels = 1;
    td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; td.SampleDesc.Count = 1;
    if (FAILED(st.dev->CreateCommittedResource(&hpDef, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&ts.res)))) return kNoTexture;
    UINT rowBytes = width * 16u;
    UINT pitch = (rowBytes + 255u) & ~255u;
    auto hpUp = d12HeapProps(D3D12_HEAP_TYPE_UPLOAD);
    auto bd = d12BufDesc(static_cast<UINT64>(pitch) * height);
    if (FAILED(st.dev->CreateCommittedResource(&hpUp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&ts.up)))) {
        ts.res->Release(); return kNoTexture;
    }
    void* ptr = nullptr;
    if (SUCCEEDED(ts.up->Map(0, nullptr, &ptr)) && ptr) {
        for (u32 y = 0; y < height; ++y) std::memcpy(static_cast<u8*>(ptr) + static_cast<size_t>(y) * pitch, reinterpret_cast<const u8*>(rgba) + static_cast<size_t>(y) * rowBytes, rowBytes);
        ts.up->Unmap(0, nullptr);
    }
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    st.dev->CreateShaderResourceView(ts.res, &sd, d12SrvCpu(st, ts.srvIdx));
    st.textures.push_back(ts);
    return static_cast<TextureId>(st.textures.size());
}

bool updateD12TextureFloat(D12State& st, TextureId tex, u32 width, u32 height, const f32* rgba) {
    if (!st.dev || tex == kNoTexture || tex > st.textures.size() || !rgba || width == 0 || height == 0) return false;
    D12TexSlot& ts = st.textures[tex - 1];
    if (!ts.res || !ts.up || !ts.isFloat || ts.w != width || ts.h != height) return false;
    UINT rowBytes = width * 16u;
    UINT pitch = (rowBytes + 255u) & ~255u;
    void* ptr = nullptr;
    if (FAILED(ts.up->Map(0, nullptr, &ptr)) || !ptr) return false;
    for (u32 y = 0; y < height; ++y) std::memcpy(static_cast<u8*>(ptr) + static_cast<size_t>(y) * pitch, reinterpret_cast<const u8*>(rgba) + static_cast<size_t>(y) * rowBytes, rowBytes);
    ts.up->Unmap(0, nullptr);
    ts.uploaded = false;
    return true;
}

void destroyD12Texture(D12State& st, TextureId tex) {
    if (tex == kNoTexture || tex > st.textures.size()) return;
    auto& ts = st.textures[tex - 1];
    if (ts.up) { ts.up->Release(); ts.up = nullptr; }
    if (ts.res) { ts.res->Release(); ts.res = nullptr; }
    ts.w = ts.h = 0;
}

void uploadPendingD12Textures(D12State& st) {
    for (auto& ts : st.textures) {
        if (!ts.uploaded && ts.res && ts.up) {
            UINT rowBytes = ts.w * (ts.isFloat ? 16u : 4u);
            UINT pitch = (rowBytes + 255u) & ~255u;
            auto b1 = d12Barrier(ts.res, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            st.cmd->ResourceBarrier(1, &b1);
            D3D12_TEXTURE_COPY_LOCATION src{};
            src.pResource = ts.up; src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            src.PlacedFootprint.Footprint = { ts.isFloat ? DXGI_FORMAT_R32G32B32A32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, ts.w, ts.h, 1, pitch };
            D3D12_TEXTURE_COPY_LOCATION dst{};
            dst.pResource = ts.res; dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            st.cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
            auto b2 = d12Barrier(ts.res, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            st.cmd->ResourceBarrier(1, &b2);
            ts.uploaded = true;
        }
    }
}

}
