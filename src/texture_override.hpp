#pragma once
// Track only sampler fields that actually change. Revert every successful
// write, including a partial override on a lost or incompatible device.
struct TextureOverride {
    IDirect3DDevice9* d;
    IDirect3DBaseTexture9* original = nullptr;
    D3DSURFACE_DESC desc{};
    TextureSize reduced{};
    DWORD old[5]{};
    unsigned mask = 0;
    bool swapped = false, eligible = false;
    static constexpr D3DSAMPLERSTATETYPE fields[] = {D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER,
                                                     D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL};
    explicit TextureOverride(IDirect3DDevice9* dev, bool object) : d(dev) {
        if (FAILED(d->GetTexture(0, &original)) || !original || original->GetType() != D3DRTYPE_TEXTURE)
            return;
        auto source = static_cast<IDirect3DTexture9*>(original);
        if (FAILED(source->GetLevelDesc(0, &desc)) || !desc.Width || !desc.Height)
            return;
        eligible = !(desc.Usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL));
        if (eligible && object && textureMode == 1 && textureSize && !(desc.Usage & D3DUSAGE_DYNAMIC))
            reduced = ReducedSize(desc.Width, desc.Height, textureSize);
    }
    bool set(unsigned index, DWORD value) {
        if (FAILED(d->GetSamplerState(0, fields[index], old + index)))
            return false;
        if (old[index] == value)
            return true;
        if (FAILED(d->SetSamplerState(0, fields[index], value)))
            return false;
        mask |= 1u << index;
        return true;
    }
    void apply(bool useShader, bool sharpen, bool hud = false) {
        if (!original || (!eligible && !hud) || (!sharpen && !reduced))
            return;
        bool fixed = bool(reduced);
        unsigned level = 0;
        if (fixed && !useShader) {
            auto source = static_cast<IDirect3DTexture9*>(original);
            if (source->GetLevelCount() > reduced.level)
                level = reduced.level;
            else {
                auto image = copies::get(d, source, reduced);
                swapped = image && SUCCEEDED(d->SetTexture(0, image));
                fixed = swapped;
                if (!fixed && !sharpen)
                    return;
            }
        }
        // With the PSX pixel shader tex2Dlod explicitly selects level zero.
        // An unmodified pass can instead clamp to a real mip in the texture.
        if (!set(0, D3DTEXF_POINT) || !set(1, D3DTEXF_POINT) ||
            !set(2, (fixed && !level) ? D3DTEXF_NONE : D3DTEXF_POINT))
            return;
        if (fixed) {
            DWORD bias = 0;
            if (level) {
                float force = -16.f;
                memcpy(&bias, &force, sizeof(bias));
            }
            if (set(3, bias))
                set(4, level);
        }
    }
    ~TextureOverride() {
        if (swapped)
            d->SetTexture(0, original);
        for (unsigned i = 0; mask; ++i)
            if (mask & (1u << i)) {
                d->SetSamplerState(0, fields[i], old[i]);
                mask &= ~(1u << i);
            }
        Release(original);
    }
};
