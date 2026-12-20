# Building and validating 0.44

Run commands in the directory containing PSXFX.SA.ini. MinGW-w64 with the 32-bit Windows target and Python 3 are sufficient for the release build. Set CXX to i686-w64-mingw32-g++-posix when the distribution requires an explicit compiler variant.

```sh
bash build_mingw.sh
python3 tests/verify_build.py
```

The alternative build_msvc.cmd expects an x86 Native Tools command prompt and Python on PATH. The supplied release uses GCC 14. Both builds regenerate src/shaders.inc from the two HLSL sources. The resulting ASI loads a system D3DCompiler during initialization. Test scripts and shader sources are not installed with the binary.

## Source structure

- plugin.cpp controls include order for one x86 translation unit. startup, hook_sites, modloader_start, standalone_start and aa_compat own the executable boundaries.
- frame, device, draw and ui_snap own game callbacks and draw routing. Detached or incompatible passes forward to the original functions.
- settings and state hold configuration and renderer state. low_resolution, effects, dither and palette manage the scene and postprocessing.
- fixed_geometry, native_geometry, native_shader, materials, reflection and view_grid handle compatible mesh passes. texture_size, texture_override and texture_cache handle sampler state and texture residency.
- particle_render intercepts two triangle pairs. particle_frames holds local centers and restores their world position using the current system matrix.
- ui_snap applies a single screen grid to on-screen RenderWare Im2D. Camera textures bypass UI snapping and HUD filtering, including the 64-row real-time shadow gradient. For the clipped radar fan it reconstructs the tile corners and adjusts the UV mapping without writing to radar globals.
- world_stitch, face_tree, contact_cache, pair_scan and the seam helpers process static contacts. The contact budget and queue traversal limit cap per-frame search work.

- material_shader adapts compatible straight-line SM2/3 material pairs. material_pass caches variants by original shader and active operations. VS c254–255 hold grid parameters and PS c31 controls bounded UV displacement. Tests cover register conflicts, shader state rollback and the UV formula. Actual driver validation requires a Windows D3D9 session.

SM2 vertex outputs use implicit registers. Failed material creation retries through the system assembler. If either legacy stage is unavailable the converter attempts a linked SM3 pair with explicit semantics. The cache keeps failures as well as successful variants until resource cleanup. With Logging=1, Material draws reports successful draws using each effect every ten seconds. These counts can overlap.

## Checks

On Linux the C++ fixtures use g++ and temporary output files. The shader tests require glslangValidator, spirv-val, spirv-cross, Python 3 with numpy and moderngl, and an EGL OpenGL 4.3 context. The optional last command reads one or more local EXEs without modifying them.

```sh
bash tests/run_portable.sh
python3 tests/validate_hlsl.py
python3 tests/test_shader_gpu.py
python3 tests/verify_layout.py path/to/gta_sa.exe
```

The 24 portable programs cover launch routing, menu state, auxiliary targets, device-state restoration, texture lifetime, UI, fog, particle cadence, light helpers, vehicle flags, seams and the legacy shader adapter. The scalar interpreter exercises 10,800 full conversions and 3,600 position-only conversions. The texture fixture submits 80 resources in a single frame and checks reuse after 400 frames, eviction, address reuse and failed uploads.

Fifteen HLSL configurations passed the SPIR-V validator. The offscreen test renders the converted programs on Mesa llvmpipe and checks the signed color ramp, 12 patterns in three modes, channel settings, palette lookup, affine UV, texture sizes, light ranges, alpha, fog, cube combination and both seam grids against numerical expectations. Two available 1.0 US executables (14,383,616 and 5,190,656 bytes) matched five anchors and 33 reference calls. The layout fixture separately tests altered code and an external callback.

To check displacement across distance bands with an external collision mesh, run `python3 tests/test_shader_gpu.py path/to/LAe2_collision.obj`.

These tests do not run GTA, the Microsoft DX9 compiler, a physical Windows driver or other ASIs. A final game pass should include cold startup with previously enabled AA, menu changes, device reset, streamed districts, a moving camera near smoke or sparks, vehicle chrome, interiors, water, weather transitions and F7/F8. Compare frame times on the same route with identical settings before drawing performance conclusions.
