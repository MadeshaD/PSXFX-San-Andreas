#pragma once
// Only accept a real camera-reflection cube stage, with preserved alpha.
// RenderWare 2D chrome, lightmaps, projected materials and arbitrary pipelines
// keep their own second pass. Do not invent a reflection texture.
static bool CubeStage(IDirect3DDevice9* d, DWORD op, D3DMATRIX& matrix) {
    if ((op != D3DTOP_ADD && op != D3DTOP_MODULATE) || TS(d, 2, D3DTSS_COLOROP) != D3DTOP_DISABLE ||
        TS(d, 1, D3DTSS_TEXCOORDINDEX) != D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR ||
        TS(d, 1, D3DTSS_RESULTARG) != D3DTA_CURRENT)
        return false;
    const auto a = TS(d, 1, D3DTSS_COLORARG1), b = TS(d, 1, D3DTSS_COLORARG2);
    if (!((a == D3DTA_CURRENT && b == D3DTA_TEXTURE) || (a == D3DTA_TEXTURE && b == D3DTA_CURRENT)))
        return false;
    const auto alpha = TS(d, 1, D3DTSS_ALPHAOP);
    if (!((alpha == D3DTOP_SELECTARG1 && TS(d, 1, D3DTSS_ALPHAARG1) == D3DTA_CURRENT) ||
          (alpha == D3DTOP_SELECTARG2 && TS(d, 1, D3DTSS_ALPHAARG2) == D3DTA_CURRENT)))
        return false;
    const auto flags = TS(d, 1, D3DTSS_TEXTURETRANSFORMFLAGS);
    if (flags == D3DTTFF_DISABLE)
        matrix.m[0][0] = matrix.m[1][1] = matrix.m[2][2] = matrix.m[3][3] = 1;
    else if (flags != D3DTTFF_COUNT3 || FAILED(d->GetTransform(D3DTS_TEXTURE1, &matrix)))
        return false;
    IDirect3DBaseTexture9* env = nullptr;
    if (FAILED(d->GetTexture(1, &env)) || !env)
        return false;
    bool cube = env->GetType() == D3DRTYPE_CUBETEXTURE;
    env->Release();
    return cube;
}
