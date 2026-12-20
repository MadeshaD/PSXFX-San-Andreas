#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace psx_ui {
// RwGlobals.curCamera -> RwCamera.frameBuffer -> RwRaster.cType (SA x86).
// ShadowCamera builds a persistent mask with one Im2D line per texel row.
inline bool cameraTexture(const unsigned char* globals) {
    if (!globals)
        return false;
    const unsigned char* camera;
    std::memcpy(&camera, globals, sizeof camera);
    if (!camera)
        return false;
    const unsigned char* raster;
    std::memcpy(&raster, camera + 0x60, sizeof raster);
    return raster && (raster[0x20] & 7) == 5;
}
struct Vertex {
    float x, y, z, rhw;
    std::uint32_t color;
    float u, v;
};
static_assert(sizeof(Vertex) == 28, "RenderWare D3D9 Im2D layout");
inline float snap(float x, float step) {
    // Keep reconstructed half-cell ties stable under float roundoff.
    return std::floor(x / step + .5f + 1.f / 16384) * step;
}
struct XY {
    double x, y;
    XY operator-(XY b) const { return {x - b.x, y - b.y}; }
    XY operator+(XY b) const { return {x + b.x, y + b.y}; }
    XY operator*(double k) const { return {x * k, y * k}; }
    double cross(XY b) const { return x * b.y - y * b.x; }
    XY snapped(float step) const { return {snap(float(x), step), snap(float(y), step)}; }
};
// GTA clips radar tiles before Im2D. Recover their four original corners from
// the affine UV mapping, snap them like any sprite and remap the clipped polygon.
inline void tileUV(const Vertex* src, Vertex* dst, int n, float step) {
    if (n < 3 || n > 16)
        return;
    auto pos = [&](int i) -> XY { return {src[i].x, src[i].y}; };
    auto uv = [&](int i) -> XY { return {src[i].u, src[i].v}; };
    XY base = uv(0);
    double det = 0;
    int a = 0, b = 0;
    for (int i = 1; i < n - 1; ++i) {
        double d = (uv(i) - base).cross(uv(i + 1) - base);
        if (std::abs(d) > std::abs(det)) {
            det = d;
            a = i;
            b = i + 1;
        }
    }
    if (!(std::abs(det) > 1e-7))
        return;
    XY s = uv(a) - base, t = uv(b) - base, l = pos(a) - pos(0), r = pos(b) - pos(0);
    XY u = (l * t.y - r * s.y) * (1 / det), v = (r * s.x - l * t.x) * (1 / det);
    XY p = pos(0) - u * base.x - v * base.y;
    XY origin = p.snapped(step), x = (p + u).snapped(step) - origin, y = (p + v).snapped(step) - origin;
    XY warp = (p + u + v).snapped(step) - origin - x - y;
    // Two Newton steps invert a nearly affine snapped quad. Reject degenerate tiles.
    XY result[16];
    for (int i = 0; i < n; ++i) {
        XY q = uv(i), point = XY{dst[i].x, dst[i].y} - origin;
        for (int j = 0; j < 2; ++j) {
            XY du = x + warp * q.y, dv = y + warp * q.x;
            double d = du.cross(dv);
            if (!(std::abs(d) > step * step))
                return;
            XY diff = point - x * q.x - y * q.y - warp * (q.x * q.y);
            q = q + XY{diff.cross(dv) / d, du.cross(diff) / d};
        }
        if (!(q.x >= -.1 && q.x <= 1.1 && q.y >= -.1 && q.y <= 1.1))
            return;
        result[i] = q;
    }
    for (int i = 0; i < n; ++i) {
        dst[i].u = std::clamp(float(result[i].x), 0.f, 1.f);
        dst[i].v = std::clamp(float(result[i].y), 0.f, 1.f);
    }
}
struct Copier {
    std::array<Vertex, 4096> buffer{};
    bool busy = false;
    template <class Draw> int DrawScaled(Vertex* source, int count, float sx, float sy, Draw draw) {
        bool changed;
        return transform(source, count, 0, sx, sy, draw, changed, false);
    }
    template <class Draw>
    int DrawCopy(Vertex* source, int count, float step, Draw draw, bool& changed, bool tile = false) {
        changed = false;
        if (!std::isfinite(step) || step < 1.f)
            return draw(source);
        return transform(source, count, step, 1, 1, draw, changed, tile);
    }

  private:
    template <class Draw>
    int transform(Vertex* source, int count, float step, float sx, float sy, Draw draw, bool& changed,
                  bool tile) {
        if (busy || !source || count <= 0 || count > 4096)
            return draw(source);
        for (int i = 0; i < count; i++)
            if (!std::isfinite(source[i].x) || !std::isfinite(source[i].y))
                return draw(source);
        busy = true;
        struct Guard {
            bool& b;
            ~Guard() { b = false; }
        } guard{busy};
        memcpy(buffer.data(), source, sizeof(Vertex) * count);
        for (int i = 0; i < count; i++) {
            buffer[i].x = step ? snap(source[i].x, step) : source[i].x * sx;
            buffer[i].y = step ? snap(source[i].y, step) : source[i].y * sy;
        }
        if (tile)
            tileUV(source, buffer.data(), count, step);
        changed = true;
        return draw(buffer.data());
    }
};
} // namespace psx_ui
