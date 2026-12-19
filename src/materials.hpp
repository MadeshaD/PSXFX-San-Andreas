#pragma once
static bool SimpleStage(IDirect3DDevice9* d) {
    if (TS(d, 0, D3DTSS_COLOROP) != D3DTOP_MODULATE || TS(d, 0, D3DTSS_ALPHAOP) != D3DTOP_MODULATE)
        return false;
    auto args = [&](D3DTEXTURESTAGESTATETYPE a, D3DTEXTURESTAGESTATETYPE b) {
        DWORD x = TS(d, 0, a), y = TS(d, 0, b);
        return (x == D3DTA_TEXTURE && y == D3DTA_DIFFUSE) || (y == D3DTA_TEXTURE && x == D3DTA_DIFFUSE);
    };
    return args(D3DTSS_COLORARG1, D3DTSS_COLORARG2) && args(D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2) &&
           TS(d, 0, D3DTSS_TEXTURETRANSFORMFLAGS) == D3DTTFF_DISABLE && TS(d, 0, D3DTSS_TEXCOORDINDEX) == 0;
}
static bool GeometryWanted() {
    return (distanceFog && (radialFog || fogCutout)) || uvSteps > 0 || affineColor > 0 || SnapAmount() > 0 ||
           (carDepth && vehicleBrightness != 1) || ((mode == 0 || mode == 2) && affine > 0 && maxTexels > 0);
}
static void MaterialPixels(float (&pc)[5][4], const TextureOverride& tex, bool colorOnly) {
    auto w = colorOnly ? 1u : tex.desc.Width, h = colorOnly ? 1u : tex.desc.Height;
    pc[0][3] = UVGrid(h);
    pc[2][2] = UVGrid(w);
    pc[2][3] = affineColor;
    pc[3][0] = (mode == 0 || mode == 2) ? affine : 0;
    pc[3][1] = maxTexels;
    pc[3][2] = float(w);
    pc[3][3] = float(h);
    pc[4][0] = float(tex.reduced.w);
    pc[4][1] = colorOnly ? 1.f : 0.f;
    pc[4][2] = float(tex.reduced.h);
    pc[4][3] = carDepth ? vehicleBrightness : 1.f;
}

// Programmable draws receive fog constants directly. Only the fallback
// fixed-function path needs a temporary D3DRS_FOG* override.
static bool ShaderFog(IDirect3DDevice9* d, float (&pc)[5][4], DWORD& enabledFog, bool fullPosition) {
    enabledFog = RS(d, D3DRS_FOGENABLE);
    if (!enabledFog)
        return true;
    Color(RS(d, D3DRS_FOGCOLOR), pc[0]);
    if (distanceFog) {
        pc[1][0] = fogCutout ? 2.f : 1.f;
        pc[1][1] = float(D3DFOG_LINEAR);
        pc[1][2] = fogStart;
        pc[1][3] = fogEnd;
        pc[2][1] = radialFog && fullPosition ? 1.f : 0.f;
        return true;
    }
    DWORD kind = RS(d, D3DRS_FOGTABLEMODE);
    if (!kind)
        kind = RS(d, D3DRS_FOGVERTEXMODE);
    if (!kind || kind > D3DFOG_LINEAR)
        return false;
    pc[1][0] = 1;
    pc[1][1] = float(kind);
    pc[1][2] = FloatState(RS(d, D3DRS_FOGSTART));
    pc[1][3] = FloatState(RS(d, D3DRS_FOGEND));
    pc[2][0] = FloatState(RS(d, D3DRS_FOGDENSITY));
    if (RS(d, D3DRS_RANGEFOGENABLE)) {
        if (!fullPosition)
            return false;
        pc[2][1] = 1;
    }
    return true;
}
