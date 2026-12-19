#pragma once
static_assert(sizeof(void*) == 4, "GTA SA x86 only");
static void __cdecl FirstFrame();
static void RemoveWakeup() {
    if (sites::target(0x53EABA) == uintptr_t(FirstFrame))
        sites::redirect(0x53EABA, uintptr_t(FirstFrame), (void*)0x726090);
}
static void BuildingPipelines() {
    bool early = !*reinterpret_cast<void**>(0xC02C1C) && !*reinterpret_cast<void**>(0xC02C68) &&
                 !*reinterpret_cast<void**>(0xC02D24);
    constexpr char prologue[] = "\x51\x0f\xb6\x44\x24\x10\x8b\x4c\x24\x0c\x55\x56\x57\x50\x33\xf6";
    if (early && sites::match(0x5D6480, prologue) &&
        sites::match(0x5D67F3, "\x68\x80\x64\x5d\x00\x57\xe8\xe2\x0b\x18\x00")) {
        RenderCB fn = DN;
        Write((void*)0x5D67F4, &fn, 4);
    }
    if (early && sites::match(0x5D77D0, prologue) &&
        sites::match(0x5D7B0A, "\x68\xd0\x77\x5d\x00\x57\xe8\xcb\xf8\x17\x00")) {
        RenderCB fn = Plain;
        Write((void*)0x5D7B0B, &fn, 4);
    }
    bool common = false;
    if (sites::mapped(0x757875, 5) && !memcmp((void*)0x757875, commonAtomicSignature, 5)) {
        BYTE call[5] = {0xe8};
        DWORD rel = uintptr_t(&CommonAtomicBridge) - 0x75787A;
        memcpy(call + 1, &rel, 4);
        common = Write((void*)0x757875, call, 5);
    }
    if (!sites::mapped(0x858610, 4, false) || !seam_owner::install())
        Log("SeamFill unavailable: CBuilding render slot changed");
    Log("Building pipeline registration early=%d common=%d", early, common);
}
extern "C" __declspec(dllexport) void InitializeASI() {
    if (InterlockedExchange(&initialized, 1))
        return;
    RemoveWakeup();
    startTick = GetTickCount();
    wchar_t path[32768];
    DWORD len = GetModuleFileNameW(self, path, 32768);
    if (!len || len >= 32768)
        return;
    std::wstring folder(path, len);
    folder.resize(folder.find_last_of(L"\\/") + 1);
    ini = folder + L"PSXFX.SA.ini";
    logPath = folder + L"PSXFX.SA.log";
    logging = Integer(L"Logging", 0) != 0;
    if (logging) {
        FILE* f = _wfopen(logPath.c_str(), L"wb");
        if (f)
            fclose(f);
        Log("PSXFX.SA 0.41 / x86");
    }
    if (!sites::compatible()) {
        Log("Unsupported executable layout, expected GTA SA 1.0 US x86");
        return;
    }
    if (GetModuleHandleW(L"samp.dll") || GetModuleHandleW(L"mta.dll") || GetModuleHandleW(L"netc.dll")) {
        Log("Multiplayer session, skipping single-player rendering hooks");
        return;
    }
    // Export-based ASI loaders may release their own module reference.
    // The render callbacks must remain valid for the life of the process.
    HMODULE keep = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(self), &keep)) {
        Log("Could not retain module for render callbacks");
        return;
    }
    Settings();
    if (!sites::stage(0x53EABF, 0x53DF40, Scene, nextScene)) {
        Log("Main 3D render boundary missing");
        return;
    }
    bool fx = sites::stage(0x53EAD3, 0x53E170, Effects, nextEffects);
    bool hud = sites::stage(0x53EB12, 0x53E230, BeforeHUD, nextHud);
    lowBoundary = fx && InstallLowBoundary();
    if (fx)
        InstallParticleHooks();
    InstallRadar();
    InstallMSAAHooks();
    BuildingPipelines();
    InstallAtmosphere();
    InstallEarlyUI();
    Log("Scene ready. effects=%d HUD=%d RenderHeight support=%d", fx, hud, lowBoundary);
}
static constexpr uintptr_t startupSite = 0x619CF4, originalStartTarget = 0x7F2F70;
static constexpr BYTE startupSignature[] = {0xe8, 0x77, 0x92, 0x1d, 0x0,  0x83,
                                            0xc4, 0x4,  0x85, 0xc0, 0x74, 0x24};

#include "standalone_start.hpp"
static int __cdecl StartFromGame(void* openParams) {
    standalone_start::run();
    using Original = int(__cdecl*)(void* openParams);
    return reinterpret_cast<Original>(originalStartTarget)(openParams);
}
// Fallback for loaders that neither call the export nor load before RW opens.
// Forward the verified CMirrors::RenderMirrorBuffer call, then RenderScene
// is entered normally through the dispatcher installed by InitializeASI.
static void __cdecl FirstFrame() {
    RemoveWakeup();
    standalone_start::run();
    reinterpret_cast<sites::Stage>(0x726090)();
}
#include "modloader_start.hpp"
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void* reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = h;
        DisableThreadLibraryCalls(h);
        if (uintptr_t(GetModuleHandleW(nullptr)) != 0x400000)
            return TRUE;
        ml_start::arm();
        if (sites::target(0x53EABA) == 0x726090 && sites::match(0x53EAC9, "\xb9\x24\x82\xc8\x00"))
            sites::redirect(0x53EABA, 0x726090, (void*)FirstFrame);
        // Either entry point may already have passed when the host loads ASIs.
        // Both wrappers forward the original call; initialization itself is once-only.
        standalone_start::arm(reinterpret_cast<void*>(&StartFromGame));
    } else if (reason == DLL_PROCESS_DETACH && !reserved) {
        RemoveWakeup();
        ml_start::restore();
        standalone_start::restore();
    }
    return TRUE;
}
