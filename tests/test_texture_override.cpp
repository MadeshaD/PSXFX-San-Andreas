#include "../src/texture_size.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
using DWORD = uint32_t;
using D3DSAMPLERSTATETYPE = int;
#define FAILED(x) ((x) < 0)
#define SUCCEEDED(x) ((x) >= 0)
enum { D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL };
enum {
    D3DTEXF_NONE = 0,
    D3DTEXF_POINT = 1,
    D3DUSAGE_RENDERTARGET = 1,
    D3DUSAGE_DEPTHSTENCIL = 2,
    D3DUSAGE_DYNAMIC = 4,
    D3DRTYPE_TEXTURE = 3
};
struct D3DSURFACE_DESC {
    unsigned Width = 256, Height = 128, Usage = 0;
};
struct IDirect3DBaseTexture9 {
    int refs = 1;
    int GetType() { return D3DRTYPE_TEXTURE; }
};
struct IDirect3DTexture9 : IDirect3DBaseTexture9 {
    D3DSURFACE_DESC desc;
    unsigned mips = 1;
    int GetLevelDesc(unsigned, D3DSURFACE_DESC* out) {
        *out = desc;
        return 0;
    }
    unsigned GetLevelCount() { return mips; }
};
struct IDirect3DDevice9 {
    IDirect3DTexture9 tex;
    IDirect3DBaseTexture9* bound = &tex;
    int fail = -1;
    DWORD values[5] = {2, 2, 2, 5, 0};
    int GetTexture(unsigned, IDirect3DBaseTexture9** p) {
        *p = bound;
        ++bound->refs;
        return 0;
    }
    int SetTexture(unsigned, IDirect3DBaseTexture9* p) {
        bound = p;
        return 0;
    }
    int GetSamplerState(unsigned, int i, DWORD* p) {
        *p = values[i];
        return 0;
    }
    int SetSamplerState(unsigned, int i, DWORD v) {
        if (i == fail)
            return -1;
        values[i] = v;
        return 0;
    }
    void restored() {
        DWORD original[] = {2, 2, 2, 5, 0};
        assert(bound == &tex && tex.refs == 1 && !memcmp(values, original, sizeof(values)));
    }
};
namespace copies {
int requests = 0;
IDirect3DTexture9 cache;
auto get(IDirect3DDevice9*, IDirect3DTexture9*, TextureSize) {
    ++requests;
    return &cache;
}
} // namespace copies
void Release(IDirect3DBaseTexture9* t) {
    if (t)
        --t->refs;
}
int textureMode = 1, textureSize = 64;
#include "../src/texture_override.hpp"
int main() {
    IDirect3DDevice9 d;
    for (int i = 0; i < 512; ++i) {
        {
            TextureOverride t(&d, true);
            t.apply(true, false);
            assert(t.reduced.w == 64 && t.reduced.h == 32 && d.values[2] == 0 && d.bound == &d.tex);
        }
        d.restored();
    }
    assert(!copies::requests);
    d.tex.mips = 3;
    {
        TextureOverride t(&d, true);
        t.apply(false, false);
        assert(d.values[4] == 2 && d.bound == &d.tex);
    }
    d.restored();
    assert(!copies::requests);
    d.tex.mips = 1;
    for (int i = -1; i < 5; ++i) {
        d.fail = i;
        {
            TextureOverride t(&d, true);
            t.apply(false, true);
            assert(d.bound == &copies::cache);
        }
        d.restored();
    }
    d.fail = -1;
    for (unsigned usage : {1u, 2u, 4u}) {
        d.tex.desc.Usage = usage;
        {
            TextureOverride t(&d, true);
            t.apply(true, false);
            assert(!t.reduced && d.values[0] == 2);
        }
        d.restored();
    }
    d.tex.desc.Usage = 0;
    textureMode = 0;
    {
        TextureOverride t(&d, true);
        t.apply(true, false);
        assert(!t.reduced && d.values[0] == 2);
    }
    d.restored();
    assert(!ReducedSize(64, 1, 64) && ReducedSize(4096, 1, 64).h == 1);
    puts("PASS: shader/mip/fallback paths, sampler rollback, dynamic/RT exclusions");
}
