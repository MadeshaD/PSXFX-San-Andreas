#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <sys/mman.h>
using BYTE = unsigned char;
using DWORD = uint32_t;
using UINT = unsigned;
#define __cdecl
enum {
    MEM_COMMIT = 1,
    PAGE_NOACCESS = 1,
    PAGE_GUARD = 2,
    PAGE_EXECUTE = 4,
    PAGE_EXECUTE_READ = 8,
    PAGE_EXECUTE_READWRITE = 16,
    PAGE_EXECUTE_WRITECOPY = 32
};
struct MEMORY_BASIC_INFORMATION {
    void* BaseAddress;
    void* AllocationBase;
    size_t RegionSize;
    int State, Protect;
};
static void* GetModuleHandleW(void*) {
    return (void*)0x400000;
}
static void* self = (void*)0x21300000;
size_t VirtualQuery(void* p, MEMORY_BASIC_INFORMATION* m, size_t) {
    if (uintptr_t(p) >= 0x400000 && uintptr_t(p) < 0xd00000)
        *m = {(void*)0x400000, (void*)0x400000, 0x900000, MEM_COMMIT, PAGE_EXECUTE_READ};
    else if (uintptr_t(p) == 0x20000000)
        *m = {p, p, 4096, MEM_COMMIT, PAGE_EXECUTE_READ};
    else
        return false;
    return sizeof(*m);
}
void Log(const char*, ...) {
}
bool Write(void* p, const void* v, size_t n) {
    memcpy(p, v, n);
    return true;
}
#include "../src/hook_sites.hpp"
#include "../src/aa_compat.hpp"
static bool enabled = true, uiSnap = true, failed, lowActive, inScene, inEffects, buildingDepth, internalDraw,
            inRadar;
static unsigned frame, sceneThread = 1, uiSnapHeight = 272;
static DWORD GetCurrentThreadId() {
    return 1;
}
static DWORD GetTickCount() {
    return 1;
}
static bool LowScale(float&, float&) {
    return false;
}
static void Poll() {
}
#include "../src/ui_snap.hpp"

static void shadowRows() {
    BYTE globals[80]{}, camera[0x68]{}, raster[0x21]{};
    auto cam = camera;
    auto target = raster;
    auto rw = globals;
    memcpy((void*)0xc97b24, &rw, sizeof rw);
    memcpy(globals, &cam, sizeof cam);
    memcpy(camera + 0x60, &target, sizeof target);
    InstallRadar();
    InstallUIRenderer();
    static float row;
    uiOriginalLine = [](UIVertex* v, int n, int a, int b) {
        assert(n == 2 && a == 0 && b == 1 && v[a].y == v[b].y);
        row = v[a].y;
        return 7;
    };
    for (int h : {720, 1080, 1440, 2160}) {
        *(int*)0xc17048 = h;
        for (int type : {2, 5, 0x85, 2}) {
            raster[0x20] = type;
            for (bool on : {true, false, true}) {
                enabled = on;
                int distinct = 0;
                float last = -1;
                for (int y = 0; y < 64; y++) {
                    UIVertex v[2]{};
                    v[1].x = 63;
                    v[0].y = v[1].y = float(y);
                    assert(UILines(v, 2, 0, 1) == 7);
                    if (type != 2 || !on)
                        assert(row == y);
                    distinct += last != row;
                    last = row;
                }
                if (h == 1080 && on)
                    printf("Im2D raster %d: %d/64 rows\n", type, distinct);
                assert(type == 2 && on ? distinct < 64 : distinct == 64);
            }
        }
    }
    memset((void*)0xc97b24, 0, sizeof rw);
}
static void call(uintptr_t at, DWORD to) {
    *(BYTE*)at = 0xe8;
    uint32_t rel = to - at - 5;
    memcpy((void*)(at + 1), &rel, 4);
}
int main() {
    void* p = mmap((void*)0x400000, 0x900000, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(p == (void*)0x400000);
    assert(!sites::compatible());
    memcpy((void*)0x53eac9, "\xb9\x24\x82\xc8\x00", 5);
    memcpy((void*)0x53ead8, "\xa1\xb8\xf0\xb6\x00\x85\xc0", 7);
    memcpy((void*)0x53e193, "\xa1\x7c\xf9\xb6\x00\x6a\x00\x50\xb9\x00\xae\xa9\x00", 13);
    memcpy((void*)0x7fa325, "\x8b\x54\x24\x18\xa1\x28\x7c\xc9\x00", 9);
    assert(sites::compatible());
    *(BYTE*)0x53eac9 = 0;
    assert(!sites::compatible());
    *(BYTE*)0x53eac9 = 0xb9;
    *((BYTE*)p + 0x100) = 8;
    assert(sites::compatible());
    call(0x53eabf, 0x20000000);
    sites::Stage next = nullptr;
    assert(sites::stage(0x53eabf, 0x53df40, (sites::Stage)0x21300000, next));
    assert(uintptr_t(next) == 0x20000000 && sites::target(0x53eabf) == 0x21300000);
    call(0x53eabf, 0x600000);
    assert(!sites::stage(0x53eabf, 0x53df40, (sites::Stage)0x21300000, next));
    assert(sites::target(0x53eabf) == 0x600000);
    memcpy((void*)0x57ca3d, "\x8d\x87\xcc\x00\x00\x00\x6a\x04\x50\x56", 10);
    call(0x57ca47, 0x538950);
    for (auto at : {0x5744fd, 0x57d162, 0x57d2a6})
        call(at, 0x7f8a90);
    call(0x574509, 0x745c70);
    call(0x746350, 0x7f84f0);
    call(0x57d11a, 0x600000);
    call(0x57d136, 0x7f84e0);
    *(UINT*)0xba6810 = 4;
    *(UINT*)0xba6814 = 8;
    InstallMSAAHooks();
    assert(*(UINT*)0xba6810 == 1 && *(UINT*)0xba6814 == 1 && MenuMaxMSAA() == 1);
    assert(sites::target(0x746350) == uint32_t(uintptr_t(SetMSAA)));
    assert(sites::target(0x57d11a) == 0x600000);
    assert(sites::target(0x57d136) == uint32_t(uintptr_t(MenuMaxMSAA)));
    assert(sites::target(0x57ca47) == uint32_t(uintptr_t(ReadMSAA)));
    for (auto at : {0x5744fd, 0x57d162, 0x57d2a6})
        assert(sites::target(at) == uint32_t(uintptr_t(KeepMSAAOff)));
    assert(sites::target(0x574509) == 0x745c70);
    for (UINT level : {1u, 2u, 4u, 8u}) {
        *(UINT*)0xba6810 = *(UINT*)0xba6814 = level;
        *(UINT*)0xba681c = 17;
        assert(KeepMSAAOff(level) == 1);
        assert(*(UINT*)0xba6810 == 1 && *(UINT*)0xba6814 == 1 && *(UINT*)0xba681c == 17);
    }
    shadowRows();
    munmap(p, 0x900000);
    puts("PASS: layout detection, foreign callbacks, modified calls, applied/pending MSAA");
}
