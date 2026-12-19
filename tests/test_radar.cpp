#include "../src/ui_snap_math.hpp"
#include <cassert>
#include <cstdio>
using namespace psx_ui;
int main() {
    Copier copy;
    for (float step : {1.f, 2.f, 4.f, 1080.f / 272}) {
        for (int i = 0; i < 720; ++i) {
            double angle = i * .00872664626;
            XY x{480 * cos(angle), 480 * sin(angle)}, y{-x.y, x.x}, o{125.3 + i * .2, 91.87};
            Vertex v[4]{};
            XY coords[] = {{.13, .14}, {.61, .14}, {.61, .78}, {.13, .78}};
            for (int k = 0; k < 4; ++k) {
                XY p = o + x * coords[k].x + y * coords[k].y;
                v[k].x = p.x;
                v[k].y = p.y;
                v[k].u = coords[k].x;
                v[k].v = coords[k].y;
            }
            bool changed;
            copy.DrawCopy(
                v, 4, step,
                [&](Vertex* q) {
                    for (int k = 0; k < 4; ++k) {
                        assert(q[k].x == snap(v[k].x, step) && q[k].y == snap(v[k].y, step));
                        double a = q[k].u, b = q[k].v;
                        XY p = o.snapped(step) * ((1 - a) * (1 - b)) + (o + x).snapped(step) * (a * (1 - b)) +
                               (o + y).snapped(step) * ((1 - a) * b) + (o + x + y).snapped(step) * (a * b);
                        assert(std::abs(p.x - q[k].x) < .001 && std::abs(p.y - q[k].y) < .001);
                    }
                    return 0;
                },
                changed, true);
            assert(changed);
        }
    }
    puts("PASS: clipped map uses the shared sprite lattice across rotations and non-integral scales");
}
