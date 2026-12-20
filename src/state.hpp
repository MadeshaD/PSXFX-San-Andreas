#pragma once
static HMODULE self;
static std::wstring ini, logPath;
static LONG initialized = 0;
static bool enabled = true, point = true, failed = false;
static int height = 240, mode = 0;
static int renderHeight = 360, ditherType = 1, frameLowHeight = 0;
static bool lowActive = false, lowBroken = false, lowWarned = false, lowBoundary = false;
static void ClearLowResolution();
static bool LowScale(float&, float&);
static float uvMinTexels = 2;
static IDirect3DVertexShader9 *stitchVS = nullptr, *cubeVS[2]{};
static IDirect3DPixelShader9* cubePS = nullptr;
namespace stitching {
static void clear();
}
static bool seamFill = true, seamDebug = false;
static float seamTolerance = .1f;
static float uvSteps = 64, affineColor = .5f;
static float snap = .85f, affine = .75f, maxTexels = 8;
static int textureSize = 64;
static int textureMode = 1, effectsFPS = 15;
static bool noHeat = true, simplePed = true, noStencil = true, worldLighting = true, distanceFog = true;
static float ambientScale = 1.f, directionalScale = 0.65f, fogStart = 60.f, fogEnd = 260.f;
static void ReadAtmosphereSettings();
static bool hudPoint = true, effectsPoint = true, inEffects = false;
static grading::Settings gradingSettings{};
static int colorMode = 0;
static bool radialFog = false, fogCutout = false;
static int ditherMode = 0, ditherScale = 1;
static float ditherThreshold = 1;
static particles::Frames particleFrames;
static bool inRadar = false;
static float saturation = 1.45f, dither = 1.f, contrast = 1.10f;
static bool nativeGeometry = true, nativeSnapFallback = true;
static bool noGrass = true, noCarReflections = true, noSpeedBlur = true;
static unsigned carDepth = 0, waterDepth = 0;
static bool disableWaterSnap = true;
static float SnapAmount() {
    return (mode == 0 || mode == 1) && !(waterDepth && disableWaterSnap) ? snap : 0.f;
}
static bool uiSnap = true;
static int uiSnapHeight = 272;
static void Poll();
static bool viewSnap = false;
static int viewResolution = 64;

static float vehicleBrightness = 2.15f;
static void ClearNative();
static void ClearMaterials();

static bool postEnabled = true, extendGeometry = true, inScene = false, internalDraw = false;
static DWORD sceneThread = 0;
static unsigned frame = 0;

static IDirect3DPixelShader9 *copyPixel = nullptr, *postPixel = nullptr;
static void ClearResources();
static DWORD startTick = 0;
static DWORD lastReport = 0;

static unsigned buildingDepth = 0;
static IDirect3DDevice9* device = nullptr;
static IDirect3DVertexShader9* vertex[8]{};
static IDirect3DPixelShader9* pixel = nullptr;
using RenderCB = void(__cdecl*)(void*, void*, unsigned char, unsigned int);
using DrawIP = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
using DrawP = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
static DrawIP originalIP;
static DrawP originalP;
using DrawUP = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
using DrawIUP = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT,
                                            const void*, D3DFORMAT, const void*, UINT);
static DrawUP originalUP;
static DrawIUP originalIUP;
static bool logging = false;
static int toggleKey = VK_F7, reloadKey = VK_F8;
static void Log(const char* fmt, ...) {
    if (!logging)
        return;
    FILE* f = _wfopen(logPath.c_str(), L"ab");
    if (!f)
        return;
    fprintf(f, "[%lu ms] ", GetTickCount() - startTick);
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
