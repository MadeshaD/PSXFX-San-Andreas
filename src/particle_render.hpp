#pragma once
// Both original loops keep the particle in EBX and its system at +0x28.
// Retain only integer identities across submissions. No cached pointer is dereferenced.
static void* lastEmitter = nullptr;
extern "C" void __cdecl SubmitFX(const BYTE* particle, const DWORD* stack) {
    particles::Triangle triangle;
    memcpy(&triangle, stack + 1, sizeof(triangle));
    if (inEffects && enabled && effectsFPS && sceneThread == GetCurrentThreadId()) {
        const bool second = *stack == 0x4a21af || *stack == 0x4a3e78;
        void* owner;
        float age;
        particles::Point local;
        memcpy(&owner, particle + 0x28, 4);
        memcpy(&age, particle + 12, 4);
        memcpy(&local, particle + 16, 12);
        static particles::Matrix matrix;
        bool attached = particle[0x37] && owner;
        if (attached && owner != lastEmitter) {
            reinterpret_cast<void(__thiscall*)(void*, particles::Matrix*)>(0x4aa8c0)(owner, &matrix);
            lastEmitter = owner;
        }
        particleFrames.sample(triangle, second, uintptr_t(particle), uintptr_t(owner) | uintptr_t(attached),
                              *reinterpret_cast<const uintptr_t*>(0xa9ae64), age, local,
                              attached ? &matrix : nullptr);
    }
    reinterpret_cast<void(__cdecl*)(particles::Triangle)>(0x4a1410)(triangle);
}
// clang-format off
#if defined(_MSC_VER)
__declspec(naked) static void ParticleBridge(){
 __asm {
  mov eax,esp
  push eax
  push ebx
  call SubmitFX
  add esp,8
  ret
 }
}
#else
__attribute__((naked)) static void ParticleBridge(){
 __asm__ volatile("movl %esp,%eax\n\tpushl %eax\n\tpushl %ebx\n\tcall _SubmitFX\n\taddl $8,%esp\n\tret");
}
#endif
// clang-format on
static void InstallParticleHooks() {
    if (!sites::match(0x4aa8c0, "\x8b\x41\x0c\x85\xc0") ||
        !sites::match(0x4a13da, "\x89\x35\x64\xae\xa9\x00"))
        return;
    auto pair = [](uintptr_t a, uintptr_t b, uintptr_t loop) {
        if (!sites::match(loop, "\x8a\x43\x37") || !sites::match(b + 5, "\x8b\x5b\x04") ||
            sites::target(a) != 0x4a1410 || sites::target(b) != 0x4a1410) {
            Log("Skipped modified particle loop at %08lx", (DWORD)loop);
            return;
        }
        if (sites::redirect(a, 0x4a1410, (void*)ParticleBridge) &&
            !sites::redirect(b, 0x4a1410, (void*)ParticleBridge))
            sites::redirect(a, uintptr_t(ParticleBridge), (void*)0x4a1410);
    };
    pair(0x4a20ae, 0x4a21aa, 0x4a19d0);
    pair(0x4a3d74, 0x4a3e73, 0x4a2db0);
}
