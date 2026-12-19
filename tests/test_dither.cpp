#include "../src/dither.hpp"
#include <cassert>
#include <cstdio>
int main() {
    grading::Settings s;
    int rgb[] = {0, 0, 0};
    s.set(1, 5, rgb);
    const int ps1[] = {-4, 0, -3, 1, 2, -2, 3, -1, -3, 1, -4, 0, 3, -1, 2, -2};
    for (int i = 0; i < 16; ++i)
        assert(s.rows[i] * 8 - 4 == ps1[i]);
    assert(s.levels[0] == 31 && s.levels[1] == 31 && s.levels[2] == 31);
    rgb[0] = 6;
    rgb[1] = 0;
    rgb[2] = 9;
    for (int k = -1; k <= 12; ++k) {
        s.set(k, 4, rgb);
        assert(s.levels[0] == 63 && s.levels[1] == 15 && s.levels[2] == 255);
        for (auto x : s.rows)
            assert(x >= 0 && x <= 1);
    }
    puts("PASS: PS1 4x4 signed thresholds, channel defaults and limits");
}
