static D3DMATRIX Mul(const D3DMATRIX& a, const D3DMATRIX& b) {
    D3DMATRIX r{};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++)
                r.m[i][j] += a.m[i][k] * b.m[k][j];
    return r;
}
static bool NormalMatrix(const D3DMATRIX& w, D3DMATRIX& n) {
    const float a = w.m[0][0], b = w.m[0][1], c = w.m[0][2], d = w.m[1][0], e = w.m[1][1], f = w.m[1][2],
                g = w.m[2][0], h = w.m[2][1], i = w.m[2][2];
    float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (fabsf(det) < 1e-12f)
        return false;
    n = {};
    n.m[0][0] = (e * i - f * h) / det;
    n.m[0][1] = (f * g - d * i) / det;
    n.m[0][2] = (d * h - e * g) / det;
    n.m[1][0] = (c * h - b * i) / det;
    n.m[1][1] = (a * i - c * g) / det;
    n.m[1][2] = (b * g - a * h) / det;
    n.m[2][0] = (b * f - c * e) / det;
    n.m[2][1] = (c * d - a * f) / det;
    n.m[2][2] = (a * e - b * d) / det;
    n.m[3][3] = 1;
    return true;
}
// Choose an independent UV grid for each texture axis, including non-square textures.
static float UVGrid(UINT extent) {
    if (uvSteps <= 0 || uvMinTexels <= 0)
        return uvSteps;
    return std::min(uvSteps, std::max(1.f, std::floor(float(extent) / uvMinTexels)));
}
static DWORD RS(IDirect3DDevice9* d, D3DRENDERSTATETYPE s) {
    DWORD v = 0;
    d->GetRenderState(s, &v);
    return v;
}
static DWORD TS(IDirect3DDevice9* d, DWORD stage, D3DTEXTURESTAGESTATETYPE s) {
    DWORD v = 0;
    d->GetTextureStageState(stage, s, &v);
    return v;
}
static float FloatState(DWORD v) {
    float f;
    memcpy(&f, &v, 4);
    return f;
}
static void Color(DWORD c, float* out) {
    out[0] = ((c >> 16) & 255) / 255.f;
    out[1] = ((c >> 8) & 255) / 255.f;
    out[2] = (c & 255) / 255.f;
    out[3] = ((c >> 24) & 255) / 255.f;
}
#include "mesh_material.hpp"
