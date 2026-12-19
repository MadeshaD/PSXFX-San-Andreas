#include "reflection.hpp"
struct Saved {
    D3DMATRIX stitchW{}, stitchV{}, stitchP{};
    float marginX = 0, marginY = 0;
    bool stitchCandidate = false, stitchColors = false, stitchNormals = false;
    IDirect3DDevice9* d;
    float vs[78][4], ps[5][4];
    DWORD fog = 0;
    UINT restored = 0;
    explicit Saved(IDirect3DDevice9* dev) : d(dev) {}
    ~Saved() {
        if (!restored)
            return;
        d->SetVertexShader(nullptr);
        d->SetPixelShader(nullptr);
        d->SetVertexShaderConstantF(0, vs[0], restored);
        d->SetPixelShaderConstantF(0, ps[0], 5);
        if (fog)
            d->SetRenderState(D3DRS_FOGENABLE, fog);
    }
};
static bool Prepare(IDirect3DDevice9* d, Saved& saved, const VertexLayout& layout,
                    const TextureOverride& texture) {
    if (!layout.position || layout.skin || !(buildingDepth || (extendGeometry && inScene)))
        return false;

    const auto stage1 = TS(d, 1, D3DTSS_COLOROP);
    const bool cube = stage1 != D3DTOP_DISABLE;
    D3DMATRIX envMatrix{};
    if (cube && (!layout.normal || !layout.uv || !cubePS || !CubeStage(d, stage1, envMatrix)))
        return false;
    auto diffuseOnly = [&](D3DTEXTURESTAGESTATETYPE op, D3DTEXTURESTAGESTATETYPE a,
                           D3DTEXTURESTAGESTATETYPE b) {
        DWORD v = TS(d, 0, op);
        return (v == D3DTOP_SELECTARG1 && TS(d, 0, a) == D3DTA_DIFFUSE) ||
               (v == D3DTOP_SELECTARG2 && TS(d, 0, b) == D3DTA_DIFFUSE);
    };
    bool colorOnly = diffuseOnly(D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2) &&
                     diffuseOnly(D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2);
    if (cube && colorOnly)
        return false;
    if (!colorOnly && (!layout.uv || !texture.eligible || !SimpleStage(d)))
        return false;
    if (RS(d, D3DRS_SPECULARENABLE) || RS(d, D3DRS_CLIPPLANEENABLE) ||
        RS(d, D3DRS_VERTEXBLEND) != D3DVBF_DISABLE || RS(d, D3DRS_INDEXEDVERTEXBLENDENABLE))
        return false;
    bool uv = layout.uv, color = layout.color, normal = layout.normal;
    auto* shader = cube ? cubeVS[color ? 0 : 1] : vertex[(normal ? 1 : 0) + (color ? 0 : 2) + (uv ? 0 : 4)];
    if (!shader || !pixel)
        return false;
    D3DMATRIX w, v, p;
    if (FAILED(d->GetTransform(D3DTS_WORLD, &w)) || FAILED(d->GetTransform(D3DTS_VIEW, &v)) ||
        FAILED(d->GetTransform(D3DTS_PROJECTION, &p)))
        return false;
    float constants[78][4]{};
    const D3DMATRIX wvp = Mul(Mul(w, v), p);
    memcpy(constants, wvp.m, 64);
    memcpy(constants + 4, w.m, 64);
    memcpy(constants + 42, v.m, 64);
    const float amount = SnapAmount();
    constants[12][2] = amount;
    ViewGrid grid;
    const bool viewMode = viewSnap && amount > 0 && grid.init(p, amount, viewResolution);
    if (viewMode) {
        constants[47][2] = 1.f;
        memcpy(constants[48], grid.c, sizeof(grid.c));
    } else if (amount > 0) {
        D3DVIEWPORT9 vp;
        if (FAILED(d->GetViewport(&vp)) || !vp.Width || !vp.Height)
            return false;
        float vh = (float)std::min(height, (int)vp.Height);
        constants[12][0] = std::max(1.f, floorf(vh * vp.Width / vp.Height + 0.5f));
        constants[12][1] = vh;
    }
    const bool lighting = RS(d, D3DRS_LIGHTING) != 0;
    if (normal && (lighting || cube)) {
        D3DMATRIX n;
        if (!NormalMatrix(w, n))
            return false;
        memcpy(constants + 8, n.m, 64);
    }
    constants[17][3] = lighting ? 1.f : 0.f;
    if (lighting) {
        D3DMATERIAL9 mat;
        if (FAILED(d->GetMaterial(&mat)))
            return false;
        memcpy(constants + 13, &mat.Diffuse, 16);
        memcpy(constants + 14, &mat.Ambient, 16);
        memcpy(constants + 15, &mat.Emissive, 16);
        Color(RS(d, D3DRS_AMBIENT), constants[16]);
        D3DRENDERSTATETYPE sources[] = {D3DRS_DIFFUSEMATERIALSOURCE, D3DRS_AMBIENTMATERIALSOURCE,
                                        D3DRS_EMISSIVEMATERIALSOURCE};
        const bool vertexColor = RS(d, D3DRS_COLORVERTEX) != 0;
        for (int k = 0; k < 3; k++) {
            DWORD s = vertexColor ? RS(d, sources[k]) : (DWORD)D3DMCS_MATERIAL;
            if (s > D3DMCS_COLOR1)
                return false;
            constants[17][k] = (float)s;
        }
        for (int k = 0; k < 8; k++) {
            BOOL on = FALSE;
            if (FAILED(d->GetLightEnable(k, &on)) || !on)
                continue;
            D3DLIGHT9 light;
            if (FAILED(d->GetLight(k, &light)))
                return false;
            constants[12][3] = float(k + 1);
            if (light.Type != D3DLIGHT_DIRECTIONAL) {
                if (light.Type != D3DLIGHT_POINT && light.Type != D3DLIGHT_SPOT)
                    return false;
                constants[18 + k][3] = light.Range;
                constants[34 + k][3] = light.Type == D3DLIGHT_POINT ? 1.f : 2.f;
                memcpy(constants + 50 + k, &light.Position, 12);
                memcpy(constants + 58 + k, &light.Attenuation0, 12);
                constants[58 + k][3] = light.Falloff;
                if (light.Type == D3DLIGHT_SPOT) {
                    float outer = std::cos(light.Phi * .5f);
                    constants[66 + k][0] = outer;
                    constants[66 + k][1] = 1.f / std::max(1e-6f, std::cos(light.Theta * .5f) - outer);
                }
            }
            memcpy(constants + 18 + k, &light.Direction, 12);
            memcpy(constants + 26 + k, &light.Diffuse, 16);
            memcpy(constants + 34 + k, &light.Ambient, 12);
        }
    }
    float pc[5][4]{};
    if (!ShaderFog(d, pc, saved.fog, true))
        return false;
    MaterialPixels(pc, texture, colorOnly);
    UINT count = constants[12][3] > 0 ? 74 : (viewMode ? 50 : 48);
    if (cube) {
        memcpy(constants + 74, envMatrix.m, 64);
        count = 78;
        pc[4][1] = stage1 == D3DTOP_ADD ? -1.f : 0.f;
        constants[47][3] = maxTexels > 0 ? pc[3][0] : 0.f;
    }
    if (FAILED(d->GetVertexShaderConstantF(0, saved.vs[0], count)) ||
        FAILED(d->GetPixelShaderConstantF(0, saved.ps[0], 5)))
        return false;
    saved.restored = count;
    if (FAILED(d->SetVertexShader(shader)) || FAILED(d->SetPixelShader(cube ? cubePS : pixel)) ||
        FAILED(d->SetVertexShaderConstantF(0, constants[0], count)) ||
        FAILED(d->SetPixelShaderConstantF(0, pc[0], 5)) ||
        (saved.fog && FAILED(d->SetRenderState(D3DRS_FOGENABLE, FALSE))))
        return false;
    if (!cube && SeamsEnabled() && !colorOnly && buildingScope.entry) {
        saved.marginX = viewMode ? grid.margin(0) : 2.f / std::max(1.f, constants[12][0]);
        saved.marginY = viewMode ? grid.margin(1) : 2.f / constants[12][1];
        saved.stitchCandidate = true;
        saved.stitchColors = color;
        saved.stitchNormals = normal;
        saved.stitchW = w;
        saved.stitchV = v;
        saved.stitchP = p;
    }
    return true;
}
