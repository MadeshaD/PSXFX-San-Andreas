#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include "shaders.inc"
#include "particle_frames.hpp"
#include "texture_size.hpp"
#include "view_grid.hpp"
#include "dither.hpp"
#include "state.hpp"
#include "settings.hpp"

static bool Write(void* dst, const void* src, size_t size) {
    DWORD old;
    if (!VirtualProtect(dst, size, PAGE_EXECUTE_READWRITE, &old))
        return false;
    memcpy(dst, src, size);
    FlushInstructionCache(GetCurrentProcess(), dst, size);
    DWORD unused;
    VirtualProtect(dst, size, old, &unused);
    return true;
}

#include "hook_sites.hpp"
#include "atmosphere.hpp"
#include "ui_snap.hpp"
#include "shader_compile.hpp"
#include "render_math.hpp"
#include "aa_compat.hpp"
#include "effects.hpp"
#include "low_resolution.hpp"
#include "fog.hpp"
#include "materials.hpp"
#include "native_reassemble.hpp"
#include "native_geometry.hpp"
#include "material_pass.hpp"
static bool SeamsEnabled() {
    return seamFill && stitchVS && SnapAmount() > 0;
}
#include "fixed_geometry.hpp"
#include "seam_profile.hpp"
#include "world_stitch.hpp"
#include "particle_render.hpp"
#include "draw.hpp"
#include "device.hpp"
#include "frame.hpp"
#include "startup.hpp"
