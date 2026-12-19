#pragma once
// Vertex declarations are immutable. HUD sprites, particles and
// skinned objects must not fall through to the fixed-function mesh shader.
struct VertexLayout {
    bool transformed = false, object = false, position = false, color = false, uv = false, normal = false,
         skin = false;
    VertexLayout() = default;
    explicit VertexLayout(IDirect3DDevice9* d);
    void decode(IDirect3DVertexDeclaration9* decl) {
        D3DVERTEXELEMENT9 elems[MAXD3DDECLLENGTH + 1];
        UINT count = MAXD3DDECLLENGTH + 1;
        HRESULT hr = decl->GetDeclaration(elems, &count);
        if (FAILED(hr) || count > MAXD3DDECLLENGTH + 1)
            return;
        for (UINT k = 0; k < count && elems[k].Stream != 0xff; k++) {
            const auto& e = elems[k];
            if (e.Usage == D3DDECLUSAGE_POSITIONT) {
                transformed = true;
                object = false;
                return;
            }
            if (e.Usage == D3DDECLUSAGE_BLENDWEIGHT || e.Usage == D3DDECLUSAGE_BLENDINDICES)
                skin = true;
            if (e.UsageIndex)
                continue;
            if (e.Usage == D3DDECLUSAGE_POSITION) {
                object = true;
                position = e.Type == D3DDECLTYPE_FLOAT3;
            }
            if (e.Usage == D3DDECLUSAGE_COLOR && e.Type == D3DDECLTYPE_D3DCOLOR)
                color = true;
            if (e.Usage == D3DDECLUSAGE_TEXCOORD && e.Type == D3DDECLTYPE_FLOAT2)
                uv = true;
            if (e.Usage == D3DDECLUSAGE_NORMAL && e.Type == D3DDECLTYPE_FLOAT3)
                normal = true;
        }
    }
};

// Keep one reference per slot to rule out pointer reuse during streaming.
struct LayoutEntry {
    IDirect3DVertexDeclaration9* key = nullptr;
    VertexLayout value{};
};
static LayoutEntry layoutCache[16]{};
static void ClearLayouts() {
    for (auto& slot : layoutCache)
        Release(slot.key);
}
inline VertexLayout::VertexLayout(IDirect3DDevice9* d) {
    IDirect3DVertexDeclaration9* decl = nullptr;
    if (FAILED(d->GetVertexDeclaration(&decl)) || !decl)
        return;
    auto ptr = uintptr_t(decl);
    auto& slot = layoutCache[((ptr >> 4) ^ (ptr >> 9)) & 15u];
    if (slot.key == decl) {
        *this = slot.value;
        decl->Release();
        return;
    }
    decode(decl);
    Release(slot.key);
    slot = {decl, *this};
}
