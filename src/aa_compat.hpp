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
// Consume the original field so that the following video mode stays aligned.
static size_t __cdecl ReadMSAA(void* file, void* field, size_t size) {
    using Read = size_t(__cdecl*)(void*, void*, size_t);
    const auto bytes = reinterpret_cast<Read>(0x538950)(file, field, size);
    if (size == sizeof(UINT) && bytes == size)
        *static_cast<UINT*>(field) = 1;
    return bytes;
}
// Changing even to OFF can reset a live device during menu initialization.
// The following resolution call is independent and must still run.
static int __cdecl KeepMSAAOff(UINT) {
    LockMenuMSAA();
    return 1;
}
static void InstallMSAAHooks() {
    LockMenuMSAA();
    if (sites::match(0x57CA3D, "\x8d\x87\xcc\x00\x00\x00\x6a\x04\x50\x56"))
        sites::redirect(0x57CA47, 0x538950, (void*)&ReadMSAA);
    sites::redirect(0x746350, 0x7F84F0, (void*)&SetMSAA);
    for (auto at : {0x5744FD, 0x57D162, 0x57D2A6})
        sites::redirect(at, 0x7F8A90, (void*)&KeepMSAAOff);
    for (auto at : {0x57D0EA, 0x57D11A, 0x57D136})
        sites::redirect(at, 0x7F84E0, (void*)&MenuMaxMSAA);
}
