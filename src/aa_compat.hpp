#pragma once
// GTA represents OFF as 1 in the menu and RW. D3D9 uses 0.
static void LockMenuMSAA() {
    auto& applied = *reinterpret_cast<UINT*>(0xBA6810);
    auto& pending = *reinterpret_cast<UINT*>(0xBA6814);
    if (applied != 1)
        applied = 1;
    if (pending != 1)
        pending = 1;
}
static UINT __cdecl MenuMaxMSAA() {
    return 1;
}
static void __cdecl SetMSAA(UINT) {
    LockMenuMSAA();
    ((void(__cdecl*)(UINT))0x7F84F0)(1);
}
static int __cdecl ChangeMSAA(UINT) {
    LockMenuMSAA();
    return ((int(__cdecl*)(UINT))0x7F8A90)(1);
}
static void InstallMSAAHooks() {
    LockMenuMSAA();
    sites::redirect(0x746350, 0x7F84F0, (void*)&SetMSAA);
    for (auto at : {0x5744FD, 0x57D162, 0x57D2A6})
        sites::redirect(at, 0x7F8A90, (void*)&ChangeMSAA);
    for (auto at : {0x57D0EA, 0x57D11A, 0x57D136})
        sites::redirect(at, 0x7F84E0, (void*)&MenuMaxMSAA);
}
