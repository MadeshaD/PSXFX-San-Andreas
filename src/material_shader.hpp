#pragma once
#include "native_shader.hpp"

// Adapt a straight-line D3D9 material without replacing its shading or samplers.
// Reserve TEXCOORD7 for (u*w,v*w,w). Reject collisions before editing either stage.
namespace material_shader {
using namespace native_shader;
using Code = std::vector<U>;
inline Code adapt(const Code& src, bool vertex, bool snap, bool uv) {
    if (src.size() < 3 || (!snap && !uv) || (!vertex && !uv))
        return {};
    U version = src.front() & 65535;
    bool sm3 = version == 0x300;
    if ((src.front() >> 16) != (vertex ? 0xfffeu : 0xffffu) || (!sm3 && version != 0x200 && version != 0x201))
        return {};
    unsigned pos = sm3 ? 32 : 0, tex = sm3 ? 32 : 0, posMask = 0, texMask = 0;
    unsigned io = vertex ? 6 : (sm3 ? 1 : 3), extra = sm3 ? 9 : 7;
    Code out{src[0]};
    bool body = false, ended = false, readUV = false;
    for (size_t i = 1; i < src.size();) {
        U token = src[i++], op = token & 65535;
        if (token == 65535) {
            ended = i == src.size();
            break;
        }
        if (op == 65534) {
            i += (token >> 16) & 32767;
            continue;
        }
        unsigned n = (token >> 24) & 15;
        if (!n || i + n > src.size() || (token & 0x50000000) || (op >= 25 && op <= 30) ||
            (op >= 38 && op <= 48 && op != 46) || op == 96)
            return {};
        bool dcl = op == 31, def = op == 81;
        if (dcl || def) {
            if (body || n != (dcl ? 2u : 5u))
                return {};
            U reg = src[i + dcl], type = Type(reg), index = reg & 2047;
            if (def && type == 2 && index >= (vertex ? 254u : 31u))
                return {};
            if (dcl && type == io) {
                unsigned usage = src[i] & 15, unit = (src[i] >> 16) & 15;
                if (uv && (index == extra || (sm3 && usage == 5 && unit == 7)))
                    return {};
                if (sm3 && vertex && usage == 0 && !unit)
                    pos = index;
                if (sm3 && usage == 5 && !unit)
                    tex = index;
                if (!vertex && index == tex)
                    texMask = (reg >> 16) & 15;
            }
            out.insert(out.end(), src.begin() + i - 1, src.begin() + i + n);
            i += n;
            continue;
        }
        if (!body && uv) {
            if (tex >= 32 || (!vertex && texMask != 3))
                return {};
            // VS2 oT registers are implicit. Only PS2 inputs and SM3 linkage use dcl.
            if (!vertex || sm3)
                Emit(out, 31, {sm3 ? 0x80070005u : 0x80000000u, D(io, extra, 7)});
            if (!vertex) {
                // Match BoundedUV. c31 = (width/limit,height/limit,strength,1).
                Emit(out, 1, {D(0, 10), S(io, extra, 0xaa)});
                Emit(out, 6, {D(0, 11, 8), R(10, 3)});
                Emit(out, 5, {D(0, 11, 3), S(io, extra), R(11, 3)});
                Emit(out, 2, {D(0, 11, 3), R(11), S(io, tex) ^ 0x01000000u});
                Emit(out, 5, {D(0, 10, 3), R(11), S(2, 31)});
                Emit(out, 2, {D(0, 10, 4), R(10, 3), R(10, 3) ^ 0x01000000u});
                Emit(out, 8, {D(0, 10, 1), R(10), R(10)});
                Emit(out, 7, {D(0, 10, 1), R(10, 0)});
                Emit(out, 6, {D(0, 10, 1), R(10, 0)});
                Emit(out, 2, {D(0, 10, 1), R(10, 0), S(2, 31, 255)});
                Emit(out, 6, {D(0, 10, 1), R(10, 0)});
                Emit(out, 5, {D(0, 10, 1), R(10, 0), S(2, 31, 0xaa)});
                Emit(out, 4, {D(0, 10, 3), R(11), R(10, 0), S(io, tex)});
            }
        }
        body = true;
        out.push_back(token);
        for (unsigned j = 0; j < n; j++) {
            U a = src[i++], type = Type(a), index = a & 2047, mask = (a >> 16) & 15;
            // Matrix opcodes implicitly read adjacent constant registers.
            if (j == 2 && op >= 20 && op <= 24) {
                unsigned rows = op == 20 || op == 22 ? 4 : op == 24 ? 2 : 3;
                if (type != 2 || index + rows > (vertex ? 254u : 31u))
                    return {};
            }
            if (!(a >> 31) || (a & 0x2000) || (type == 0 && index >= (vertex ? 8u : 10u)) ||
                (type == 2 && index >= (vertex ? 254u : 31u)) || (uv && type == io && index == extra))
                return {};
            auto temp = [&](unsigned r) { return (a & 0x0fff0000) | Reg(0, r); };
            if (vertex && !j && type == (sm3 ? 6u : 4u) && index == pos) {
                posMask |= mask;
                a = temp(8);
            } else if (uv && type == io && index == tex) {
                if (vertex && !j) {
                    texMask |= mask;
                    a = temp(9);
                } else if (!vertex && j) {
                    readUV = true;
                    a = temp(10);
                } else
                    return {};
            }
            out.push_back(a);
        }
    }
    if (!ended || !body || (uv && texMask != 3) || (!vertex && !readUV))
        return {};
    if (vertex) {
        if (posMask != 15)
            return {};
        if (snap) {
            // Cell = NDC * scale + phase. Both grids keep clip Z/W untouched.
            Emit(out, 11, {D(0, 11, 8), R(8, 3), S(2, 255, 255)});
            Emit(out, 6, {D(0, 11, 8), R(11, 3)});
            Emit(out, 5, {D(0, 10, 3), R(8), R(11, 3)});
            Emit(out, 5, {D(0, 10, 3), R(10), S(2, 254)});
            Emit(out, 2, {D(0, 10, 3), R(10), S(2, 254, 0xee)});
            Emit(out, 19, {D(0, 10, 3), R(10)});
            Emit(out, 2, {D(0, 10, 3), S(2, 255, 0xaa), R(10) ^ 0x01000000u});
            Emit(out, 5, {D(0, 10, 3), R(10), S(2, 255)});
            Emit(out, 12, {D(0, 11, 8), S(2, 255, 255), R(8, 3)});
            Emit(out, 5, {D(0, 11, 8), R(11, 3), R(8, 3)});
            Emit(out, 4, {D(0, 8, 3), R(10), R(11, 3), R(8)});
        }
        Emit(out, 1, {D(sm3 ? 6 : 4, pos), R(8)});
        if (uv) {
            Emit(out, 1, {D(io, tex, 3), R(9)});
            Emit(out, 5, {D(0, 9, 3), R(9), R(8, 3)});
            Emit(out, 1, {D(0, 9, 4), R(8, 3)});
            Emit(out, 1, {D(io, extra, 7), R(9)});
        }
    }
    out.push_back(65535);
    return out;
}

// Link both adapted SM2 stages by semantics if the device rejects the legacy form.
// Input declarations and sampler bindings remain unchanged on the vertex side.
inline Code link3(const Code& code, bool vertex) {
    if (code.empty() || (code.front() & 0xff00) != 0x200)
        return {};
    Code out{vertex ? 0xfffe0300u : 0xffff0300u};
    unsigned masks[11]{};
    size_t body = 0;
    for (size_t i = 1; i < code.size();) {
        U token = code[i++], op = token & 65535, n = (token >> 24) & 15;
        if (token == 65535)
            break;
        if (!n || i + n > code.size())
            return {};
        if (op == 81 || (vertex && op == 31)) {
            out.insert(out.end(), code.begin() + i - 1, code.begin() + i + n);
            i += n;
            continue;
        }
        if (op != 31 && !body)
            body = out.size();
        out.push_back(token);
        for (unsigned j = 0; j < n; j++) {
            U a = code[i++], k = Type(a), index = a & 2047;
            auto reg = [&](unsigned type, unsigned slot) { return (a & 0x0fff0000) | Reg(type, slot); };
            if (vertex && !j && (k == 4 || k == 5 || k == 6)) {
                if ((k == 4 && index) || (k == 5 && index > 1) || (k == 6 && index > 7))
                    return {};
                unsigned slot = k == 4 ? 0 : k == 5 ? 1 + index : 3 + index;
                masks[slot] |= (a >> 16) & 15;
                a = reg(6, slot);
            } else if (!vertex && j && (k == 1 || k == 3)) {
                if ((k == 1 && index > 1) || (k == 3 && index > 7))
                    return {};
                if (op == 31)
                    out.back() = 0x80000000u | (index << 16) | (k == 1 ? 10 : 5);
                a = reg(1, k == 1 ? index + 8 : index);
            }
            out.push_back(a);
        }
    }
    if (!body)
        return {};
    if (vertex) {
        Code declarations;
        for (unsigned s = 0; s < 11; s++)
            if (masks[s]) {
                U usage = s == 0 ? 0 : s < 3 ? 10 | ((s - 1) << 16) : 5 | ((s - 3) << 16);
                Emit(declarations, 31, {0x80000000u | usage, D(6, s, masks[s])});
            }
        out.insert(out.begin() + body, declarations.begin(), declarations.end());
    }
    out.push_back(65535);
    return out;
}
} // namespace material_shader
