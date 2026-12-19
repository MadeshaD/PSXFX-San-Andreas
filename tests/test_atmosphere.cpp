// Portable fake-device tests executing the production fog state guard.
// This tests control flow/state restoration, NOT real D3D9 driver behavior.
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <cstdio>
using DWORD = uint32_t;
using UINT = unsigned;
using HRESULT = int;
#define FAILED(hr) ((hr) < 0)
#define SUCCEEDED(hr) ((hr) >= 0)
using D3DRENDERSTATETYPE = int;
constexpr int D3DRS_FOGTABLEMODE = 35, D3DRS_FOGVERTEXMODE = 140, D3DRS_FOGSTART = 36, D3DRS_FOGEND = 37,
              D3DRS_RANGEFOGENABLE = 48, D3DFOG_LINEAR = 3, D3DFOG_NONE = 0, FALSE = 0;
constexpr int D3DRS_FOGENABLE = 28;
struct IDirect3DDevice9 {
    std::map<int, DWORD> states;
    int failFogSet = -1;
    HRESULT GetRenderState(int s, DWORD* p) {
        *p = states[s];
        return 0;
    }
    HRESULT SetRenderState(int s, DWORD v) {
        if (s == failFogSet)
            return -1;
        states[s] = v;
        return 0;
    }
};
float fogStart = 60.f, fogEnd = 260.f;

#include "../src/fog.hpp"
#include "../src/atmosphere_math.hpp"
int main() {
    IDirect3DDevice9 d;
    d.states[28] = 1;
    d.states[35] = 2;
    d.states[140] = 1;
    d.states[36] = 0x42c80000;
    d.states[37] = 0x44fa0000;
    d.states[48] = 1;
    const auto original = d.states;
    {
        DistanceFogState s(&d, true);
        assert(d.states[35] == 3 && d.states[140] == 0 && d.states[48] == 0);
        float start, end;
        DWORD a = d.states[36], b = d.states[37];
        memcpy(&start, &a, 4);
        memcpy(&end, &b, 4);
        assert(start == 60 && end == 260);
    }
    assert(d.states == original);
    {
        DistanceFogState s(&d, false);
        assert(d.states == original);
    }
    d.failFogSet = 37;
    {
        DistanceFogState s(&d, true);
        assert(d.states == original);
    }
    assert(d.states == original);
    d.states[28] = 0;
    auto off = d.states;
    {
        DistanceFogState s(&d, true);
        assert(d.states == off);
    }
    for (int quality = 0; quality < 4; quality++)
        for (bool active : {false, true})
            for (bool simple : {false, true})
                assert(atmosphere::ShadowQuality(quality, active, simple) ==
                       (active && simple ? 0 : quality));
    float color[4] = {.8f, .4f, .2f, .5f};
    atmosphere::ScaleRGB(color, .5f);
    assert(color[0] == .4f && color[1] == .2f && color[2] == .1f && color[3] == .5f);
    puts("PASS: production fog state apply/restore, partial-set failure rollback, disabled gate;");
    puts("      shadow quality isolation for all 16 combinations; RGB-only light scaling.");
    puts("NOT TESTED: native game call wrappers, real D3D9 driver, visual shadows/lighting/fog, gameplay.");
}
