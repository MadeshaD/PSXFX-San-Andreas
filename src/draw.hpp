// Do not rerun shader or texture state queries when the original path is sufficient.
template <class Draw> static HRESULT Dispatch(IDirect3DDevice9* d, Draw draw, MeshDraw mesh = {}) {
    if (!enabled || failed || internalDraw || d != device || sceneThread != GetCurrentThreadId())
        return draw();
    if (inEffects) {
        if (effectsPoint) {
            TextureOverride sprites(d, false);
            sprites.apply(false, true);
            return draw();
        }
        return draw();
    }
    if (!inScene && !buildingDepth) {
        if (hudPoint && !DrawingCameraTexture() && (inRadar || VertexLayout(d).transformed)) {
            TextureOverride hud(d, false);
            hud.apply(false, true, true);
            return draw();
        }
        return draw();
    }
    const bool geometry = (extendGeometry || buildingDepth) && GeometryWanted();
    const bool filter = point || (textureMode && textureSize);
    if (!geometry && !distanceFog && !filter && !effectsPoint)
        return draw();
    VertexLayout layout(d);
    if (layout.transformed) {
        if (effectsPoint) {
            TextureOverride sprites(d, false);
            sprites.apply(false, true);
            return draw();
        }
        return draw();
    }
    if (!layout.object || (!geometry && !distanceFog && !filter))
        return draw();
    if (!geometry && !distanceFog) {
        TextureOverride texture(d, true);
        texture.apply(false, point);
        return draw();
    }
    IDirect3DPixelShader9* ps = nullptr;
    if (FAILED(d->GetPixelShader(&ps)))
        return draw();
    if (ps) {
        material_pass::Pass pass{d, ps};
        const bool adapt = geometry && nativeGeometry && extendGeometry && !DrawingCameraTexture();
        if (logging) {
            ++material_pass::counts.custom;
            material_pass::counts.excluded += !adapt;
        }
        if (!adapt && !filter)
            return draw();
        TextureOverride texture(d, true);
        texture.apply(false, point);
        if (adapt) {
            pass.apply(texture);
            return pass.submit(draw);
        }
        return draw();
    }
    if (!geometry && !filter) {
        DistanceFogState fog(d, distanceFog);
        return draw();
    }
    TextureOverride texture(d, true);
    if (geometry) {
        IDirect3DVertexShader9* vs = nullptr;
        if (SUCCEEDED(d->GetVertexShader(&vs))) {
            if (vs) {
                {
                    NativeGeometryState native(d, vs);
                    if (pixel && native.Prepare(texture)) {
                        DistanceFogState fog(d, native.positionOnly && distanceFog);
                        texture.apply(!native.positionOnly, point);
                        return draw();
                    }
                }
                if (nativeGeometry && extendGeometry && nativeSnapFallback && SnapAmount() > 0 &&
                    !DrawingCameraTexture()) {
                    material_pass::Pass pass{d, nullptr};
                    texture.apply(false, point);
                    pass.apply(texture);
                    DistanceFogState fog(d, distanceFog);
                    return pass.submit(draw);
                }
            } else {
                Saved state(d);
                if (Prepare(d, state, layout, texture)) {
                    texture.apply(true, point);
                    HRESULT hr = draw();
                    if (SUCCEEDED(hr) && state.stitchCandidate)
                        stitching::draw(d, mesh, state.stitchW, state.stitchV, state.stitchP,
                                        state.stitchColors, state.stitchNormals, state.marginX,
                                        state.marginY);
                    return hr;
                }
            }
        }
    }
    DistanceFogState fog(d, distanceFog);
    texture.apply(false, point);
    return draw();
}
static HRESULT STDMETHODCALLTYPE DrawIndexed(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, INT base, UINT min,
                                             UINT vertices, UINT start, UINT primitives) {
    return Dispatch(d, [&]() { return originalIP(d, type, base, min, vertices, start, primitives); },
                    {true, true, static_cast<UINT>(base), start, primitives});
}
static HRESULT STDMETHODCALLTYPE DrawPrimitive(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, UINT start,
                                               UINT count) {
    return Dispatch(d, [&]() { return originalP(d, type, start, count); }, {true, false, start, 0, count});
}
static HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, UINT count,
                                                 const void* data, UINT stride) {
    return Dispatch(d, [&]() { return originalUP(d, type, count, data, stride); });
}
static HRESULT STDMETHODCALLTYPE DrawIndexedUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, UINT min,
                                               UINT vertices, UINT primitives, const void* indices,
                                               D3DFORMAT fmt, const void* data, UINT stride) {
    return Dispatch(
        d, [&]() { return originalIUP(d, type, min, vertices, primitives, indices, fmt, data, stride); });
}
