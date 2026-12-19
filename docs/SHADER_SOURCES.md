# Sources and rendering decisions

The 0.36 tree already combined several techniques. Only some earlier choices resembled the Unity examples. The requested baseline uses nearest screen rounding and a smooth radial limit on UV displacement. The discarded floor-NDC and clip-XY alternatives stay removed.

## psx_retroshader

| Input files under Assets/Shaders | Behaviour in this build |
| --- | --- |
| psx-unlit, psx-unlit_noambient, psx-vertexlit | The RenderWare declaration, lighting flag, material sources and prelit vertex colors select the applicable lighting. Directional, point and spot lights use the active D3D9 light parameters. Prelit colors are not multiplied by ambient a second time. |
| Trasparent group | The input texture and vertex alpha feed the existing alpha test and blend settings. Fog and display quantization affect RGB only. |
| Reflective Add and Mult groups | A compatible fixed-function stage with a bound cube texture, reflection vector, preserved alpha and Add or Modulate selects the reflective variant. The camera-space normal and incident vector determine the lookup. The stage can supply a 3D texture matrix. GTA materials using 2D chrome, lightmaps or custom shaders retain their own pass. No cube texture is fabricated. |
| Fog and distant geometry | Optional radial distance uses the complete view vector when available. Legacy vertex shaders supply view depth only. The optional far cutoff uses a pixel discard at the weather fog end. No vertex is given a zero projection denominator. |
| Resources/cPrecision.shader and imageEffects/cPrecision.cs | ColorMode 1 uses floor quantization, 2 adds an optional lookup from the channel average and screen Y. Set Dither to 0 for pure floor quantization. RGB precision remains configurable per channel. |
| Billboard/billboard.cs | This Unity component rotates GameObjects. RenderWare already orients FX sprites. The plugin samples their submitted world-space vertices after simulation. |

The default affine path carries both perspective UV and UV multiplied by clip W. After interpolation the latter is divided by interpolated W. The displacement is measured in original texels, smoothly capped, then scaled by Affine. The Unity ambient-alpha tuning variable has no defined equivalent in GTA. The plugin keeps the requested original algorithm.

## Gouraud color interpolation

The [PS1 GPU](https://psx-spx.consoledev.net/ps1/gpu/misc/) interpolated vertex RGB linearly in screen space. PSXFX multiplies RGB by positive clip W, then normalizes by the interpolated positive weight. A vertex behind the camera cannot contribute a negative color weight. The texture path retains signed W.

For GTA's large triangles the shader estimates relative depth variance from interpolated W and W squared. Up to 1/8 variance the configured mix is unchanged. This covers positive depths within a 2:1 ratio. Above that value the mix falls as 1 / (1 + 4 × excess variance). This guard is a GTA adaptation. It uses spare TEXCOORD components and leaves alpha, fog and texture filtering independent.

## URP-PSX

The VertexJitter subgraph in URP-PSX/Assets/Subgraphs transforms vertices to view space, multiplies XYZ by the resolution, takes the floor, and divides by the resolution. The default resolution is 64. This adaptation snaps projected XY relative to the optical center at four times the resolution across the viewport height. Both HLSL and legacy paths keep the original Z and W. Changing W close to the eye plane can distort clipped triangles even when projected XY is stable. Seam vertices interpolate the snapped endpoints.

Assets/Shaders/Dithering.shader provides the signed matrix and alternate patterns. With DitherType 1, DitherMode 0, ColorMode 0, Dither 1 and five bits per channel, each RGB component receives the signed entry before truncation to five bits. The output expands 0..31 into the display range. This happens after the scene has been composited, so the result approximates PS1 output. The original console could dither individual primitives before blending.

## VNTG

Shaders/ShaderLab/PSXMaster_URP.shader provides the ordered threshold variants and the luminance and independent RGB alternatives. Patterns are prepared when settings change. The per-pixel program selects from four constant rows. Pattern coordinates use the actual low-resolution scene grid. Threshold mode uses a normalized input gain, with 1 as the neutral value. The game retains its own lighting, depth testing, weather and HUD.

Licenses are in THIRD_PARTY_NOTICES.md. No Unity runtime, game executable, original game model or third-party DLL is distributed here.
