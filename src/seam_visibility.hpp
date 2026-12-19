#pragma once
namespace stitch {
struct Clip {
    float x, y, z, w;
};
// Both grids preserve clip depth. Margins are in normalized screen coordinates.
inline unsigned clipMask(Clip p, float marginX, float marginY) {
    if (!(p.w > 0.f))
        return 0;
    float slack = .0001f * (1.f + p.w);
    float x = p.w + slack + marginX * p.w;
    float y = p.w + slack + marginY * p.w;
    return (p.x < -x ? 1u : 0u) | (p.x > x ? 2u : 0u) | (p.y < -y ? 4u : 0u) | (p.y > y ? 8u : 0u) |
           (p.z < -slack ? 16u : 0u) | (p.z > p.w + slack ? 32u : 0u);
}
} // namespace stitch
