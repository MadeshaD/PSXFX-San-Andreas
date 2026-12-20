// Portable fake-device tests executing the production native geometry guard.
// This tests control flow/state restoration, NOT real D3D9 driver behavior.
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <vector>
#include "../src/native_shader.hpp"
using DWORD = uint32_t;
using UINT = unsigned;
using HRESULT = int;
#define FAILED(hr) ((hr) < 0)
#define SUCCEEDED(hr) ((hr) >= 0)
using D3DTEXTURESTAGESTATETYPE = int;
using D3DSAMPLERSTATETYPE = int;
constexpr int D3DTSS_COLOROP = 1, D3DTSS_COLORARG1 = 2, D3DTSS_COLORARG2 = 3, D3DTSS_ALPHAOP = 4,
              D3DTSS_ALPHAARG1 = 5, D3DTSS_ALPHAARG2 = 6, D3DTSS_RESULTARG = 28, D3DTSS_TEXCOORDINDEX = 11,
              D3DTSS_TEXTURETRANSFORMFLAGS = 24;
constexpr DWORD D3DTA_DIFFUSE = 0, D3DTA_CURRENT = 1, D3DTA_TEXTURE = 2, D3DTA_TFACTOR = 3,
                D3DTA_SELECTMASK = 15, D3DTA_COMPLEMENT = 16, D3DTA_ALPHAREPLICATE = 32;
constexpr int D3DTOP_MODULATE = 4, D3DTOP_DISABLE = 1, D3DTOP_SELECTARG1 = 2, D3DTOP_SELECTARG2 = 3,
              D3DTOP_ADD = 7, D3DTTFF_DISABLE = 0;
constexpr int D3DRS_FOGENABLE = 28, D3DRS_SPECULARENABLE = 29, D3DRS_TEXTUREFACTOR = 60;
constexpr int D3DRS_CLIPPLANEENABLE = 152, D3DRS_RANGEFOGENABLE = 48, D3DRS_FOGTABLEMODE = 35,
              D3DRS_FOGVERTEXMODE = 140, D3DRS_FOGCOLOR = 34, D3DRS_FOGSTART = 36, D3DRS_FOGEND = 37,
              D3DRS_FOGDENSITY = 38;
constexpr int FALSE = 0;
struct D3DSURFACE_DESC {
    DWORD Usage = 0;
    UINT Width = 256, Height = 256;
};
struct D3DVIEWPORT9 {
    DWORD X = 0, Y = 0, Width = 640, Height = 480;
};
struct Ref {
    int refs = 1;
    void Release() { --refs; }
    void AddRef() { ++refs; }
};
struct IDirect3DVertexShader9 : Ref {
    std::vector<uint32_t> code;
    HRESULT GetFunction(void* p, UINT* n) {
        if (p)
            memcpy(p, code.data(), code.size() * 4);
        *n = code.size() * 4;
        return 0;
    }
};
struct IDirect3DPixelShader9 : IDirect3DVertexShader9 {};
struct D3DCAPS9 {
    struct {
        int NumTemps = 32, DynamicFlowControlDepth = 24;
    } VS20Caps;
};
struct D3DMATRIX {
    float m[4][4]{};
};
constexpr int D3DTS_PROJECTION = 3;
struct IDirect3DDevice9 {
    float grid[8]{};
    HRESULT GetTransform(int, D3DMATRIX* p) {
        *p = {};
        p->m[0][0] = p->m[1][1] = p->m[2][3] = p->m[2][2] = 1;
        return 0;
    }
    HRESULT GetVertexShaderConstantF(UINT i, float* p, UINT n) {
        assert(i == 254 && n == 2);
        memcpy(p, grid, sizeof(grid));
        return 0;
    }
    HRESULT SetVertexShaderConstantF(UINT i, const float* p, UINT n) {
        assert(i == 254 && n == 2);
        memcpy(grid, p, sizeof(grid));
        return 0;
    }
    IDirect3DDevice9() { adapted.refs = 0; }
    IDirect3DVertexShader9 adapted;
    IDirect3DVertexShader9* vs = nullptr;
    IDirect3DPixelShader9* ps = nullptr;
    DWORD sampler[3] = {2, 3, 2};
    float constants[20]{};
    bool failUpload = false, rejectSM3 = false, rejectAll = false;
    unsigned creates = 0;
    D3DCAPS9 caps;
    std::map<int, DWORD> states{{28, 0}, {29, 0}, {60, 0xffffffff}};
    std::map<int, DWORD> stage{{1, 4}, {2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {28, 1}, {11, 0}, {24, 0}};
    HRESULT GetVertexShader(IDirect3DVertexShader9** p) {
        *p = vs;
        if (vs)
            vs->AddRef();
        return 0;
    }
    HRESULT SetVertexShader(IDirect3DVertexShader9* p) {
        vs = p;
        return 0;
    }
    HRESULT GetDeviceCaps(D3DCAPS9* p) {
        *p = caps;
        return 0;
    }
    HRESULT CreateVertexShader(const DWORD* code, IDirect3DVertexShader9** p) {
        creates++;
        if ((rejectLegacy && code[0] != 0xfffe0300u) || rejectAll || (rejectSM3 && code[0] == 0xfffe0300u)) {
            *p = nullptr;
            return -1;
        }
        *p = &adapted;
        adapted.AddRef();
        return 0;
    }
    HRESULT GetViewport(D3DVIEWPORT9* p) {
        *p = {};
        return 0;
    }
    HRESULT SetRenderState(int s, DWORD v) {
        states[s] = v;
        return 0;
    }
    IDirect3DPixelShader9 adaptedPS;
    bool rejectBind = false, rejectLegacy = false;
    HRESULT CreatePixelShader(const DWORD* code, IDirect3DPixelShader9** out) {
        if (rejectLegacy && code[0] != 0xffff0300u)
            return -1;
        *out = &adaptedPS;
        adaptedPS.AddRef();
        return 0;
    }
    HRESULT SetPixelShader(IDirect3DPixelShader9* p) {
        if (rejectBind && p == &adaptedPS)
            return -1;
        ps = p;
        return 0;
    }
    HRESULT GetPixelShaderConstantF(UINT, float* p, UINT n) {
        memcpy(p, constants, n * 4 * sizeof(float));
        return 0;
    }
    HRESULT SetPixelShaderConstantF(UINT, const float* p, UINT n) {
        if (failUpload) {
            failUpload = false;
            return -1;
        }
        memcpy(constants, p, n * 4 * sizeof(float));
        return 0;
    }
};
template <class T> void Release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}
DWORD TS(IDirect3DDevice9* d, DWORD stage, int s) {
    return stage == 1 ? 1 : d->stage[s];
}
DWORD RS(IDirect3DDevice9* d, int s) {
    return d->states[s];
}
void Color(DWORD c, float* p) {
    p[0] = float((c >> 16) & 255) / 255;
    p[1] = float((c >> 8) & 255) / 255;
    p[2] = float(c & 255) / 255;
    p[3] = float(c >> 24) / 255;
}
constexpr int D3DFOG_LINEAR = 3;
bool fogCutout = false, distanceFog = true, radialFog = false;
float fogStart = 60, fogEnd = 260;
unsigned frame = 42;
IDirect3DPixelShader9 gridShader;
bool logging = true;
bool viewSnap = false;
int viewResolution = 64;
#include "../src/texture_size.hpp"
#include "../src/view_grid.hpp"
struct TextureOverride {
    D3DSURFACE_DESC desc;
    TextureSize reduced{64, 64, 2};
    bool eligible = true;
};
float uvSteps = 0, affineColor = 0;
static float UVGrid(unsigned) {
    return uvSteps;
}
unsigned carDepth = 0;
float vehicleBrightness = 1.25f;
bool nativeGeometry = true, extendGeometry = true, nativeSnapFallback = true;
float snap = .5f, affine = .35f, maxTexels = 8;
int mode = 0, height = 240;
IDirect3DPixelShader9* pixel = &gridShader;
float FloatState(DWORD v) {
    float f;
    memcpy(&f, &v, 4);
    return f;
}
void Log(const char*, ...) {
}
template <class T = IDirect3DVertexShader9>
static T* NativeReassemble(IDirect3DDevice9*, const std::vector<uint32_t>&) {
    return nullptr;
}
static float SnapAmount() {
    return (mode == 0 || mode == 1) ? snap : 0.f;
}
#include "../src/materials.hpp"
#include "../src/native_geometry.hpp"
#include "../src/material_pass.hpp"
static void materialTest(IDirect3DVertexShader9& vs) {
    using namespace native_shader;
    IDirect3DDevice9 d;
    IDirect3DPixelShader9 ps;
    ps.code = {0xffff0201};
    Emit(ps.code, 31, {0x80000000, D(3, 0, 3)});
    Emit(ps.code, 1, {D(0, 0, 3), S(3, 0)});
    Emit(ps.code, 1, {D(8, 0), R(0)});
    ps.code.push_back(65535);
    d.ps = &ps;
    d.vs = &vs;
    d.constants[0] = 29;
    d.grid[0] = 37;
    for (int k = 0; k < 6; k++) {
        d.failUpload = k == 1;
        d.rejectBind = k == 2;
        mode = k == 3 ? 1 : k == 4 ? 2 : 0;
        viewSnap = k == 5;
        ps.AddRef();
        {
            material_pass::Pass pass{&d, &ps};
            pass.apply(TextureOverride{});
            auto draw = [&]() { return 0; };
            assert(pass.submit(draw) == 0);
            bool ok = k != 1 && k != 2;
            assert((d.vs == &d.adapted) == ok);
            assert((d.ps == &d.adaptedPS) == (ok && mode != 1));
            if (!ok)
                assert(d.constants[0] == 29 && d.grid[0] == 37);
        }
        assert(d.vs == &vs && d.ps == &ps && d.constants[0] == 29 && d.grid[0] == 37);
    }
    assert(material_pass::counts.failed == 2 && material_pass::counts.snap == 3 &&
           material_pass::counts.affine == 3);
    material_pass::report();
    assert(d.creates == 3);
    ClearMaterials();
    d.rejectLegacy = true;
    for (int i = 0; i < 2; ++i) {
        ps.AddRef();
        material_pass::Pass pass{&d, &ps};
        pass.apply(TextureOverride{});
        assert(d.vs == &d.adapted && d.ps == &d.adaptedPS);
        assert(d.creates == 4);
    }
    assert(d.vs == &vs && d.ps == &ps);
    ClearMaterials();
    assert(ps.refs == 1 && vs.refs == 1 && !d.adapted.refs && d.adaptedPS.refs == 1);
    viewSnap = false;
    puts("PASS material cache, both grids, independent controls and rollback");
}
int main() {
    using namespace native_shader;
    IDirect3DVertexShader9 original;
    original.code = {0xfffe0201};
    Emit(original.code, 31, {0x80000000, D(1, 0)});
    Emit(original.code, 31, {0x8000000a, D(1, 4)});
    Emit(original.code, 31, {0x80000005, D(1, 5)});
    Emit(original.code, 20, {D(4, 0), S(1, 0), S(2, 0)});
    Emit(original.code, 1, {D(5, 0), S(1, 4)});
    Emit(original.code, 1, {D(6, 0, 3), S(1, 5)});
    original.code.push_back(65535);
    materialTest(original);
    IDirect3DDevice9 d;
    d.vs = &original;
    d.states[D3DRS_FOGENABLE] = 1;
    d.states[D3DRS_FOGTABLEMODE] = 3;
    for (int k = 0; k < 20; k++)
        d.constants[k] = float(k) + .25f;
    TextureOverride t;
    auto current = [&]() {
        IDirect3DVertexShader9* v;
        d.GetVertexShader(&v);
        return v;
    };
    auto restored = [&]() {
        for (auto f : d.grid)
            assert(f == 0);
        assert(d.vs == &original && d.ps == nullptr && d.states[D3DRS_FOGENABLE] == 1);
        assert(d.sampler[0] == 2 && d.sampler[1] == 3 && d.sampler[2] == 2);
        for (int k = 0; k < 20; k++)
            assert(d.constants[k] == float(k) + .25f);
    };
    {
        NativeGeometryState n(&d, current());
        assert(n.Prepare(t));
        assert(d.vs == &d.adapted && d.ps == pixel && d.states[D3DRS_FOGENABLE] == 0);
        assert(d.constants[19] == 1.f);
    }
    restored();
    carDepth = 1;
    {
        NativeGeometryState n(&d, current());
        assert(n.Prepare(t));
        assert(d.constants[19] == vehicleBrightness);
    }
    restored();
    carDepth = 0;
    assert(nativeVariants.size() == 1 && original.refs == 2);
    d.failUpload = true;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    restored();
    nativeGeometry = false;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    restored();
    nativeGeometry = true;
    fogCutout = true;
    {
        NativeGeometryState n(&d, current());
        assert(n.Prepare(t));
        assert(d.constants[4] == 2 && d.constants[7] == 260);
    }
    fogCutout = false;
    restored();
    distanceFog = false;
    d.states[D3DRS_RANGEFOGENABLE] = 1;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    d.states[D3DRS_RANGEFOGENABLE] = 0;
    distanceFog = true;
    restored();
    t.eligible = false;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    t.eligible = true;
    restored();
    for (int view = 0; view < 2; view++) {
        viewSnap = view;
        {
            NativeGeometryState n(&d, current());
            assert(n.Prepare(t));
            assert(d.constants[12] == affine && d.constants[16] == 64 && d.constants[18] == 64);
            assert(d.grid[1] == (view ? .5f / viewResolution : 0.f));
            assert(d.grid[2] == 0.f && d.grid[3] == 0.f);
        }
        restored();
    }
    assert(nativeVariants.size() == 2);
    viewSnap = false;
    ClearNative();
    assert(original.refs == 1 && nativeVariants.empty() && d.adapted.refs == 0);
    snap = 0;
    maxTexels = 0;
    assert(!GeometryWanted());
    restored();
    snap = .5f;
    maxTexels = 8;
    d.rejectSM3 = true;
    unsigned calls = d.creates;
    {
        NativeGeometryState n(&d, current());
        assert(n.Prepare(t) && n.positionOnly);
        assert(d.ps == nullptr && d.states[D3DRS_FOGENABLE] == 1);
        for (int k = 0; k < 20; k++)
            assert(d.constants[k] == float(k) + .25f);
    }
    restored();
    assert(d.creates == calls + 2);
    {
        NativeGeometryState n(&d, current());
        assert(n.Prepare(t) && n.positionOnly);
    }
    restored();
    assert(d.creates == calls + 2);
    ClearNative();
    d.caps.VS20Caps.NumTemps = 12;
    calls = d.creates;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    restored();
    assert(d.creates == calls + 1);
    ClearNative();
    d.caps.VS20Caps.NumTemps = 32;
    d.rejectAll = true;
    calls = d.creates;
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    restored();
    assert(d.creates == calls + 2);
    {
        NativeGeometryState n(&d, current());
        assert(!n.Prepare(t));
    }
    restored();
    assert(d.creates == calls + 2);
    ClearNative();
    puts("PASS: rejected SM3 -> VS2.x snap fallback, unchanged native PS/fog/constants, cached "
         "accept/reject, capability gate.");
    puts("PASS: production native geometry state/cache: adaptation selection, original "
         "VS/PS/constants/fog/filters restored,");
    puts("      failed constant upload rollback, cache references released, opt-out/fog/RT gates.");
    puts("NOT TESTED: real D3D9 CreateVertexShader, driver validation, GTA render passes.");
}
