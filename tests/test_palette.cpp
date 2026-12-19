#include "../src/palette_bmp.hpp"
#include <cassert>
int main() {
    unsigned char bmp[70] = {'B', 'M', 70};
    bmp[10] = 54;
    bmp[14] = 40;
    bmp[18] = 2;
    bmp[22] = 2;
    bmp[26] = 1;
    bmp[28] = 24;
    bmp[54] = 255;
    bmp[56] = 9;
    bmp[63] = 55;
    grading::Palette p;
    auto read = [&](size_t n) {
        auto* f = tmpfile();
        assert(f);
        assert(fwrite(bmp, 1, n, f) == n);
        rewind(f);
        bool ok = p.read(f);
        fclose(f);
        return ok;
    };
    assert(!read(60) && read(70));
    assert(p.pixels[2] == 0xff0900ff && p.pixels[0] == 0xff003700);
    bmp[22] = 254;
    bmp[23] = bmp[24] = bmp[25] = 255;
    assert(read(70) && p.pixels[0] == 0xff0900ff);
    bmp[30] = 1;
    assert(!read(70));
    bmp[30] = 0;
    bmp[18] = 0;
    assert(!read(70));
    puts("PASS: palette orientation, width padding, invalid/truncated BMP");
}
