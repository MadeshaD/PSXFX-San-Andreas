#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>
namespace grading {
// Read uncompressed BGR/BGRA without loading an external image decoder.
struct Palette {
    unsigned width = 0, height = 0;
    std::vector<uint32_t> pixels;
    bool read(FILE* file) {
        uint8_t h[54];
        if (!file || fread(h, 1, sizeof(h), file) != sizeof(h))
            return false;
        auto word = [&](unsigned i) { return unsigned(h[i]) | (unsigned(h[i + 1]) << 8); };
        auto field = [&](unsigned i) { return word(i) | (word(i + 2) << 16); };
        unsigned offset = field(10), dib = field(14), bits = word(28);
        if (word(0) != 0x4d42 || dib < 40 || dib > 124 || offset < 14 + dib || offset > 1048576 ||
            word(26) != 1 || (bits != 24 && bits != 32) || field(30) != 0)
            return false;
        width = field(18);
        int32_t rows = int32_t(field(22));
        if (!width || width > 2048 || rows == 0 || rows > 2048 || rows < -2048 ||
            fseek(file, long(offset), SEEK_SET))
            return false;
        height = unsigned(rows < 0 ? -rows : rows);
        pixels.resize(width * height);
        unsigned step = bits / 8;
        std::vector<uint8_t> line((width * step + 3) & ~3u);
        for (unsigned i = 0; i < height; ++i) {
            if (fread(line.data(), 1, line.size(), file) != line.size())
                return false;
            auto dst = pixels.data() + width * (rows < 0 ? i : height - 1 - i);
            for (unsigned x = 0; x < width; ++x) {
                auto src = line.data() + x * step;
                dst[x] = 0xff000000u | (src[2] << 16) | (src[1] << 8) | src[0];
            }
        }
        return true;
    }
};
} // namespace grading
