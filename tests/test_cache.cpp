#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../src/texture_size.hpp"
using UINT = unsigned;
using DWORD = uint32_t;
using HRESULT = int;
#define FAILED(x) ((x) < 0)
#define SUCCEEDED(x) ((x) >= 0)
enum { D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT };
struct GUID {
    unsigned a, b, c;
    unsigned char d[8];
};
struct IDirect3DSurface9 {
    void Release() {}
};
struct IDirect3DTexture9 {
    unsigned key[2]{};
    bool tagged = false, fail = false;
    IDirect3DSurface9 image;
    int GetPrivateData(const GUID&, void* out, DWORD* length) {
        if (!tagged)
            return -1;
        assert(*length == sizeof(key));
        memcpy(out, key, sizeof(key));
        return 0;
    }
    int SetPrivateData(const GUID&, const void* in, DWORD n, int) {
        if (fail)
            return -1;
        assert(n == sizeof(key));
        memcpy(key, in, n);
        tagged = true;
        return 0;
    }
    int GetSurfaceLevel(int, IDirect3DSurface9** out) {
        *out = &image;
        return 0;
    }
    void Release() { delete this; }
};
struct IDirect3DDevice9 {
    unsigned creates = 0;
    int SetDepthStencilSurface(void*) { return 0; }
    int SetRenderTarget(int, void*) { return 0; }
    int CreateTexture(unsigned, unsigned, int, int, int, int, IDirect3DTexture9** out, void*) {
        ++creates;
        *out = new IDirect3DTexture9;
        return 0;
    }
};
static bool internalDraw = false, copyPixel = true;
static unsigned frame = 1;
static bool NoMRT(IDirect3DDevice9*) {
    return true;
}
struct FullState {
    bool valid = true;
    explicit FullState(IDirect3DDevice9*) {}
};
template <class T> void Release(T*& p) {
    if (p)
        p->Release();
    p = nullptr;
}
static bool Quad(IDirect3DDevice9*, IDirect3DTexture9*, bool, unsigned, unsigned) {
    return internalDraw;
}
#include "../src/texture_cache.hpp"
int main() {
    IDirect3DDevice9 d;
    IDirect3DTexture9 sources[80];
    for (auto& t : sources)
        assert(copies::get(&d, &t, {64, 64, 1}));
    assert(d.creates == 80 && !internalDraw);
    frame += 400;
    for (auto& t : sources)
        assert(copies::get(&d, &t, {64, 64, 1}));
    assert(d.creates == 80);
    sources[0] = {};
    assert(copies::get(&d, &sources[0], {64, 64, 1}) && d.creates == 81);
    copies::clear();
    assert(copies::bytes == 0);
    for (auto& t : sources) {
        ++frame;
        assert(copies::get(&d, &t, {512, 512, 1}));
        assert(copies::bytes <= copies::budget);
    }
    assert(d.creates == 161);
    assert(copies::get(&d, &sources[0], {512, 512, 1}) && d.creates == 162);
    copies::clear();
    sources[0].fail = true;
    assert(!copies::get(&d, &sources[0], {512, 512, 1}) && copies::bytes == 0);
    puts("PASS: 80 fallback textures in one frame, streaming pointer reuse, eviction, failed tag and reset");
}
