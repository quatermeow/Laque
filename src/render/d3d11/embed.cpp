#include "render/d3d11/internal.h"
#include <embed.h>

namespace laque {

namespace {

class D3D11ExternalRenderer final : public Renderer {
public:
    D3D11ExternalRenderer(ID3D11Device* dev, ID3D11DeviceContext* ctx) {
        if (!dev || !ctx) return;
        m_st.device = dev;
        m_st.ctx = ctx;
        m_st.device->AddRef();
        m_st.ctx->AddRef();
        m_st.externalMode = true;
        initD3D11Pipelines(m_st);
    }

    bool init(void*, u32 width, u32 height, bool) override {
        m_st.width = width > 1 ? width : 1;
        m_st.height = height > 1 ? height : 1;
        return m_st.device && m_st.ctx && m_st.quadVS != nullptr;
    }

    void shutdown() override {
        releaseAllD3D11Shaders(m_st);
        releaseAllD3D11Textures(m_st);
        releaseD3D11Layers(m_st);
        releaseD3D11BlurTargets(m_st);
        releaseD3D11BloomTargets(m_st);
        releaseD3D11Pipelines(m_st);
        if (m_st.atlasSrv) { m_st.atlasSrv->Release(); m_st.atlasSrv = nullptr; }
        if (m_st.atlasTex) { m_st.atlasTex->Release(); m_st.atlasTex = nullptr; }
        m_st.rtv = nullptr;
        if (m_st.ctx) { m_st.ctx->Release(); m_st.ctx = nullptr; }
        if (m_st.device) { m_st.device->Release(); m_st.device = nullptr; }
    }

    void resize(u32 width, u32 height) override {
        if (width == 0 || height == 0) return;
        if (width == m_st.width && height == m_st.height) return;
        releaseD3D11Layers(m_st);
        releaseD3D11BlurTargets(m_st);
        releaseD3D11BloomTargets(m_st);
        m_st.width = width;
        m_st.height = height;
    }

    bool setExternalTarget(void* targetView, u32 width, u32 height) override {
        if (width > 0 && height > 0 && (width != m_st.width || height != m_st.height)) {
            resize(width, height);
        }
        m_st.rtv = static_cast<ID3D11RenderTargetView*>(targetView);
        return m_st.rtv != nullptr;
    }

    void render(const DrawList& list) override {
        if (!m_st.ctx || !m_st.rtv) return;
        ID3D11RenderTargetView* prevRtv = nullptr;
        ID3D11DepthStencilView* prevDsv = nullptr;
        m_st.ctx->OMGetRenderTargets(1, &prevRtv, &prevDsv);
        ID3D11BlendState* prevBlend = nullptr;
        FLOAT prevBf[4] = {};
        UINT prevMask = 0;
        m_st.ctx->OMGetBlendState(&prevBlend, prevBf, &prevMask);
        ID3D11RasterizerState* prevRas = nullptr;
        m_st.ctx->RSGetState(&prevRas);
        ID3D11DepthStencilState* prevDss = nullptr;
        UINT prevRef = 0;
        m_st.ctx->OMGetDepthStencilState(&prevDss, &prevRef);
        D3D11_PRIMITIVE_TOPOLOGY prevTopo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        m_st.ctx->IAGetPrimitiveTopology(&prevTopo);
        UINT numVp = 1;
        D3D11_VIEWPORT prevVp{};
        m_st.ctx->RSGetViewports(&numVp, &prevVp);

        renderD3D11Frame(m_st, list);

        m_st.ctx->OMSetRenderTargets(1, &prevRtv, prevDsv);
        m_st.ctx->OMSetBlendState(prevBlend, prevBf, prevMask);
        m_st.ctx->RSSetState(prevRas);
        m_st.ctx->OMSetDepthStencilState(prevDss, prevRef);
        m_st.ctx->IASetPrimitiveTopology(prevTopo);
        if (numVp > 0) m_st.ctx->RSSetViewports(numVp, &prevVp);
        if (prevRtv) prevRtv->Release();
        if (prevDsv) prevDsv->Release();
        if (prevBlend) prevBlend->Release();
        if (prevRas) prevRas->Release();
        if (prevDss) prevDss->Release();
    }

    void present(bool) override {}
    bool saveSnapshot(Str path) override { return saveD3D11Snapshot(m_st, path); }
    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        return createD3D11TextureRgba(m_st, width, height, rgba);
    }
    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba) override {
        return createD3D11TextureFloat(m_st, width, height, rgba);
    }
    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba) override {
        return updateD3D11TextureFloat(m_st, tex, width, height, rgba);
    }
    TextureId loadTexture(Str path) override { return loadD3D11Texture(m_st, path); }
    TextureId loadTextureFromMemory(Span<const u8> data) override { return loadD3D11TextureFromMemory(m_st, data); }
    Vec2 textureSize(TextureId tex) const override { return getD3D11TextureSize(m_st, tex); }
    void destroyTexture(TextureId tex) override { destroyD3D11Texture(m_st, tex); }
    ShaderId createShader(Str hlslPixelSrc, Str entry) override {
        return createD3D11Shader(m_st, hlslPixelSrc, entry);
    }
    ShaderId createShaderGlsl(Str glslFragSrc) override {
        return createD3D11Shader(m_st, glslFragSrc, "psMain");
    }
    void destroyShader(ShaderId shader) override { destroyD3D11Shader(m_st, shader); }
    Str lastShaderError() const override { return m_st.lastShaderError; }

private:
    D3D11State m_st{};
};

}

Renderer* createD3D11ExternalRenderer(void* device, void* deviceContext) {
    return new D3D11ExternalRenderer(
        static_cast<ID3D11Device*>(device),
        static_cast<ID3D11DeviceContext*>(deviceContext));
}

}
