#pragma once
// Only a perspective camera with the RenderWare projection layout can
// reconstruct view XYZ from the final position, including skinned vertices.
struct ViewGrid {
    float c[2][4]{};
    float margin(int axis) const { return c[0][axis]; }
    bool init(const D3DMATRIX& p, float amount, int steps) {
        if (p.m[2][3] != 1 || p.m[3][3] != 0 || p.m[0][1] || p.m[1][0] || p.m[0][2] || p.m[1][2] ||
            p.m[0][3] || p.m[1][3] || p.m[3][0] || p.m[3][1] || std::abs(p.m[0][0]) < 1e-6f ||
            std::abs(p.m[1][1]) < 1e-6f)
            return false;
        // Four vertical cells per resolution unit. Camera X/Y pitch grows
        // with depth, keeping a square projected cell through FOV changes.
        c[0][1] = .5f / steps;
        c[0][0] = c[0][1] * std::abs(p.m[0][0] / p.m[1][1]);
        c[1][0] = p.m[2][0];
        c[1][1] = p.m[2][1];
        c[1][2] = amount;
        c[1][3] = 1.f / 1024;
        return true;
    }
};
