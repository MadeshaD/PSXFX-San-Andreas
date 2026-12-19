#pragma once
// Resolve compiler exports from the Windows system directory once. The same
// module also handles reassembly of rare legacy shader variants.
static HMODULE SystemCompiler() {
    static HMODULE module = []() -> HMODULE {
        wchar_t dir[MAX_PATH];
        const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
        if (!n || n >= MAX_PATH)
            return nullptr;
        for (const wchar_t* dll : {L"d3dcompiler_47.dll", L"d3dcompiler_46.dll", L"d3dcompiler_43.dll"}) {
            auto path = std::wstring(dir, n) + L"\\" + dll;
            if (HMODULE m = LoadLibraryW(path.c_str()))
                return m;
        }
        return nullptr;
    }();
    return module;
}
static bool Shaders(IDirect3DDevice9* d) {
    const auto compiler = SystemCompiler();
    if (!compiler) {
        Log("ERROR: no system D3DCompiler found");
        return false;
    }
    decltype(&D3DCompile) compile = nullptr;
    FARPROC proc = GetProcAddress(compiler, "D3DCompile");
    static_assert(sizeof(compile) == sizeof(proc));
    memcpy(&compile, &proc, sizeof(proc));
    if (!compile)
        return false;
    auto build = [&](const char* source, const char* entry, unsigned mask, IDirect3DVertexShader9** vs,
                     IDirect3DPixelShader9** ps) {
        D3D_SHADER_MACRO defs[6]{};
        unsigned n = 0;
        if (mask & 1)
            defs[n++] = {"HAS_NORMAL", "1"};
        if (mask & 2)
            defs[n++] = {"NO_COLOR", "1"};
        if (mask & 4)
            defs[n++] = {"NO_UV", "1"};
        if (mask & 8)
            defs[n++] = {"HAS_CUBE", "1"};
        if (ps)
            defs[n] = {"PIXEL_STAGE", "1"};
        ID3DBlob *code = nullptr, *error = nullptr;
        HRESULT hr = compile(source, strlen(source), "PSXFX.SA", defs, nullptr, entry,
                             vs ? "vs_3_0" : "ps_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &error);
        if (error) {
            Log("Shader compiler: %s", (char*)error->GetBufferPointer());
            error->Release();
        }
        if (SUCCEEDED(hr) && code) {
            const auto* bytes = static_cast<const DWORD*>(code->GetBufferPointer());
            hr = vs ? d->CreateVertexShader(bytes, vs) : d->CreatePixelShader(bytes, ps);
        }
        if (code)
            code->Release();
        if (FAILED(hr))
            Log("ERROR: shader %s/%u HRESULT=%08lx", entry, mask, (unsigned long)hr);
    };
    for (unsigned k = 0; k < 8; ++k)
        build(kShader, "VSMain", k, &vertex[k], nullptr);
    build(kShader, "VSMain", 9, &cubeVS[0], nullptr);
    build(kShader, "VSMain", 11, &cubeVS[1], nullptr);
    build(kShader, "PSMain", 8, nullptr, &cubePS);
    build(kShader, "StitchVS", 1, &stitchVS, nullptr);
    build(kShader, "PSMain", 0, nullptr, &pixel);
    build(kEffects, "CopyPS", 0, nullptr, &copyPixel);
    build(kEffects, "PostPS", 0, nullptr, &postPixel);
    return copyPixel || pixel || postPixel;
}
