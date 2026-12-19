#pragma once
namespace sites {
// GTA 1.0 US keeps RenderWare code and globals at fixed virtual addresses.
// Verify independent anchors and the individual call operands in memory.
static bool mapped(uintptr_t addr, size_t size, bool code = true) {
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery((void*)addr, &region, sizeof(region)) || region.State != MEM_COMMIT ||
        region.AllocationBase != GetModuleHandleW(nullptr) ||
        (region.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
        addr + size > uintptr_t(region.BaseAddress) + region.RegionSize)
        return false;
    return !code || (region.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
template <size_t N> static bool match(uintptr_t addr, const char (&bytes)[N]) {
    return mapped(addr, N - 1) && !memcmp((const void*)addr, bytes, N - 1);
}
static bool compatible() {
    if (uintptr_t(GetModuleHandleW(nullptr)) != 0x400000)
        return false;
    const int score = match(0x53eac9, "\xb9\x24\x82\xc8\x00") +
                      match(0x53ead8, "\xa1\xb8\xf0\xb6\x00\x85\xc0") +
                      match(0x53e193, "\xa1\x7c\xf9\xb6\x00\x6a\x00\x50\xb9\x00\xae\xa9\x00") +
                      match(0x7fa325, "\x8b\x54\x24\x18\xa1\x28\x7c\xc9\x00") +
                      match(0x746349, "\x8b\x15\x10\x68\xba\x00\x52");
    if (score < 4)
        return false;
    for (auto at : {0x8e2430, 0xa9ae64, 0xa9b0c8, 0xb76870, 0xba6810, 0xc02c1c, 0xc02c68, 0xc02d24, 0xc17048,
                    0xc8130c, 0xc886b4, 0xc97b24, 0xc97c28})
        if (!mapped(at, 32, false))
            return false;
    return true;
}
static uintptr_t target(uintptr_t at, BYTE opcode = 0xe8) {
    if (!mapped(at, 5) || *reinterpret_cast<const BYTE*>(at) != opcode)
        return 0;
    uint32_t rel;
    memcpy(&rel, (void*)(at + 1), 4);
    return uint32_t(at + 5 + rel);
}
static bool redirect(uintptr_t at, uintptr_t expected, void* fn) {
    if (!expected || target(at) != expected) {
        Log("Skipped modified call at %08lx", (DWORD)at);
        return false;
    }
    uint32_t rel = uintptr_t(fn) - at - 5;
    if (Write((void*)(at + 1), &rel, 4))
        return true;
    Log("Could not write call at %08lx", (DWORD)at);
    return false;
}
using Stage = void(__cdecl*)();
// Only these known void() scene boundaries can safely chain a module callback.
static bool stage(uintptr_t at, uintptr_t vanilla, Stage replacement, Stage& next, BYTE opcode = 0xe8) {
    auto dest = target(at, opcode);
    MEMORY_BASIC_INFORMATION m{};
    if (!dest || dest == uintptr_t(replacement) || !VirtualQuery((void*)dest, &m, sizeof(m)) ||
        m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) ||
        !(m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ||
        (dest != vanilla && (m.AllocationBase == GetModuleHandleW(nullptr) || m.AllocationBase == self))) {
        Log("Skipped incompatible stage at %08lx", (DWORD)at);
        return false;
    }
    next = reinterpret_cast<Stage>(dest);
    DWORD rel = uintptr_t(replacement) - at - 5;
    return Write((void*)(at + 1), &rel, 4);
}
} // namespace sites
