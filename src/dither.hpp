#pragma once
#include <algorithm>
namespace grading {
// All rows are in raster order. Negative PS1 values are signed offsets
// in the 8-bit input domain, encoded here with a +4 bias and doubled.
constexpr unsigned patterns[][16] = {{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5},
                                     {0, 8, 2, 10, 12, 4, 14, 6, 2, 10, 0, 8, 14, 6, 12, 4},
                                     {0, 16, 0, 16, 16, 0, 16, 0, 0, 16, 0, 16, 16, 0, 16, 0},
                                     {16, 0, 0, 16, 0, 16, 16, 0, 0, 16, 16, 0, 16, 0, 0, 16},
                                     {0, 8, 0, 8, 12, 4, 12, 4, 0, 8, 0, 8, 12, 4, 12, 4},
                                     {8, 0, 0, 8, 0, 16, 16, 0, 0, 16, 16, 0, 8, 0, 0, 8},
                                     {0, 4, 8, 12, 0, 4, 8, 12, 0, 4, 8, 12, 0, 4, 8, 12},
                                     {0, 0, 0, 0, 8, 8, 8, 8, 15, 15, 15, 15, 8, 8, 8, 8},
                                     {3, 6, 9, 12, 6, 9, 12, 3, 9, 12, 3, 6, 12, 3, 6, 9},
                                     {13, 10, 11, 14, 6, 1, 2, 7, 5, 0, 3, 8, 12, 9, 4, 15},
                                     {10, 70, 30, 90, 50, 20, 80, 40, 90, 30, 70, 10, 40, 80, 20, 50},
                                     {23, 20, 60, 20, 20, 43, 20, 77, 88, 20, 87, 20, 20, 46, 20, 0}};
constexpr int lastPattern = int(sizeof(patterns) / sizeof(patterns[0])) - 1;
struct Settings {
    float rows[16]{};
    float levels[3]{};
    void set(int type, int bits, const int (&channels)[3], bool additive = true) {
        type = std::clamp(type, 0, lastPattern);
        // Center the additive noise. Binary modes use the unmodified matrix.
        const float offset = !additive ? 0.f : (type == 0 || type == 9 ? .5f : type == 4 ? 2.f : 0.f);
        for (unsigned k = 0; k < 16; k++) {
            rows[k] = (patterns[type][k] + offset) / (type >= 10 ? 100.f : 16.f);
        }
        for (unsigned k = 0; k < 3; k++)
            levels[k] = float((1 << std::clamp(channels[k] ? channels[k] : bits, 1, 8)) - 1);
    }
};
} // namespace grading
