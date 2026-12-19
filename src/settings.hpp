#pragma once
static int Integer(const wchar_t* key, int value) {
    return int(GetPrivateProfileIntW(L"PSX", key, value, ini.c_str()));
}
static float IniFloat(const wchar_t* key, float def) {
    wchar_t b[64], d[64];
    swprintf(d, 64, L"%.3f", def);
    GetPrivateProfileStringW(L"PSX", key, d, b, 64, ini.c_str());
    wchar_t* end = nullptr;
    float v = wcstof(b, &end);
    return end == b || !std::isfinite(v) ? def : v;
}
static void Settings() {
    logging = Integer(L"Logging", 0) != 0;
    toggleKey = std::clamp(Integer(L"ToggleKey", VK_F7), 1, 254);
    reloadKey = std::clamp(Integer(L"ReloadKey", VK_F8), 1, 254);
    if (toggleKey == reloadKey)
        reloadKey = toggleKey == VK_F8 ? VK_F7 : VK_F8;
    uiSnap = Integer(L"UISnap", 1) != 0;
    uiSnapHeight = std::clamp(Integer(L"UISnapVirtualHeight", 272), 120, 2160);
    renderHeight = std::clamp(Integer(L"RenderHeight", 360), 0, 720);
    if (renderHeight > 0)
        renderHeight = std::max(120, renderHeight);
    ditherType = std::clamp(Integer(L"DitherType", 1), 0, grading::lastPattern);
    lowBroken = false;
    lowWarned = false;
    enabled = Integer(L"Enabled", 1) != 0;
    point = Integer(L"PointFilter", 1) != 0;
    height = std::clamp(Integer(L"VirtualHeight", 240), 120, 720);
    uvMinTexels = std::clamp(IniFloat(L"UVMinTexels", 2.0f), 0.f, 16.f);
    disableWaterSnap = Integer(L"DisableWaterVertexSnap", 1) != 0;
    seamDebug = Integer(L"SeamDebug", 0) != 0;

    seamTolerance = std::clamp(IniFloat(L"SeamJoinTolerance", 0.1f), .001f, .1f);

    seamFill = Integer(L"SeamFill", 1) != 0;
    uvSteps = std::clamp(IniFloat(L"UVPrecisionSteps", 64.0f), 0.f, 4096.f);
    uvSteps = std::round(uvSteps);
    affineColor = std::clamp(IniFloat(L"AffineVertexColor", 0.5f), 0.f, 1.f);
    snap = std::clamp(IniFloat(L"VertexSnap", 0.85f), 0.f, 1.f);
    affine = std::clamp(IniFloat(L"Affine", 0.75f), 0.f, 1.f);
    maxTexels = std::clamp(IniFloat(L"AffineMaxTexels", 8.0f), 0.f, 32.f);
    mode = std::clamp(Integer(L"Mode", 0), 0, 3);
    textureSize = std::clamp(Integer(L"TextureMaxSize", 64), 0, 512);
    int bits = std::clamp(Integer(L"ColorBits", 5), 1, 8);
    int channels[] = {Integer(L"ColorBitsR", 0), Integer(L"ColorBitsG", 0), Integer(L"ColorBitsB", 0)};
    colorMode = std::clamp(Integer(L"ColorMode", 0), 0, 2);
    radialFog = Integer(L"RadialFog", 0) != 0;
    fogCutout = Integer(L"FogCutout", 0) != 0;
    ditherScale = std::clamp(Integer(L"DitherScale", 1), 1, 16);
    ditherMode = std::clamp(Integer(L"DitherMode", 0), 0, 2);
    gradingSettings.set(ditherType, bits, channels, ditherMode == 0);
    ditherThreshold = std::clamp(IniFloat(L"DitherThreshold", 1.f), 0.f, 2.f);
    effectsFPS = std::clamp(Integer(L"EffectsFPS", 15), 0, 120);
    contrast = std::clamp(IniFloat(L"Contrast", 1.1f), 0.f, 3.f);
    nativeSnapFallback = Integer(L"NativeSnapFallback", 1) != 0;
    nativeGeometry = Integer(L"NativeGeometry", 1) != 0;
    viewSnap = Integer(L"VertexSnapMode", 0) == 1;
    viewResolution = std::clamp(Integer(L"VertexResolution", 64), 1, 4096);
    vehicleBrightness = std::clamp(IniFloat(L"VehicleBrightness", 2.15f), 0.f, 3.f);
    saturation = std::clamp(IniFloat(L"Saturation", 1.45f), 0.f, 2.f);
    dither = std::clamp(IniFloat(L"Dither", 1.0f), 0.f, 1.f);
    postEnabled = Integer(L"PostProcess", 1) != 0;
    extendGeometry = Integer(L"ExtendGeometry", 1) != 0;
    textureMode = std::clamp(Integer(L"TextureMode", 1), 0, 1);
    hudPoint = Integer(L"HUDPointFilter", 1) != 0;
    effectsPoint = Integer(L"EffectsPointFilter", 1) != 0;
    ReadAtmosphereSettings();
    ClearResources();
}
