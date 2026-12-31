#include "render/d3d12/internal.h"
#include "render/d3d12/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace laque {

namespace {

using d3d12api::D12State;
using d3d12api::D12Vert;
using d3d12api::d12Barrier;
using d3d12api::d12BufDesc;
using d3d12api::d12HeapProps;
using d3d12api::d12RtvCpu;
using d3d12api::d12SrvCpu;
using d3d12api::d12SrvGpu;

class D3D12Renderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        (void)transparent;
        m_st.hwnd = static_cast<HWND>(nativeWindow);
        m_st.w = width > 1 ? width : 1;
        m_st.h = height > 1 ? height : 1;

        IDXGIFactory4* factory = nullptr;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || !factory) return false;

        HRESULT hr = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_st.dev));
        if (FAILED(hr) || !m_st.dev) {
            IDXGIAdapter* warp = nullptr;
            if (SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp))) && warp) {
                hr = D3D12CreateDevice(warp, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_st.dev));
                warp->Release();
            }
        }
        if (FAILED(hr) || !m_st.dev) { factory->Release(); return false; }

        D3D12_COMMAND_QUEUE_DESC qd{};
        qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(m_st.dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&m_st.queue)))) { factory->Release(); return false; }

        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width = m_st.w; sd.Height = m_st.h; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = 2; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        IDXGISwapChain1* sc1 = nullptr;
        hr = factory->CreateSwapChainForHwnd(m_st.queue, m_st.hwnd, &sd, nullptr, nullptr, &sc1);
        factory->Release();
        if (FAILED(hr) || !sc1) return false;
        sc1->QueryInterface(IID_PPV_ARGS(&m_st.swap));
        sc1->Release();
        if (!m_st.swap) return false;

        D3D12_DESCRIPTOR_HEAP_DESC rhd{};
        rhd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rhd.NumDescriptors = 4;
        if (FAILED(m_st.dev->CreateDescriptorHeap(&rhd, IID_PPV_ARGS(&m_st.rtvHeap)))) return false;
        m_st.rtvStep = m_st.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_DESCRIPTOR_HEAP_DESC shd{};
        shd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        shd.NumDescriptors = d3d12api::kMaxD12Srvs;
        shd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (FAILED(m_st.dev->CreateDescriptorHeap(&shd, IID_PPV_ARGS(&m_st.srvHeap)))) return false;
        m_st.srvStep = m_st.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        createTargets();
        if (FAILED(m_st.dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_st.alloc[0])))) return false;
        if (FAILED(m_st.dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_st.alloc[1])))) return false;
        if (FAILED(m_st.dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_st.alloc[0], nullptr, IID_PPV_ARGS(&m_st.cmd)))) return false;
        m_st.cmd->Close();
        if (FAILED(m_st.dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_st.fence)))) return false;
        m_st.fenceEv = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (!m_st.fenceEv) return false;

        return createPipeline() && d3d12api::initD12Fx(m_st);
    }

    void shutdown() override {
        waitGpu();
        d3d12api::releaseD12Fx(m_st);
        auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
        rel(m_st.vb[0]); rel(m_st.vb[1]); rel(m_st.atlasUp); rel(m_st.atlas);
        rel(m_st.pso); rel(m_st.root);
        if (m_st.fenceEv) { CloseHandle(m_st.fenceEv); m_st.fenceEv = nullptr; }
        rel(m_st.fence); rel(m_st.cmd); rel(m_st.alloc[0]); rel(m_st.alloc[1]);
        rel(m_st.back[0]); rel(m_st.back[1]);
        rel(m_st.srvHeap); rel(m_st.rtvHeap); rel(m_st.swap);
        rel(m_st.queue); rel(m_st.dev);
    }

    void resize(u32 width, u32 height) override {
        if (!m_st.swap || width == 0 || height == 0 || (width == m_st.w && height == m_st.h)) return;
        waitGpu();
        if (m_st.back[0]) { m_st.back[0]->Release(); m_st.back[0] = nullptr; }
        if (m_st.back[1]) { m_st.back[1]->Release(); m_st.back[1] = nullptr; }
        m_st.w = width; m_st.h = height;
        m_st.swap->ResizeBuffers(2, m_st.w, m_st.h, DXGI_FORMAT_B8G8R8A8_UNORM, 0);
        createTargets();
    }

    void render(const DrawList& list) override {
        if (!m_st.dev || !m_st.cmd || !m_st.swap) return;
        UINT bbIdx = m_st.swap->GetCurrentBackBufferIndex();
        m_st.frameSlot = bbIdx & 1u;
        waitFence(m_st.frameFence[m_st.frameSlot]);
        m_st.alloc[m_st.frameSlot]->Reset();
        m_st.cmd->Reset(m_st.alloc[m_st.frameSlot], m_st.pso);
        m_st.fxCbOffset = 0;
        m_st.blurValid = false;

        ensureAtlas(list);
        d3d12api::uploadPendingD12Textures(m_st);
        d3d12api::buildVerts(list, m_verts);
        uploadVerts();

        m_st.lastIdx = bbIdx;
        auto bToRt = d12Barrier(m_st.back[bbIdx], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
        m_st.cmd->ResourceBarrier(1, &bToRt);

        auto bindMain = [&]() {
            D3D12_CPU_DESCRIPTOR_HANDLE rtv = d12RtvCpu(m_st, bbIdx);
            m_st.cmd->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            D3D12_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(m_st.w), static_cast<f32>(m_st.h), 0.0f, 1.0f };
            D3D12_RECT sc{ 0, 0, static_cast<LONG>(m_st.w), static_cast<LONG>(m_st.h) };
            m_st.cmd->RSSetViewports(1, &vp);
            m_st.cmd->RSSetScissorRects(1, &sc);
            ID3D12DescriptorHeap* heaps[] = { m_st.srvHeap };
            m_st.cmd->SetDescriptorHeaps(1, heaps);
            m_st.cmd->SetPipelineState(m_st.pso);
            m_st.cmd->SetGraphicsRootSignature(m_st.root);
            f32 fc[4] = { list.width, list.height, list.dpiScale, 0.0f };
            m_st.cmd->SetGraphicsRoot32BitConstants(0, 4, fc, 0);
            m_st.cmd->SetGraphicsRootDescriptorTable(1, d12SrvGpu(m_st, 0));
        };

        auto lin = [](f32 c) {
            c = clampf(c, 0.0f, 1.0f);
            return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        f32 clr[4] = { lin(list.clearColor.r), lin(list.clearColor.g), lin(list.clearColor.b), 1.0f };
        m_st.cmd->ClearRenderTargetView(d12RtvCpu(m_st, bbIdx), clr, 0, nullptr);
        bindMain();

        D3D12_VERTEX_BUFFER_VIEW vbv{};
        ID3D12Resource* curVb = m_st.vb[m_st.frameSlot];
        if (!m_verts.empty() && curVb) {
            vbv.BufferLocation = curVb->GetGPUVirtualAddress();
            vbv.SizeInBytes = static_cast<UINT>(m_verts.size() * sizeof(D12Vert));
            vbv.StrideInBytes = sizeof(D12Vert);
            m_st.cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_st.cmd->IASetVertexBuffers(0, 1, &vbv);
        }

        u32 vCursor = 0;
        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads) {
                u32 vc = cmd.count * 6u;
                if (curVb && vc > 0) m_st.cmd->DrawInstanced(vc, 1, vCursor, 0);
                vCursor += vc;
            } else if (cmd.kind == CmdKind::Glyphs) {
                u32 vc = cmd.count * 6u;
                if (curVb && vc > 0) m_st.cmd->DrawInstanced(vc, 1, vCursor, 0);
                vCursor += vc;
            } else if (cmd.kind == CmdKind::Tris) {
                if (curVb && cmd.count > 0) m_st.cmd->DrawInstanced(cmd.count, 1, vCursor, 0);
                vCursor += cmd.count;
            } else if (cmd.kind == CmdKind::Blur) {
                d3d12api::runD12BackdropBlur(m_st, bbIdx);
                bindMain();
                if (curVb) {
                    m_st.cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                    m_st.cmd->IASetVertexBuffers(0, 1, &vbv);
                }
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                d3d12api::drawD12Shader(m_st, list, list.shaderCalls[cmd.offset], bbIdx);
                bindMain();
                if (curVb) {
                    m_st.cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                    m_st.cmd->IASetVertexBuffers(0, 1, &vbv);
                }
            }
        }

        auto bToPr = d12Barrier(m_st.back[bbIdx], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
        m_st.cmd->ResourceBarrier(1, &bToPr);
        m_st.cmd->Close();
        ID3D12CommandList* lists[] = { m_st.cmd };
        m_st.queue->ExecuteCommandLists(1, lists);
        signalGpu();
        m_st.frameFence[m_st.frameSlot] = m_st.fenceVal;
    }

    void present(bool vsync) override {
        if (m_st.swap) m_st.swap->Present(vsync ? 1 : 0, 0);
    }

    bool saveSnapshot(Str path) override {
        if (!m_st.dev || !m_st.back[m_st.lastIdx]) return false;
        waitGpu();
        UINT rowPitch = (m_st.w * 4u + 255u) & ~255u;
        UINT64 total = static_cast<UINT64>(rowPitch) * m_st.h;
        ID3D12Resource* rb = nullptr;
        auto hp = d12HeapProps(D3D12_HEAP_TYPE_READBACK);
        auto bd = d12BufDesc(total);
        if (FAILED(m_st.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb))) || !rb) return false;
        m_st.alloc[0]->Reset();
        m_st.cmd->Reset(m_st.alloc[0], nullptr);
        auto b1 = d12Barrier(m_st.back[m_st.lastIdx], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_st.cmd->ResourceBarrier(1, &b1);
        D3D12_TEXTURE_COPY_LOCATION src{ m_st.back[m_st.lastIdx], D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        D3D12_TEXTURE_COPY_LOCATION dst{ rb, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
        dst.PlacedFootprint.Footprint = { DXGI_FORMAT_B8G8R8A8_UNORM, m_st.w, m_st.h, 1, rowPitch };
        m_st.cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        auto b2 = d12Barrier(m_st.back[m_st.lastIdx], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
        m_st.cmd->ResourceBarrier(1, &b2);
        m_st.cmd->Close();
        ID3D12CommandList* lists[] = { m_st.cmd };
        m_st.queue->ExecuteCommandLists(1, lists);
        signalGpu(); waitGpu();
        void* ptr = nullptr;
        bool ok = false;
        if (SUCCEEDED(rb->Map(0, nullptr, &ptr)) && ptr) {
            ok = writePngBgra(path, m_st.w, m_st.h, static_cast<const u8*>(ptr), rowPitch);
            rb->Unmap(0, nullptr);
        }
        rb->Release();
        return ok;
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override { return d3d12api::createD12TextureRgba(m_st, width, height, rgba); }
    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba) override { return d3d12api::updateD12TextureRgba(m_st, tex, width, height, rgba); }
    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba) override { return d3d12api::createD12TextureFloat(m_st, width, height, rgba); }
    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba) override { return d3d12api::updateD12TextureFloat(m_st, tex, width, height, rgba); }
    TextureId loadTexture(Str path) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgba(path, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    TextureId loadTextureFromMemory(Span<const u8> data) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgbaFromMemory(data, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_st.textures.size()) return {};
        return { static_cast<f32>(m_st.textures[tex - 1].w), static_cast<f32>(m_st.textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override { d3d12api::destroyD12Texture(m_st, tex); }
    ShaderId createShader(Str hlslPixelSrc, Str entry) override { return d3d12api::createD12Shader(m_st, hlslPixelSrc, entry); }
    ShaderId createShaderGlsl(Str glslFragSrc) override { return d3d12api::createD12Shader(m_st, glslFragSrc, "psMain"); }
    void destroyShader(ShaderId shader) override { d3d12api::destroyD12Shader(m_st, shader); }
    Str lastShaderError() const override { return m_st.lastShaderError; }

private:
    void createTargets() {
        D3D12_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        rd.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        for (UINT i = 0; i < 2; ++i) {
            m_st.swap->GetBuffer(i, IID_PPV_ARGS(&m_st.back[i]));
            m_st.dev->CreateRenderTargetView(m_st.back[i], &rd, d12RtvCpu(m_st, i));
        }
    }

    bool createPipeline() {
        D3D12_DESCRIPTOR_RANGE range{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND };
        D3D12_ROOT_PARAMETER params[2] = {};
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[0].Constants = { 0, 0, 4 };
        params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[1].DescriptorTable = { 1, &range };
        params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC samp{};
        samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        samp.AddressU = samp.AddressV = samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC rsd{ 2, params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
        ID3DBlob* sig = nullptr; ID3DBlob* err = nullptr;
        if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err))) { if (err) err->Release(); return false; }
        bool ok = SUCCEEDED(m_st.dev->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&m_st.root)));
        sig->Release();
        if (!ok) return false;

        ID3DBlob* vs = nullptr; ID3DBlob* ps = nullptr;
        HRESULT h1 = D3DCompile(d3d12api::kShaderSrc, std::strlen(d3d12api::kShaderSrc), nullptr, nullptr, nullptr, "vsMain", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &err);
        if (err) { err->Release(); err = nullptr; }
        HRESULT h2 = D3DCompile(d3d12api::kShaderSrc, std::strlen(d3d12api::kShaderSrc), nullptr, nullptr, nullptr, "psMain", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps, &err);
        if (err) err->Release();
        if (FAILED(h1) || FAILED(h2) || !vs || !ps) { if (vs) vs->Release(); if (ps) ps->Release(); return false; }

        D3D12_INPUT_ELEMENT_DESC layout[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(D12Vert, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, r0), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, r1), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, br), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, rx), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, radTL), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, bdrT), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, cx), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 4, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, crTL), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 5, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(D12Vert, mode), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = m_st.root;
        pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.InputLayout = { layout, 10 };
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.NumRenderTargets = 1;
        pd.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        pd.SampleDesc.Count = 1;
        pd.SampleMask = UINT_MAX;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        auto& rt = pd.BlendState.RenderTarget[0];
        rt.BlendEnable = TRUE; rt.SrcBlend = D3D12_BLEND_ONE; rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D12_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D12_BLEND_ONE; rt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        HRESULT hr = m_st.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&m_st.pso));
        vs->Release(); ps->Release();
        return SUCCEEDED(hr) && m_st.pso;
    }

    void ensureAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        bool needNew = !m_st.atlas || m_st.atlasW != list.atlasW || m_st.atlasH != list.atlasH;
        if (needNew) {
            if (m_st.atlasUp) { m_st.atlasUp->Release(); m_st.atlasUp = nullptr; }
            if (m_st.atlas) { m_st.atlas->Release(); m_st.atlas = nullptr; }
            m_st.atlasW = list.atlasW; m_st.atlasH = list.atlasH;
            auto hpDef = d12HeapProps(D3D12_HEAP_TYPE_DEFAULT);
            D3D12_RESOURCE_DESC td{}; td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            td.Width = m_st.atlasW; td.Height = m_st.atlasH; td.DepthOrArraySize = 1; td.MipLevels = 1;
            td.Format = DXGI_FORMAT_R8_UNORM; td.SampleDesc.Count = 1;
            m_st.dev->CreateCommittedResource(&hpDef, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&m_st.atlas));
            D3D12_SHADER_RESOURCE_VIEW_DESC sd{}; sd.Format = DXGI_FORMAT_R8_UNORM; sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; sd.Texture2D.MipLevels = 1;
            m_st.dev->CreateShaderResourceView(m_st.atlas, &sd, d12SrvCpu(m_st, 0));
            UINT pitch = (m_st.atlasW + 255u) & ~255u;
            auto hpUp = d12HeapProps(D3D12_HEAP_TYPE_UPLOAD);
            auto bd = d12BufDesc(static_cast<UINT64>(pitch) * m_st.atlasH);
            m_st.dev->CreateCommittedResource(&hpUp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&m_st.atlasUp));
        }
        if ((needNew || list.atlasDirty || list.atlasReset) && m_st.atlas && m_st.atlasUp) {
            UINT pitch = (m_st.atlasW + 255u) & ~255u;
            u32 y0 = (!needNew && !list.atlasReset && list.atlasDirtyY1 > list.atlasDirtyY0 && list.atlasDirtyY1 <= m_st.atlasH) ? list.atlasDirtyY0 : 0u;
            u32 y1 = (!needNew && !list.atlasReset && list.atlasDirtyY1 > list.atlasDirtyY0 && list.atlasDirtyY1 <= m_st.atlasH) ? list.atlasDirtyY1 : m_st.atlasH;
            void* ptr = nullptr;
            if (SUCCEEDED(m_st.atlasUp->Map(0, nullptr, &ptr)) && ptr) {
                for (u32 y = y0; y < y1; ++y) {
                    std::memcpy(static_cast<u8*>(ptr) + static_cast<size_t>(y) * pitch, list.atlasData + static_cast<size_t>(y) * m_st.atlasW, m_st.atlasW);
                }
                m_st.atlasUp->Unmap(0, nullptr);
                auto b1 = d12Barrier(m_st.atlas, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
                m_st.cmd->ResourceBarrier(1, &b1);
                D3D12_TEXTURE_COPY_LOCATION src{ m_st.atlasUp, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                src.PlacedFootprint.Footprint = { DXGI_FORMAT_R8_UNORM, m_st.atlasW, m_st.atlasH, 1, pitch };
                D3D12_TEXTURE_COPY_LOCATION dst{ m_st.atlas, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                D3D12_BOX box{ 0, y0, 0, m_st.atlasW, y1, 1 };
                m_st.cmd->CopyTextureRegion(&dst, 0, y0, 0, &src, needNew ? nullptr : &box);
                auto b2 = d12Barrier(m_st.atlas, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                m_st.cmd->ResourceBarrier(1, &b2);
            }
        }
    }

    void uploadVerts() {
        if (m_verts.empty()) return;
        UINT64 need = static_cast<UINT64>(m_verts.size()) * sizeof(D12Vert);
        ID3D12Resource*& vb = m_st.vb[m_st.frameSlot];
        UINT64& vbBytes = m_st.vbBytes[m_st.frameSlot];
        if (need > vbBytes || !vb) {
            if (vb) vb->Release();
            vbBytes = std::max(need * 2u, static_cast<UINT64>(262144u));
            auto hp = d12HeapProps(D3D12_HEAP_TYPE_UPLOAD);
            auto bd = d12BufDesc(vbBytes);
            m_st.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&vb));
        }
        if (vb) {
            void* ptr = nullptr;
            if (SUCCEEDED(vb->Map(0, nullptr, &ptr)) && ptr) { std::memcpy(ptr, m_verts.data(), static_cast<size_t>(need)); vb->Unmap(0, nullptr); }
        }
    }

    void signalGpu() { ++m_st.fenceVal; m_st.queue->Signal(m_st.fence, m_st.fenceVal); }
    void waitFence(UINT64 target) {
        if (target > 0 && m_st.fence && m_st.fence->GetCompletedValue() < target) {
            m_st.fence->SetEventOnCompletion(target, m_st.fenceEv);
            WaitForSingleObject(m_st.fenceEv, INFINITE);
        }
    }
    void waitGpu() { waitFence(m_st.fenceVal); }

    D12State m_st{};
    std::vector<D12Vert> m_verts;
};

}

Renderer* createD3D12Renderer() { return new D3D12Renderer(); }

}
