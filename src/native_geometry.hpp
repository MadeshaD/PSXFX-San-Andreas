#include "native_shader.hpp"
struct NativeVariant {
    IDirect3DVertexShader9* source;
    IDirect3DVertexShader9* adapted;
    unsigned w, h, snap;
    bool view, positionOnly;
    unsigned last = 0;
};
static std::vector<NativeVariant> nativeVariants;
static void ClearNative() {
    for (auto& e : nativeVariants) {
        Release(e.source);
        Release(e.adapted);
    }
    nativeVariants.clear();
}
static IDirect3DVertexShader9* AdaptNative(IDirect3DDevice9* d, IDirect3DVertexShader9* source, unsigned w,
                                           unsigned h, unsigned snapQ, bool view, bool& positionOnly) {
    positionOnly = false;
    // With the view grid and with snapping disabled the code does not embed viewport size.
    if (view || !snapQ)
        w = h = 1;
    for (auto& e : nativeVariants)
        if (e.source == source && e.w == w && e.h == h && e.snap == snapQ && e.view == view) {
            e.last = frame;
            positionOnly = e.positionOnly;
            return e.adapted;
        }
    if (nativeVariants.size() >= 128) {
        auto oldest = nativeVariants.begin();
        for (auto it = nativeVariants.begin(); it != nativeVariants.end(); ++it)
            if (frame - it->last > frame - oldest->last)
                oldest = it;
        if (oldest->last == frame)
            return nullptr;
        Release(oldest->adapted);
        Release(oldest->source);
        *oldest = nativeVariants.back();
        nativeVariants.pop_back();
    }
    UINT size = 0;
    if (FAILED(source->GetFunction(nullptr, &size)) || size < 8 || size > 65536 || size % 4)
        return nullptr;
    std::vector<uint32_t> code(size / 4);
    if (FAILED(source->GetFunction(code.data(), &size)))
        return nullptr;
    auto converted = native_shader::Convert(code, w, h, snapQ, view);
    IDirect3DVertexShader9* adapted = nullptr;
    if (!converted.code.empty()) {
        HRESULT hr = d->CreateVertexShader(reinterpret_cast<const DWORD*>(converted.code.data()), &adapted);
        if (FAILED(hr)) {
            adapted = NativeReassemble(d, converted.code);
            D3DCAPS9 caps{};
            if (!adapted && nativeSnapFallback && snapQ && SUCCEEDED(d->GetDeviceCaps(&caps)) &&
                caps.VS20Caps.NumTemps >= 29 && caps.VS20Caps.DynamicFlowControlDepth >= 1) {
                auto fallback = native_shader::PositionOnly(code, w, h, snapQ, view);
                if (!fallback.code.empty()) {
                    hr =
                        d->CreateVertexShader(reinterpret_cast<const DWORD*>(fallback.code.data()), &adapted);
                    if (SUCCEEDED(hr))
                        positionOnly = true;
                }
            }
        }
    }
    source->AddRef();
    nativeVariants.push_back({source, adapted, w, h, snapQ, view, positionOnly, frame});
    return adapted;
}
struct NativeGeometryState {
    IDirect3DDevice9* d;
    IDirect3DVertexShader9* original = nullptr;
    float ps[5][4]{};
    DWORD fog = 0;
    float oldGrid[2][4]{};
    bool changed = false, positionOnly = false, gridSet = false;
    NativeGeometryState(IDirect3DDevice9* dev, IDirect3DVertexShader9* vs) : d(dev), original(vs) {}
    ~NativeGeometryState() {
        if (changed) {
            d->SetVertexShader(original);
            if (!positionOnly) {
                d->SetPixelShader(nullptr);
                d->SetPixelShaderConstantF(0, &ps[0][0], 5);
                if (fog)
                    d->SetRenderState(D3DRS_FOGENABLE, fog);
            }
        }
        if (gridSet)
            d->SetVertexShaderConstantF(254, oldGrid[0], 2);
        Release(original);
    }
    bool Prepare(const TextureOverride& texture) {
        if (!nativeGeometry || !extendGeometry || !texture.eligible)
            return false;
        if (RS(d, D3DRS_SPECULARENABLE) || RS(d, D3DRS_CLIPPLANEENABLE))
            return false;
        if (TS(d, 1, D3DTSS_COLOROP) != D3DTOP_DISABLE || !SimpleStage(d))
            return false;
        float amount = SnapAmount();
        bool view = viewSnap && amount > 0;
        ViewGrid grid;
        if (view) {
            D3DMATRIX p;
            if (FAILED(d->GetTransform(D3DTS_PROJECTION, &p)) || !grid.init(p, amount, viewResolution))
                return false;
        }
        unsigned w = 1, h = 1;
        if (amount > 0 && !view) {
            D3DVIEWPORT9 vp{};
            if (FAILED(d->GetViewport(&vp)) || !vp.Width || !vp.Height)
                return false;
            h = std::min((unsigned)height, (unsigned)vp.Height);
            w = (unsigned)floorf(float(h) * vp.Width / vp.Height + .5f);
        }
        auto* adapted =
            AdaptNative(d, original, w, h, (unsigned)floorf(amount * 256.f + .5f), view, positionOnly);
        if (!adapted)
            return false;
        if (view) {
            if (FAILED(d->GetVertexShaderConstantF(254, oldGrid[0], 2)))
                return false;
            gridSet = true;
            if (FAILED(d->SetVertexShaderConstantF(254, grid.c[0], 2)))
                return false;
        }
        if (positionOnly) {
            changed = true;
            return SUCCEEDED(d->SetVertexShader(adapted));
        }
        float pc[5][4]{};
        if (!ShaderFog(d, pc, fog, false))
            return false;
        MaterialPixels(pc, texture, false);
        if (FAILED(d->GetPixelShaderConstantF(0, &ps[0][0], 5)))
            return false;

        changed = true;
        if (FAILED(d->SetVertexShader(adapted)) || FAILED(d->SetPixelShader(pixel)) ||
            FAILED(d->SetPixelShaderConstantF(0, &pc[0][0], 5)) ||
            (fog && FAILED(d->SetRenderState(D3DRS_FOGENABLE, FALSE))))
            return false;

        return true;
    }
};
