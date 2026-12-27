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

bool initDeviceAndSwap(D3D11State& st, HWND hwnd, u32 width, u32 height, bool transparent) {
    st.hwnd = hwnd;
    st.transparent = transparent;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels, 2,
        D3D11_SDK_VERSION,
        &st.device,
        &got,
        &st.ctx);
    if (FAILED(hr) || !st.device) {
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            levels, 2,
            D3D11_SDK_VERSION,
            &st.device,
            &got,
            &st.ctx);
        if (FAILED(hr) || !st.device) return false;
    }

    IDXGIDevice* dxgiDev = nullptr;
    hr = st.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDev));
    if (FAILED(hr) || !dxgiDev) return false;
    IDXGIAdapter* adapter = nullptr;
    dxgiDev->GetAdapter(&adapter);
    if (!adapter) {
        dxgiDev->Release();
        return false;
    }
    IDXGIFactory2* factory = nullptr;
    hr = adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&factory));
    adapter->Release();
    if (FAILED(hr) || !factory) {
        dxgiDev->Release();
        return false;
    }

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
        hr = factory->CreateSwapChainForHwnd(st.device, hwnd, &sd, nullptr, nullptr, &st.swap);
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
        if (FAILED(hr) || !st.swap) return false;
    }

    if (!createD3D11Targets(st, sd.Width, sd.Height)) {
        dxgiDev->Release();
        return false;
    }
    dxgiDev->Release();
    return initD3D11Pipelines(st);
}

void releaseAll(D3D11State& st) {
    releaseAllD3D11Shaders(st);
    releaseAllD3D11Textures(st);
    releaseD3D11Targets(st);
    releaseD3D11Pipelines(st);
    if (st.atlasSrv) { st.atlasSrv->Release(); st.atlasSrv = nullptr; }
    if (st.atlasTex) { st.atlasTex->Release(); st.atlasTex = nullptr; }
    if (st.dcompVisual) { st.dcompVisual->Release(); st.dcompVisual = nullptr; }
    if (st.dcompTarget) { st.dcompTarget->Release(); st.dcompTarget = nullptr; }
    if (st.dcompDev) { st.dcompDev->Release(); st.dcompDev = nullptr; }
    if (st.swap) { st.swap->Release(); st.swap = nullptr; }
    if (st.ctx) { st.ctx->Release(); st.ctx = nullptr; }
    if (st.device) { st.device->Release(); st.device = nullptr; }
}

class D3D11Renderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        return initDeviceAndSwap(m_st, static_cast<HWND>(nativeWindow), width, height, transparent);
    }
    void shutdown() override { releaseAll(m_st); }
    void resize(u32 width, u32 height) override {
        if (!m_st.swap || width == 0 || height == 0) return;
        if (width == m_st.width && height == m_st.height) return;
        m_st.ctx->OMSetRenderTargets(0, nullptr, nullptr);
        releaseD3D11Targets(m_st);
        HRESULT hr = m_st.swap->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
        if (SUCCEEDED(hr)) createD3D11Targets(m_st, width, height);
    }
    void render(const DrawList& list) override { renderD3D11Frame(m_st, list); }
    void present(bool vsync) override {
        if (m_st.swap) m_st.swap->Present(vsync ? 1 : 0, 0);
    }
    bool saveSnapshot(Str path) override { return saveD3D11Snapshot(m_st, path); }
    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        return createD3D11TextureRgba(m_st, width, height, rgba);
    }
    TextureId loadTexture(Str path) override { return loadD3D11Texture(m_st, path); }
    TextureId loadTextureFromMemory(Span<const u8> data) override { return loadD3D11TextureFromMemory(m_st, data); }
    Vec2 textureSize(TextureId tex) const override { return getD3D11TextureSize(m_st, tex); }
    void destroyTexture(TextureId tex) override { destroyD3D11Texture(m_st, tex); }
    ShaderId createShader(Str hlslPixelSrc, Str entry) override {
        return createD3D11Shader(m_st, hlslPixelSrc, entry);
    }
    void destroyShader(ShaderId shader) override { destroyD3D11Shader(m_st, shader); }
    Str lastShaderError() const override { return m_st.lastShaderError; }

private:
    D3D11State m_st{};
};

}

Renderer* createD3D11Renderer() {
    return new D3D11Renderer();
}

}
