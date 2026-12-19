#pragma once
// Only unmodified game passes without a suitable mip level need a copy.
// A private tag is destroyed with its D3D resource. It holds no COM pointers,
// so texture streaming cannot be delayed by a cached original or pointer reuse.
namespace copies {
struct Tag {
    unsigned slot, serial;
};
struct Entry {
    IDirect3DTexture9* image{};
    unsigned serial{}, last{}, bytes{};
};
static constexpr GUID tagId{0xcc16d031, 0x4981, 0x4ab1, {0xb7, 0x0d, 0xc0, 0xfa, 0x17, 0x43, 0xcf, 0xe5}};
static constexpr unsigned maxCopies = 1024, budget = 32u * 1024 * 1024;
static Entry entries[maxCopies]{};
static unsigned serial = 0, bytes = 0, next = 0;
static void discard(Entry& e) {
    bytes -= e.bytes;
    Release(e.image);
    e = {};
}
static void clear() {
    for (auto& e : entries)
        discard(e);
    next = 0;
}
static IDirect3DTexture9* get(IDirect3DDevice9* d, IDirect3DTexture9* source, TextureSize size) {
    Tag key{};
    DWORD len = sizeof(key);
    if (SUCCEEDED(source->GetPrivateData(tagId, &key, &len)) && len == sizeof(key) && key.slot < maxCopies) {
        auto& e = entries[key.slot];
        if (e.image && e.serial == key.serial) {
            e.last = frame;
            return e.image;
        }
    }
    if (!copyPixel || !NoMRT(d))
        return nullptr;
    const unsigned cost = size.w * size.h * 4;
    // Prefer unused slots. Evict only when under pressure, independent of FPS.
    auto oldest = []() {
        unsigned victim = next;
        for (unsigned i = 0; i < maxCopies; ++i) {
            unsigned j = (next + i) % maxCopies;
            if (!entries[j].image)
                continue;
            if (!entries[victim].image || frame - entries[j].last > frame - entries[victim].last)
                victim = j;
        }
        return victim;
    };
    while (bytes + cost > budget) {
        auto& e = entries[oldest()];
        if (!e.image || e.last == frame)
            return nullptr;
        discard(e);
    }
    unsigned slot = next;
    if (entries[slot].image) {
        for (unsigned i = 0; i < maxCopies; ++i)
            if (!entries[i].image) {
                slot = i;
                break;
            }
        if (entries[slot].image)
            slot = oldest();
    }
    auto& e = entries[slot];
    if (e.image && e.last == frame)
        return nullptr;
    IDirect3DTexture9* small = nullptr;
    IDirect3DSurface9* target = nullptr;
    bool ok = false;
    {
        FullState state(d);
        if (state.valid &&
            SUCCEEDED(d->CreateTexture(size.w, size.h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                       D3DPOOL_DEFAULT, &small, nullptr)) &&
            SUCCEEDED(small->GetSurfaceLevel(0, &target))) {
            internalDraw = true;
            ok = SUCCEEDED(d->SetDepthStencilSurface(nullptr)) && SUCCEEDED(d->SetRenderTarget(0, target)) &&
                 Quad(d, source, copyPixel, size.w, size.h);
            internalDraw = false;
        }
    }
    Release(target);
    key = {slot, ++serial};
    if (!ok || FAILED(source->SetPrivateData(tagId, &key, sizeof(key), 0))) {
        Release(small);
        return nullptr;
    }
    discard(e);
    e = {small, key.serial, frame, cost};
    bytes += cost;
    next = (slot + 1) % maxCopies;
    return small;
}
} // namespace copies
