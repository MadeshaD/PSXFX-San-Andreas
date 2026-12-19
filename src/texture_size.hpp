#pragma once
#include <algorithm>
struct TextureSize {
    unsigned w = 0, h = 0, level = 0;
    explicit operator bool() const { return level != 0; }
};
inline TextureSize ReducedSize(unsigned w, unsigned h, unsigned limit) {
    if (!limit || !w || !h || std::max(w, h) <= limit)
        return {};
    unsigned level = 0;
    do {
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
        ++level;
    } while (std::max(w, h) > limit);
    return {w, h, level};
}
