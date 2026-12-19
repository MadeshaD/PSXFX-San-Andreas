#include <algorithm>
#include "../src/particle_frames.hpp"
#include <cassert>
#include <cstdio>
using namespace particles;
int main() {
    for (unsigned hz : {30u, 60u, 144u, 240u})
        for (unsigned fps : {1u, 15u, 24u, 30u, 120u}) {
            Frames f;
            unsigned updated = 0;
            for (unsigned i = 0; i < 2 * hz; ++i) {
                f.begin(UINT32_MAX - 512 + i * 1000 / hz, fps);
                Triangle t{};
                t.colors[0] = i;
                t.positions[0].x = float(i);
                f.sample(t, 0, 4, 0, 7, float(i), {}, nullptr);
                if (t.colors[0] == i)
                    ++updated;
                assert(t.positions[0].x == t.colors[0]);
            }
            assert(updated == 2 * std::min(fps, hz));
        }
    Frames f;
    Matrix m{};
    m.rows[0][0] = m.rows[1][1] = m.rows[2][2] = 1;
    f.begin(0, 15);
    for (unsigned k = 0; k < 2; k++) {
        Triangle t{};
        t.positions[0] = {2, 1, 1};
        t.colors[0] = 50 + k;
        t.uv[0] = .5f;
        f.sample(t, k, 12, 101, 7, 1, {2, 0, 0}, &m);
    }
    m.rows[0][0] = 0;
    m.rows[0][1] = 1;
    m.rows[1][0] = -1;
    m.rows[1][1] = 0;
    for (unsigned i = 1; i <= 6; ++i) {
        f.begin(i * 10, 15);
        m.rows[3][0] = float(i);
        Triangle other{};
        f.sample(other, 0, 28, 101, 7, 1, {}, &m);
        for (unsigned k = 0; k < 2; k++) {
            Triangle t{};
            f.sample(t, k, 12, 101, 7, 2, {5, 0, 0}, &m);
            assert(t.colors[0] == 50 + k && t.uv[0] == .5f);
            assert(t.positions[0].x == i && t.positions[0].y == 3 && t.positions[0].z == 1);
        }
    }
    Triangle fresh{};
    f.sample(fresh, 0, 12, 101, 7, 0, {}, &m);
    assert(!fresh.colors[0]);
    f.begin(70, 15);
    f.sample(fresh, 1, 12, 101, 7, 3, {}, &m);
    assert(!fresh.colors[0]);
    f.begin(80, 0);
    f.clear();
    puts("PASS: frame cadence, moving and rotating emitter, animation hold, particle reuse and reordering");
}
