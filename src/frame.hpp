static void Poll() {
    LockMenuMSAA();
    DWORD now = GetTickCount();
    static bool toggleDown = false, reloadDown = false;
    bool toggle = (GetAsyncKeyState(toggleKey) & 0x8000) != 0;
    bool reload = (GetAsyncKeyState(reloadKey) & 0x8000) != 0;
    if (toggle && !toggleDown) {
        enabled = !enabled;
        particleFrames.clear();
        Log("Enabled=%d", enabled);
    }
    if (reload && !reloadDown) {
        Settings();
        Log("Settings reloaded");
        toggle = (GetAsyncKeyState(toggleKey) & 0x8000) != 0;
        reload = (GetAsyncKeyState(reloadKey) & 0x8000) != 0;
    }
    toggleDown = toggle;
    reloadDown = reload;
    if (now - lastReport > 10000) {
        lastReport = now;
        seam_profile::report();
        material_pass::report();
    }
}
static sites::Stage nextScene = nullptr, nextEffects = nullptr, nextHud = nullptr;
static void __cdecl Scene() {
    Poll();
    ++frame;
    sceneThread = GetCurrentThreadId();
    auto* d = *(IDirect3DDevice9**)0xC97C28;
    if (!d || failed || !AttachDevice(d) || !enabled) {
        nextScene();
        return;
    }
    UpdateWeatherFog();
    if (SeamsEnabled())
        stitching::beginFrame();
    if (lowBoundary)
        LowBegin(d);
    inScene = true;
    nextScene();
    inScene = false;
}
static uint32_t DisplayTime() {
    static const LONGLONG hz = []() {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }();
    LARGE_INTEGER t{};
    if (!hz || !QueryPerformanceCounter(&t))
        return GetTickCount();
    return uint32_t((t.QuadPart / hz) * 1000 + (t.QuadPart % hz) * 1000 / hz);
}
static void __cdecl Effects() {
    const bool active = enabled && !failed && device && device == *(IDirect3DDevice9**)0xC97C28;
    lastEmitter = nullptr;
    if (active && effectsFPS)
        particleFrames.begin(DisplayTime(), effectsFPS);
    inEffects = active;
    nextEffects();
    inEffects = false;
    if (active)
        LowEnd(device);
}
static void __cdecl BeforeHUD() {
    if (device && device == *(IDirect3DDevice9**)0xC97C28) {
        LowEnd(device);
        if (enabled && !failed && postEnabled)
            PostProcess(device);
    }
    nextHud();
}
#include "seam_owner.hpp"
static void Building(RenderCB original, void* entry, void* object, unsigned char type, unsigned int flags) {
    auto* d = *(IDirect3DDevice9**)0xC97C28;
    if (enabled && !failed && d && d == device && sceneThread == GetCurrentThreadId()) {
        buildingDepth++;
        const auto previous = buildingScope;
        const auto prevStitch = stitching::scope;
        const bool buildingPipe = original == (RenderCB)0x5D6480 || original == (RenderCB)0x5D77D0;
        const bool defaultPrelit = original == (RenderCB)0x756DF0 && (flags & 8);
        if (SeamsEnabled() && type == 1 && (buildingPipe || defaultPrelit) &&
            seam_owner::owns(static_cast<const BYTE*>(object)))
            buildingScope = {(const BYTE*)entry, 0};
        else
            buildingScope = {};
        stitching::scope = seamFill && buildingScope.entry && type == 1
                               ? stitching::Scope{(const BYTE*)object, (const BYTE*)entry}
                               : stitching::Scope{};
        original(entry, object, type, flags);
        stitching::scope = prevStitch;
        buildingScope = previous;
        buildingDepth--;
    } else
        original(entry, object, type, flags);
}
static void __cdecl DN(void* a, void* b, unsigned char c, unsigned int d) {
    Building((RenderCB)0x5D6480, a, b, c, d);
}
static void __cdecl Plain(void* a, void* b, unsigned char c, unsigned int d) {
    Building((RenderCB)0x5D77D0, a, b, c, d);
}
#include "common_atomic.hpp"
