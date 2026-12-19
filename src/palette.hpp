#pragma once
#include "palette_bmp.hpp"
static IDirect3DTexture9* palette = nullptr;
static bool paletteTried = false;
static bool LoadPalette(IDirect3DDevice9* d) {
    if (paletteTried)
        return palette != nullptr;
    paletteTried = true;
    const auto path = ini.substr(0, ini.find_last_of(L'.')) + L".bmp";
    FILE* file = _wfopen(path.c_str(), L"rb");
    grading::Palette bmp;
    bool loaded = bmp.read(file);
    if (file)
        fclose(file);
    if (!loaded) {
        Log("ColorMode=2 requires PSXFX.SA.bmp (24/32-bit uncompressed). Using ColorMode=1.");
        return false;
    }
    D3DLOCKED_RECT dst{};
    if (FAILED(d->CreateTexture(bmp.width, bmp.height, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                &palette, nullptr)) ||
        FAILED(palette->LockRect(0, &dst, nullptr, D3DLOCK_DISCARD))) {
        Release(palette);
        Log("Palette upload unavailable, using ColorMode=1");
        return false;
    }
    for (unsigned i = 0; i < bmp.height; ++i)
        memcpy(static_cast<BYTE*>(dst.pBits) + i * dst.Pitch, bmp.pixels.data() + i * bmp.width,
               bmp.width * 4);
    if (FAILED(palette->UnlockRect(0)))
        Release(palette);
    return palette != nullptr;
}
static bool BindPalette(IDirect3DDevice9* d) {
    if (!LoadPalette(d) || FAILED(d->SetTexture(1, palette)))
        return false;
    for (auto state : {D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER})
        if (FAILED(d->SetSamplerState(1, state, D3DTEXF_POINT)))
            return false;
    for (auto state : {D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV})
        if (FAILED(d->SetSamplerState(1, state, D3DTADDRESS_CLAMP)))
            return false;
    for (auto state : {D3DSAMP_MIPFILTER, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE, D3DSAMP_MIPMAPLODBIAS})
        if (FAILED(d->SetSamplerState(1, state, 0)))
            return false;
    return true;
}
