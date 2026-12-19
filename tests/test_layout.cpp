#include <cassert>
#include <cstdint>
#include <cstdio>
using HRESULT = int;
using UINT = unsigned;
#define FAILED(x) ((x) < 0)
enum {
    D3DDECLUSAGE_POSITIONT,
    D3DDECLUSAGE_BLENDWEIGHT,
    D3DDECLUSAGE_BLENDINDICES,
    D3DDECLUSAGE_POSITION,
    D3DDECLUSAGE_COLOR,
    D3DDECLUSAGE_TEXCOORD,
    D3DDECLUSAGE_NORMAL,
    D3DDECLTYPE_FLOAT3,
    D3DDECLTYPE_D3DCOLOR,
    D3DDECLTYPE_FLOAT2,
    MAXD3DDECLLENGTH = 64
};
struct D3DVERTEXELEMENT9 {
    unsigned Stream, Usage, Type, UsageIndex;
};
struct IDirect3DVertexDeclaration9 {
    int refs = 1, reads = 0;
    bool ui = false;
    HRESULT GetDeclaration(D3DVERTEXELEMENT9* e, UINT* count) {
        ++reads;
        e[0] = {0, unsigned(ui ? D3DDECLUSAGE_POSITIONT : D3DDECLUSAGE_POSITION), D3DDECLTYPE_FLOAT3, 0};
        e[1] = {0, D3DDECLUSAGE_TEXCOORD, D3DDECLTYPE_FLOAT2, 0};
        e[2] = {0, D3DDECLUSAGE_BLENDINDICES, 0, 0};
        e[3] = {255, 0, 0, 0};
        *count = 4;
        return 0;
    }
    void Release() { --refs; }
};
struct IDirect3DDevice9 {
    IDirect3DVertexDeclaration9* current{};
    HRESULT GetVertexDeclaration(IDirect3DVertexDeclaration9** decl) {
        *decl = current;
        if (current)
            ++current->refs;
        return 0;
    }
};
void Release(IDirect3DVertexDeclaration9*& p) {
    if (p)
        p->Release();
    p = nullptr;
}
#include "../src/vertex_layout.hpp"
int main() {
    IDirect3DDevice9 d;
    assert(!VertexLayout(&d).object);
    IDirect3DVertexDeclaration9 mesh, hud;
    hud.ui = true;
    d.current = &mesh;
    for (unsigned i = 0; i < 1000; ++i) {
        auto layout = VertexLayout(&d);
        assert(layout.object && layout.position && layout.uv && layout.skin && !layout.transformed);
    }
    assert(mesh.reads == 1 && mesh.refs == 2);
    d.current = &hud;
    assert(VertexLayout(&d).transformed);
    ClearLayouts();
    assert(hud.refs == 1 && mesh.refs == 1);
    d.current = &mesh;
    assert(VertexLayout(&d).object && mesh.reads == 2);
    ClearLayouts();
    puts("PASS: one declaration decode for 1,000 draws, UI/skin separation and COM references");
}
