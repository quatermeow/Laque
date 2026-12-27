#include "render/d3d11/internal.h"
#include "render/png.h"

namespace laque {

bool saveD3D11Snapshot(D3D11State& st, Str path) {
    if (!st.device || !st.ctx || !st.backBuf) return false;

    D3D11_TEXTURE2D_DESC td{};
    st.backBuf->GetDesc(&td);
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    td.MiscFlags = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &staging)) || !staging) return false;

    st.ctx->CopyResource(staging, st.backBuf);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(st.ctx->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        staging->Release();
        return false;
    }

    bool ok = writePngBgra(path, td.Width, td.Height, static_cast<const u8*>(mapped.pData), mapped.RowPitch);
    st.ctx->Unmap(staging, 0);
    staging->Release();
    return ok;
}

}
