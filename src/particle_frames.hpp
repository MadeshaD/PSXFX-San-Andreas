#pragma once
#include <cstdint>
struct SampleClock {
    unsigned phase = 0, rate = 0;
    uint32_t last = 0;
    bool due(uint32_t now, unsigned fps) {
        const uint32_t dt = now - last;
        last = now;
        phase = (!fps || rate != fps || dt >= 1000) ? 1000 + (fps ? fps - 1 : 0) : phase + dt * fps;
        rate = fps;
        if (phase < 1000)
            return false;
        phase %= 1000;
        return true;
    }
};
#include <memory>
namespace particles {
struct Point {
    float x, y, z;
};
struct Matrix {
    float rows[4][4];
    Point world(Point p) const {
        auto component = [&](unsigned i) {
            return p.x * rows[0][i] + p.y * rows[1][i] + p.z * rows[2][i] + rows[3][i];
        };
        return {component(0), component(1), component(2)};
    }
};
// The two emitter paths each submit two triangles with 27 stack arguments.
struct Triangle {
    Point positions[3];
    float uv[6];
    uint32_t colors[12];
};
static_assert(sizeof(Triangle) == 108);
class Frames {
    struct Entry {
        uintptr_t id, owner;
        uint32_t stamp, mask;
        float age;
        Point local, anchor;
        Triangle triangles[2];
        uintptr_t raster[2];
    };
    static constexpr unsigned capacity = 4096;
    std::unique_ptr<Entry[]> entries;
    SampleClock clock;
    uint32_t stamp = 0;

  public:
    void clear() { *this = Frames{}; }
    void begin(uint32_t now, unsigned fps) {
        if (!fps) {
            clear();
            return;
        }
        if (!entries)
            entries.reset(new (std::nothrow) Entry[capacity]{});
        if (clock.due(now, fps))
            ++stamp;
    }
    void sample(Triangle& tri, unsigned half, uintptr_t id, uintptr_t owner, uintptr_t raster, float age,
                Point local, const Matrix* matrix) {
        if (!entries || !id)
            return;
        unsigned index = (uint32_t(id >> 2) * 2654435761u) >> 20;
        Entry* slot = nullptr;
        for (unsigned probe = 0; probe < 8; ++probe) {
            auto& candidate = entries[(index + probe) & (capacity - 1)];
            if (candidate.stamp != stamp || candidate.id == id) {
                slot = &candidate;
                break;
            }
        }
        if (!slot)
            return;
        auto& e = *slot;
        if (e.stamp != stamp || e.id != id || e.owner != owner || age < e.age) {
            e.id = id;
            e.owner = owner;
            e.stamp = stamp;
            e.mask = 0;
            e.local = local;
            e.anchor = matrix ? matrix->world(local) : Point{};
        }
        e.age = age;
        if (!(e.mask & (1u << half)) || e.raster[half] != raster) {
            e.triangles[half] = tri;
            e.raster[half] = raster;
            e.mask |= 1u << half;
            return;
        }
        tri = e.triangles[half];
        if (matrix) {
            auto center = matrix->world(e.local);
            for (auto& p : tri.positions) {
                p.x += center.x - e.anchor.x;
                p.y += center.y - e.anchor.y;
                p.z += center.z - e.anchor.z;
            }
        }
    }
};
} // namespace particles
