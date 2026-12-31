#include "render/d3d11/internal.h"

namespace laque {

bool createD3D11Targets(D3D11State& st, u32 width, u32 height) {
    st.width = width > 1 ? width : 1;
    st.height = height > 1 ? height : 1;

    HRESULT hr = st.swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&st.backBuf));
    if (FAILED(hr) || !st.backBuf) return false;

    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    hr = st.device->CreateRenderTargetView(st.backBuf, &rtvDesc, &st.rtv);
    if (FAILED(hr) || !st.rtv) return false;
    return true;
}

void releaseD3D11Targets(D3D11State& st) {
    releaseD3D11Layers(st);
    releaseD3D11BlurTargets(st);
    releaseD3D11BloomTargets(st);
    if (st.rtv && !st.externalMode) { st.rtv->Release(); }
    st.rtv = nullptr;
    if (st.backBuf) { st.backBuf->Release(); st.backBuf = nullptr; }
}

namespace {

bool createSwapForWindow(D3D11State& st, IDXGIDevice* dxgiDev, HWND hwnd, u32 width, u32 height, bool transparent) {
    IDXGIAdapter* adapter = nullptr;
    dxgiDev->GetAdapter(&adapter);
    if (!adapter) return false;
    IDXGIFactory2* factory = nullptr;
    HRESULT hr = adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&factory));
    adapter->Release();
    if (FAILED(hr) || !factory) return false;

    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = width > 1 ? width : 1;
    sd.Height = height > 1 ? height : 1;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = transparent ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;

    if (transparent) {
        hr = factory->CreateSwapChainForComposition(st.device, &sd, nullptr, &st.swap);
        factory->Release();
        if (FAILED(hr) || !st.swap) return false;
        hr = DCompositionCreateDevice(dxgiDev, __uuidof(IDCompositionDevice), reinterpret_cast<void**>(&st.dcompDev));
        if (FAILED(hr) || !st.dcompDev) return false;
        hr = st.dcompDev->CreateTargetForHwnd(hwnd, TRUE, &st.dcompTarget);
        if (FAILED(hr) || !st.dcompTarget) return false;
        hr = st.dcompDev->CreateVisual(&st.dcompVisual);
        if (FAILED(hr) || !st.dcompVisual) return false;
        st.dcompVisual->SetContent(st.swap);
        st.dcompTarget->SetRoot(st.dcompVisual);
        st.dcompDev->Commit();
    } else {
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        hr = factory->CreateSwapChainForHwnd(st.device, hwnd, &sd, nullptr, nullptr, &st.swap);
        if (FAILED(hr) || !st.swap) {
            sd.Flags = 0;
            hr = factory->CreateSwapChainForHwnd(st.device, hwnd, &sd, nullptr, nullptr, &st.swap);
        }
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
        if (FAILED(hr) || !st.swap) return false;
        if (sd.Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
            IDXGISwapChain2* sc2 = nullptr;
            if (SUCCEEDED(st.swap->QueryInterface(__uuidof(IDXGISwapChain2), reinterpret_cast<void**>(&sc2))) && sc2) {
                sc2->SetMaximumFrameLatency(1);
                st.frameLatencyWait = sc2->GetFrameLatencyWaitableObject();
                sc2->Release();
            }
        }
    }

    return createD3D11Targets(st, sd.Width, sd.Height);
}

bool initDeviceAndSwap(D3D11State& st, HWND hwnd, u32 width, u32 height, bool transparent) {
    st.hwnd = hwnd;
    st.transparent = transparent;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels, 2, D3D11_SDK_VERSION, &st.device, &got, &st.ctx);
    if (FAILED(hr) || !st.device) {
        hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            levels, 2, D3D11_SDK_VERSION, &st.device, &got, &st.ctx);
        if (FAILED(hr) || !st.device) return false;
    }

    st.ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&st.ctx1));

    IDXGIDevice* dxgiDev = nullptr;
    hr = st.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDev));
    if (FAILED(hr) || !dxgiDev) return false;
    bool ok = createSwapForWindow(st, dxgiDev, hwnd, width, height, transparent);
    dxgiDev->Release();
    if (!ok) return false;
    return initD3D11Pipelines(st);
}

bool initChildSwap(D3D11State& child, D3D11State& owner, HWND hwnd, u32 width, u32 height, bool transparent) {
    child.isChild = true;
    child.sharedOwner = &owner;
    child.hwnd = hwnd;
    child.transparent = transparent;
    child.device = owner.device;
    child.ctx = owner.ctx;
    child.ctx1 = owner.ctx1;
    child.quadVS = owner.quadVS;
    child.quadSolidPS = owner.quadSolidPS;
    child.quadSolidNBPS = owner.quadSolidNBPS;
    child.quadShadowPS = owner.quadShadowPS;
    child.quadInsetPS = owner.quadInsetPS;
    child.quadImagePS = owner.quadImagePS;
    child.quadBackdropPS = owner.quadBackdropPS;
    child.glyphVS = owner.glyphVS;
    child.glyphPS = owner.glyphPS;
    child.triVS = owner.triVS;
    child.triPS = owner.triPS;
    child.triLayout = owner.triLayout;
    child.fullVS = owner.fullVS;
    child.shaderBoxVS = owner.shaderBoxVS;
    child.blurDownPS = owner.blurDownPS;
    child.blurUpPS = owner.blurUpPS;
    child.bloomThreshPS = owner.bloomThreshPS;
    child.bloomCompPS = owner.bloomCompPS;
    child.layerCompPS = owner.layerCompPS;
    child.blendPremul = owner.blendPremul;
    child.blendAdditive = owner.blendAdditive;
    child.blendScreen = owner.blendScreen;
    child.blendMultiply = owner.blendMultiply;
    child.blendReplace = owner.blendReplace;
    child.raster = owner.raster;
    child.depthOff = owner.depthOff;
    child.linearClamp = owner.linearClamp;
    child.frameCB = owner.frameCB;
    child.blurCB = owner.blurCB;
    child.bloomCB = owner.bloomCB;
    child.drawCB = owner.drawCB;
    child.drawRingCB = owner.drawRingCB;
    child.drawRingCap = owner.drawRingCap;
    child.shaderCB = owner.shaderCB;
    child.layerCB = owner.layerCB;

    IDXGIDevice* dxgiDev = nullptr;
    HRESULT hr = owner.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDev));
    if (FAILED(hr) || !dxgiDev) return false;
    bool ok = createSwapForWindow(child, dxgiDev, hwnd, width, height, transparent);
    dxgiDev->Release();
    return ok;
}

void releaseAll(D3D11State& st) {
    releaseD3D11Targets(st);
    if (st.frameLatencyWait) { CloseHandle(st.frameLatencyWait); st.frameLatencyWait = nullptr; }
    if (st.dcompVisual) { st.dcompVisual->Release(); st.dcompVisual = nullptr; }
    if (st.dcompTarget) { st.dcompTarget->Release(); st.dcompTarget = nullptr; }
    if (st.dcompDev) { st.dcompDev->Release(); st.dcompDev = nullptr; }
    if (st.swap) { st.swap->Release(); st.swap = nullptr; }
    if (st.isChild) {
        st.sharedOwner = nullptr;
        st.device = nullptr;
        st.ctx = nullptr;
        st.ctx1 = nullptr;
        return;
    }
    releaseAllD3D11Shaders(st);
    releaseAllD3D11Textures(st);
    releaseD3D11Pipelines(st);
    if (st.atlasSrv) { st.atlasSrv->Release(); st.atlasSrv = nullptr; }
    if (st.atlasTex) { st.atlasTex->Release(); st.atlasTex = nullptr; }
    if (st.ctx1) { st.ctx1->Release(); st.ctx1 = nullptr; }
    if (st.ctx) { st.ctx->Release(); st.ctx = nullptr; }
    if (st.device) { st.device->Release(); st.device = nullptr; }
}

class D3D11Renderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        return initDeviceAndSwap(m_st, static_cast<HWND>(nativeWindow), width, height, transparent);
    }
    Renderer* createChild(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        if (!m_st.device || m_st.isChild) return nullptr;
        auto* child = new D3D11Renderer();
        if (!initChildSwap(child->m_st, m_st, static_cast<HWND>(nativeWindow), width, height, transparent)) {
            child->shutdown();
            delete child;
            return nullptr;
        }
        return child;
    }
    void shutdown() override { releaseAll(m_st); }
    void resize(u32 width, u32 height) override {
        if (!m_st.swap || width == 0 || height == 0) return;
        if (width == m_st.width && height == m_st.height) return;
        m_st.ctx->OMSetRenderTargets(0, nullptr, nullptr);
        releaseD3D11Targets(m_st);
        UINT flags = m_st.frameLatencyWait ? DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT : 0u;
        HRESULT hr = m_st.swap->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, flags);
        if (SUCCEEDED(hr)) createD3D11Targets(m_st, width, height);
    }
    void render(const DrawList& list) override {
        if (m_st.frameLatencyWait && m_st.latencySignaled) {
            WaitForSingleObjectEx(m_st.frameLatencyWait, 100, TRUE);
            m_st.latencySignaled = false;
        }
        renderD3D11Frame(m_st, list);
    }
    void present(bool vsync) override {
        if (m_st.swap) {
            m_st.swap->Present(vsync ? 1 : 0, 0);
            m_st.latencySignaled = true;
        }
    }
    bool saveSnapshot(Str path) override { return saveD3D11Snapshot(m_st, path); }
    D3D11State& resState() { return m_st.isChild && m_st.sharedOwner ? *m_st.sharedOwner : m_st; }
    const D3D11State& resState() const { return m_st.isChild && m_st.sharedOwner ? *m_st.sharedOwner : m_st; }
    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        return createD3D11TextureRgba(resState(), width, height, rgba);
    }
    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba) override {
        return updateD3D11TextureRgba(resState(), tex, width, height, rgba);
    }
    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba) override {
        return createD3D11TextureFloat(resState(), width, height, rgba);
    }
    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba) override {
        return updateD3D11TextureFloat(resState(), tex, width, height, rgba);
    }
    TextureId loadTexture(Str path) override { return loadD3D11Texture(resState(), path); }
    TextureId loadTextureFromMemory(Span<const u8> data) override { return loadD3D11TextureFromMemory(resState(), data); }
    Vec2 textureSize(TextureId tex) const override { return getD3D11TextureSize(resState(), tex); }
    void destroyTexture(TextureId tex) override { destroyD3D11Texture(resState(), tex); }
    ShaderId createShader(Str hlslPixelSrc, Str entry) override {
        return createD3D11Shader(resState(), hlslPixelSrc, entry);
    }
    ShaderId createShaderGlsl(Str glslFragSrc) override {
        return createD3D11Shader(resState(), glslFragSrc, "psMain");
    }
    void destroyShader(ShaderId shader) override { destroyD3D11Shader(resState(), shader); }
    Str lastShaderError() const override { return resState().lastShaderError; }

private:
    D3D11State m_st{};
};

}

Renderer* createD3D11Renderer() {
    return new D3D11Renderer();
}

}
