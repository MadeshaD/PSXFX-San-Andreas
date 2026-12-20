#pragma once
#include <type_traits>
#include "material_shader.hpp"

namespace material_pass {
using VS = IDirect3DVertexShader9;
using PS = IDirect3DPixelShader9;
struct Counts {
    unsigned custom = 0, excluded = 0, noVS = 0, failed = 0, snap = 0, affine = 0, rejected = 0;
};
static Counts counts;
static void report() {
    if (logging)
        Log("Material draws: custom=%u excluded=%u noVS=%u notBound=%u snap=%u affine=%u drawErrors=%u",
            counts.custom, counts.excluded, counts.noVS, counts.failed, counts.snap, counts.affine,
            counts.rejected);
    counts = {};
}
template <class T> struct Cache {
    struct Entry {
        T* source;
        T* variant;
        bool snap, uv, promote;
        unsigned last;
        void clear() {
            Release(source);
            Release(variant);
        }
    };
    std::vector<Entry> entries;
    void clear() {
        for (auto& e : entries)
            e.clear();
        entries.clear();
    }
    T* get(IDirect3DDevice9* d, T* source, bool snap, bool uv, bool promote = false) {
        for (auto& e : entries)
            if (e.source == source && e.snap == snap && e.uv == uv && e.promote == promote) {
                e.last = frame;
                return e.variant;
            }
        if (entries.size() >= 128) {
            auto oldest = entries.begin();
            for (auto it = entries.begin(); it != entries.end(); ++it)
                if (frame - it->last > frame - oldest->last)
                    oldest = it;
            if (oldest->last == frame)
                return nullptr;
            oldest->clear();
            *oldest = entries.back();
            entries.pop_back();
        }
        UINT size = 0;
        if (FAILED(source->GetFunction(nullptr, &size)) || size < 8 || size > 65536 || size % 4)
            return nullptr;
        material_shader::Code code(size / 4);
        if (FAILED(source->GetFunction(code.data(), &size)))
            return nullptr;
        constexpr bool vertex = std::is_same_v<T, VS>;
        const auto version = code[0];
        code = material_shader::adapt(code, vertex, snap, uv);
        if (promote)
            code = material_shader::link3(code, vertex);
        T* shader = nullptr;
        HRESULT hr = 0;
        if (!code.empty()) {
            auto* p = reinterpret_cast<const DWORD*>(code.data());
            if constexpr (vertex)
                hr = d->CreateVertexShader(p, &shader);
            else
                hr = d->CreatePixelShader(p, &shader);
        }
        if (FAILED(hr)) {
            Release(shader);
            shader = NativeReassemble<T>(d, code);
        }
        source->AddRef();
        entries.push_back({source, shader, snap, uv, promote, frame});
        Log("Material %s version=%08x snap=%d uv=%d link3=%d create=%08x: %s", vertex ? "VS" : "PS",
            unsigned(version), snap, uv, promote, unsigned(hr),
            shader         ? "ready"
            : code.empty() ? "unsupported"
                           : "driver rejected");
        return shader;
    }
};
static Cache<VS> vertices;
static Cache<PS> pixels;
struct Pass {
    IDirect3DDevice9* d;
    PS* ps;
    VS* vs = nullptr;
    float oldVS[8]{}, oldPS[4]{};
    bool vsSet = false, psSet = false, grid = false, control = false;
    void restore() {
        if (psSet)
            d->SetPixelShader(ps);
        if (vsSet)
            d->SetVertexShader(vs);
        if (control)
            d->SetPixelShaderConstantF(31, oldPS, 1);
        if (grid)
            d->SetVertexShaderConstantF(254, oldVS, 2);
        psSet = vsSet = control = grid = false;
    }
    ~Pass() {
        restore();
        Release(vs);
        Release(ps);
    }
    template <class Draw> HRESULT submit(Draw& draw) {
        HRESULT hr = draw();
        if (logging) {
            if (!vs)
                ++counts.noVS;
            else if (!vsSet)
                ++counts.failed;
            else if (FAILED(hr))
                ++counts.rejected;
            else {
                counts.snap += grid;
                counts.affine += psSet;
            }
        }
        return hr;
    }
    void apply(const TextureOverride& texture) {
        float amount = SnapAmount();
        bool uv = ps && texture.eligible && (mode == 0 || mode == 2) && affine > 0 && maxTexels > 0;
        if ((!amount && !uv) || FAILED(d->GetVertexShader(&vs)) || !vs)
            return;
        float c[8]{};
        if (amount) {
            if (viewSnap) {
                D3DMATRIX p;
                ViewGrid g;
                if (FAILED(d->GetTransform(D3DTS_PROJECTION, &p)) || !g.init(p, amount, viewResolution))
                    return;
                for (int k = 0; k < 2; k++) {
                    c[k] = 1 / g.c[0][k];
                    c[2 + k] = -g.c[1][k] * c[k];
                }
            } else {
                D3DVIEWPORT9 vp{};
                if (FAILED(d->GetViewport(&vp)) || !vp.Width || !vp.Height)
                    return;
                float h = float(std::min(unsigned(height), unsigned(vp.Height)));
                c[0] = .5f * floorf(h * vp.Width / vp.Height + .5f);
                if (c[0] <= 0)
                    return;
                c[1] = -.5f * h;
                c[2] = c[0] + .5f;
                c[3] = .5f * h + .5f;
                c[6] = .5f;
            }
            c[4] = amount / c[0];
            c[5] = amount / c[1];
            c[7] = 1.f / 1024;
        }
        PS* fp = uv ? pixels.get(d, ps, false, true) : nullptr;
        VS* vp = fp ? vertices.get(d, vs, amount > 0, true) : nullptr;
        if (uv && !vp) {
            fp = pixels.get(d, ps, false, true, true);
            if (fp)
                vp = vertices.get(d, vs, amount > 0, true, true);
        }
        if (!vp) {
            if (!amount || (uv && !nativeSnapFallback))
                return;
            fp = nullptr;
            vp = vertices.get(d, vs, true, false);
            if (!vp)
                return;
        }
        if (amount) {
            if (FAILED(d->GetVertexShaderConstantF(254, oldVS, 2)) ||
                FAILED(d->SetVertexShaderConstantF(254, c, 2)))
                return;
            grid = true;
        }
        if (fp) {
            float params[] = {texture.desc.Width / maxTexels, texture.desc.Height / maxTexels, affine, 1};
            if (FAILED(d->GetPixelShaderConstantF(31, oldPS, 1)) ||
                FAILED(d->SetPixelShaderConstantF(31, params, 1))) {
                restore();
                return;
            }
            control = true;
        }
        vsSet = SUCCEEDED(d->SetVertexShader(vp));
        if (!vsSet || (fp && !(psSet = SUCCEEDED(d->SetPixelShader(fp)))))
            restore();
    }
};
} // namespace material_pass
static void ClearMaterials() {
    material_pass::vertices.clear();
    material_pass::pixels.clear();
}
