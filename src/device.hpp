static bool AttachDevice(IDirect3DDevice9* d) {
    if (device == d) {
        if (!failed && uiBinding != *(BYTE**)0xC97B24)
            InstallUIRenderer();
        return !failed;
    }
    static void** hookedTable = nullptr;
    auto table = *reinterpret_cast<void***>(d);
    if (device) {
        // Never save one of our own wrappers as its forwarding destination.
        if (table != hookedTable) {
            static void** warned = nullptr;
            if (warned != table) {
                Log("Different D3D9 vtable, leaving replacement device untouched");
                warned = table;
            }
            return false;
        }
        ClearResources();
        for (auto& v : vertex)
            Release(v);
        for (auto& v : cubeVS) {
            Release(v);
        }
        Release(cubePS);
        Release(stitchVS);
        Release(pixel);
        Release(postPixel);
        Release(copyPixel);
        device = nullptr;
    }
    D3DCAPS9 caps{};
    if (FAILED(d->GetDeviceCaps(&caps)) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0) ||
        caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.MaxVertexShaderConst < 256) {
        Log("ERROR: Shader Model 3 unsupported");
        failed = true;
        return false;
    }
    if (!Shaders(d))
        Log("No programmable path, keeping native rendering and menu hooks");
    if (table == hookedTable) {
        device = d;
        lowBroken = false;
        return true;
    }
    originalP = (DrawP)table[81];
    originalIP = (DrawIP)table[82];
    originalUP = (DrawUP)table[83];
    originalIUP = (DrawIUP)table[84];
    originalReset = (ResetFn)table[16];
    lowSetRT = (SetRTFn)table[37];
    lowSetDS = (SetDSFn)table[39];
    lowSetVP = (SetVPFn)table[47];
    lowSetSC = (SetSCFn)table[75];
    const unsigned slots[] = {81, 82, 83, 84, 16, 37, 39, 47, 75};
    void* hooks[] = {(void*)&DrawPrimitive, (void*)&DrawIndexed, (void*)&DrawPrimitiveUP,
                     (void*)&DrawIndexedUP, (void*)&Reset,       (void*)&LowSetRT,
                     (void*)&LowSetDS,      (void*)&LowSetVP,    (void*)&LowSetSC};
    void* originals[] = {(void*)originalP,   (void*)originalIP,    (void*)originalUP,
                         (void*)originalIUP, (void*)originalReset, (void*)lowSetRT,
                         (void*)lowSetDS,    (void*)lowSetVP,      (void*)lowSetSC};
    for (unsigned i = 0; i < 9; i++)
        if (!Write(table + slots[i], hooks + i, 4)) {
            for (unsigned j = 0; j < i; j++)
                Write(table + slots[j], originals + j, 4);
            failed = true;
            return false;
        }
    hookedTable = table;
    device = d;
    InstallUIRenderer();
    Log("D3D9 attached. Mesh=%d low=%d post=%d seam=%d", !!pixel, !!copyPixel, !!postPixel, !!stitchVS);
    return true;
}
// RsInitialiseRW tests the original RwBool immediately after this call.
static int __cdecl StartRenderWareWithUI() {
    using EngineStart = int(__cdecl*)();
    // A loader can attach after video mode selection but before RwEngineStart.
    if (*reinterpret_cast<UINT*>(0x8E2430) > 1 && !*reinterpret_cast<void**>(0xC97C28) &&
        sites::match(0x7F84F0, "\xa1\x2c\x24\x8e\x00\x57\x8b\x7c\x24\x08"))
        SetMSAA(1);
    else
        LockMenuMSAA();
    int result = reinterpret_cast<EngineStart>(0x7F2E70)();
    if (result && !failed) {
        auto* renderer = *reinterpret_cast<IDirect3DDevice9**>(0xC97C28);
        if (renderer) {
            sceneThread = GetCurrentThreadId();
            AttachDevice(renderer);
        }
    }
    return result;
}
static void InstallEarlyUI() {
    sites::redirect(0x619D2E, 0x7F2E70, (void*)&StartRenderWareWithUI);
}
