#include <type_traits>
template <class T = IDirect3DVertexShader9>
static T* NativeReassemble(IDirect3DDevice9* d, const std::vector<uint32_t>& tokens) {
    HMODULE module = SystemCompiler();
    if (!module)
        return nullptr;
    using Assemble = HRESULT(WINAPI*)(const void*, SIZE_T, const char*, const D3D_SHADER_MACRO*, ID3DInclude*,
                                      UINT, ID3DBlob**, ID3DBlob**);
    decltype(&D3DDisassemble) disassemble = nullptr;
    Assemble assemble = nullptr;
    auto dp = GetProcAddress(module, "D3DDisassemble"), ap = GetProcAddress(module, "D3DAssemble");
    memcpy(&disassemble, &dp, sizeof(dp));
    memcpy(&assemble, &ap, sizeof(ap));
    ID3DBlob *text = nullptr, *code = nullptr, *error = nullptr;
    T* shader = nullptr;
    if (disassemble && assemble &&
        SUCCEEDED(disassemble(tokens.data(), tokens.size() * 4, 0, nullptr, &text)) && text) {
        size_t n = text->GetBufferSize();
        auto* p = static_cast<const char*>(text->GetBufferPointer());
        while (n && !p[n - 1])
            --n;
        HRESULT hr = assemble(p, n, "PSXFX.SA_native", nullptr, nullptr, 0, &code, &error);
        if (SUCCEEDED(hr) && code) {
            auto* data = static_cast<const DWORD*>(code->GetBufferPointer());
            if constexpr (std::is_same_v<T, IDirect3DVertexShader9>)
                hr = d->CreateVertexShader(data, &shader);
            else
                hr = d->CreatePixelShader(data, &shader);
        }
        if (FAILED(hr))
            Log("Material reassembly %08x: %.320s", unsigned(hr),
                error ? static_cast<const char*>(error->GetBufferPointer()) : "creation failed");
    }
    if (error)
        error->Release();
    if (code)
        code->Release();
    if (text)
        text->Release();
    return shader;
}
