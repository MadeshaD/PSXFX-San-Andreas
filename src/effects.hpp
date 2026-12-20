// GPU-only texture copies and a pre-HUD post pass. No writes to game textures/files.
template <class T> static void Release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}
struct FullState {
    IDirect3DDevice9* d;
    IDirect3DStateBlock9* block = nullptr;
    IDirect3DSurface9 *rt = nullptr, *depth = nullptr;
    bool valid = false;
    explicit FullState(IDirect3DDevice9* dev) : d(dev) {
        if (FAILED(d->GetRenderTarget(0, &rt)))
            return;
        HRESULT hr = d->GetDepthStencilSurface(&depth);
        if (FAILED(hr) && hr != D3DERR_NOTFOUND)
            return;
        if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &block)))
            return;
        valid = true; // CreateStateBlock captures the state immediately.
    }
    ~FullState() {
        if (valid) {
            d->SetDepthStencilSurface(nullptr);
            d->SetRenderTarget(0, rt);
            d->SetDepthStencilSurface(depth);
            block->Apply();
        }
        Release(depth);
        Release(rt);
        Release(block);
    }
};
static bool NoMRT(IDirect3DDevice9* d) {
    IDirect3DSurface9* extra = nullptr;
    HRESULT hr = d->GetRenderTarget(1, &extra);
    bool ok = !extra && (hr == D3DERR_NOTFOUND || hr == D3DERR_INVALIDCALL || SUCCEEDED(hr));
    Release(extra);
    return ok;
}
static bool Quad(IDirect3DDevice9* d, IDirect3DTexture9* source, IDirect3DPixelShader9* ps, UINT w, UINT h,
                 const float* constants = nullptr) {
    // Every mutated state is covered by FullState in the caller, including stream 0 cleared by
    // DrawPrimitiveUP.
    if (FAILED(d->SetVertexShader(nullptr)) || FAILED(d->SetPixelShader(ps)) ||
        FAILED(d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1)) || FAILED(d->SetTexture(0, source)))
        return false;
    if (FAILED(d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0)) ||
        FAILED(d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE)) ||
        FAILED(d->SetStreamSourceFreq(0, 1)))
        return false;
    const std::pair<D3DRENDERSTATETYPE, DWORD> states[] = {{D3DRS_ZENABLE, FALSE},
                                                           {D3DRS_ZWRITEENABLE, FALSE},
                                                           {D3DRS_STENCILENABLE, FALSE},
                                                           {D3DRS_ALPHATESTENABLE, FALSE},
                                                           {D3DRS_ALPHABLENDENABLE, FALSE},
                                                           {D3DRS_SEPARATEALPHABLENDENABLE, FALSE},
                                                           {D3DRS_FOGENABLE, FALSE},
                                                           {D3DRS_CULLMODE, D3DCULL_NONE},
                                                           {D3DRS_LIGHTING, FALSE},
                                                           {D3DRS_SCISSORTESTENABLE, FALSE},
                                                           {D3DRS_CLIPPLANEENABLE, 0},
                                                           {D3DRS_SRGBWRITEENABLE, FALSE},
                                                           {D3DRS_COLORWRITEENABLE, 15},
                                                           {D3DRS_FILLMODE, D3DFILL_SOLID},
                                                           {D3DRS_WRAP0, 0},
                                                           {D3DRS_VERTEXBLEND, D3DVBF_DISABLE},
                                                           {D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE},
                                                           {D3DRS_MULTISAMPLEMASK, 0xffffffff}};
    for (auto state : states)
        if (FAILED(d->SetRenderState(state.first, state.second)))
            return false;
    for (auto state : {D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER})
        if (FAILED(d->SetSamplerState(0, state, D3DTEXF_POINT)))
            return false;
    if (FAILED(d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE)) ||
        FAILED(d->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0)) ||
        FAILED(d->SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, 0)) ||
        FAILED(d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0)))
        return false;
    if (FAILED(d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP)) ||
        FAILED(d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP)))
        return false;
    if (constants && FAILED(d->SetPixelShaderConstantF(0, constants, 7)))
        return false;
    D3DVIEWPORT9 vp{0, 0, w, h, 0, 1};
    if (FAILED(d->SetViewport(&vp)))
        return false;
    // D3D9 raster centers are integer positions: the half-pixel offset is intentional.
    struct V {
        float x, y, z, rhw, u, v;
    };
    V v[] = {{-.5f, -.5f, 0, 1, 0, 0},
             {float(w) - .5f, -.5f, 0, 1, 1, 0},
             {-.5f, float(h) - .5f, 0, 1, 0, 1},
             {float(w) - .5f, float(h) - .5f, 0, 1, 1, 1}};
    return SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(V)));
}
#include "texture_cache.hpp"
#include "palette.hpp"
#include "vertex_layout.hpp"
static IDirect3DTexture9* screenCopy = nullptr;
static D3DSURFACE_DESC screenDesc{};
static void ClearResources() {
    stitching::clear();
    ClearLowResolution();
    ClearNative();
    ClearMaterials();
    ClearLayouts();
    copies::clear();
    particleFrames.clear();
    Release(palette);
    paletteTried = false;
    Release(screenCopy);
    screenDesc = {};
}
#include "texture_override.hpp"
static void PostProcess(IDirect3DDevice9* d) {
    if (!postPixel || !NoMRT(d))
        return;
    if (!colorMode && saturation == 1.f && contrast == 1.f && (ditherMode == 0 || dither == 0) &&
        gradingSettings.levels[0] == 255 && gradingSettings.levels[1] == 255 &&
        gradingSettings.levels[2] == 255)
        return;
    FullState state(d);
    if (!state.valid)
        return;
    D3DSURFACE_DESC desc{};
    if (FAILED(state.rt->GetDesc(&desc)))
        return;
    D3DVIEWPORT9 vp{};
    if (FAILED(d->GetViewport(&vp)) || vp.X || vp.Y || vp.Width != desc.Width || vp.Height != desc.Height)
        return;
    if (!screenCopy || desc.Width != screenDesc.Width || desc.Height != screenDesc.Height ||
        desc.Format != screenDesc.Format) {
        Release(screenCopy);
        screenDesc = desc;
        if (FAILED(d->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format,
                                    D3DPOOL_DEFAULT, &screenCopy, nullptr)))
            return;
    }
    IDirect3DSurface9* target = nullptr;
    if (FAILED(screenCopy->GetSurfaceLevel(0, &target)))
        return;
    HRESULT hr = d->StretchRect(state.rt, nullptr, target, nullptr, D3DTEXF_NONE);
    Release(target);
    if (FAILED(hr)) {
        static bool logged = false;
        if (!logged) {
            Log("Postprocess copy failed %08lx; original frame retained", (unsigned long)hr);
            logged = true;
        }
        return;
    }
    float gridH = frameLowHeight ? float(frameLowHeight) : float(desc.Height);
    // 0 = neutral rounding, 1 = signed PS1, 2 = cPrecision, 3 = cPrecision with LUT.
    float code = colorMode ? 2.f : float(ditherType == 1);
    if (colorMode == 2 && BindPalette(d))
        code = 3.f;
    float constants[28] = {saturation,
                           contrast,
                           dither,
                           float(ditherScale),
                           floorf(gridH * desc.Width / desc.Height + .5f),
                           gridH,
                           code,
                           float(ditherMode),
                           gradingSettings.levels[0],
                           gradingSettings.levels[1],
                           gradingSettings.levels[2],
                           ditherThreshold};
    memcpy(constants + 12, gradingSettings.rows, sizeof(gradingSettings.rows));
    internalDraw = true;
    Quad(d, screenCopy, postPixel, desc.Width, desc.Height, constants);
    internalDraw = false;
}
using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
static ResetFn originalReset = nullptr;
static HRESULT STDMETHODCALLTYPE Reset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) {
    if (d == device)
        ClearResources();
    if (d == device && p) {
        LockMenuMSAA();
        p->MultiSampleType = D3DMULTISAMPLE_NONE;
        p->MultiSampleQuality = 0;
    }
    HRESULT hr = originalReset(d, p);
    if (d == device && SUCCEEDED(hr)) {
        lowBroken = false;
        lowWarned = false;
    }
    return hr;
}
