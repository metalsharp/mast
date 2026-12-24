// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The 21 functions of D3DX 9 that WPF's renderer uses, linked into wpfgfx_cor3.dll, and three more for monoDX, which has
// all of them as monodx_d3dx9.dll. Otherwise both would need d3dx9_43.dll, which isn't part of Windows: programs bring it
// along. Written from Microsoft's documentation of D3DX.
// Matrices are for row vectors: v' = v * M. Shaders are compiled by d3dcompiler_47.dll or 43 where the system has one;
// without it D3DXCompileShader fails, and WPF draws without those shaders.

#include <float.h>
#include <math.h>
#include <string.h>
#include <windows.h>
#include <d3dx9.h>

static const D3DXMATRIX unit = {{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}};

D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b)
{
    D3DXMATRIX r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + a->m[i][3] * b->m[3][j];
    *out = r;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *a)
{
    D3DXMATRIX r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) r.m[i][j] = a->m[j][i];
    *out = r;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixMultiplyTranspose(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b)
{
    D3DXMATRIX r;
    D3DXMatrixMultiply(&r, a, b);
    return D3DXMatrixTranspose(out, &r);
}

// The determinant of the 3 by 3 matrix that is left without a row and a column.
static float minor(const D3DXMATRIX *a, int row, int column)
{
    float s[3][3];
    for (int i = 0, k = 0; i < 4; i++) {
        if (i == row) continue;
        for (int j = 0, l = 0; j < 4; j++)
            if (j != column) s[k][l++] = a->m[i][j];
        k++;
    }
    return s[0][0] * (s[1][1] * s[2][2] - s[1][2] * s[2][1]) - s[0][1] * (s[1][0] * s[2][2] - s[1][2] * s[2][0]) +
           s[0][2] * (s[1][0] * s[2][1] - s[1][1] * s[2][0]);
}

FLOAT WINAPI D3DXMatrixDeterminant(const D3DXMATRIX *a)
{
    return a->m[0][0] * minor(a, 0, 0) - a->m[0][1] * minor(a, 0, 1) + a->m[0][2] * minor(a, 0, 2) - a->m[0][3] * minor(a, 0, 3);
}

// NULL, and nothing written, when there is no inverse.
D3DXMATRIX *WINAPI D3DXMatrixInverse(D3DXMATRIX *out, FLOAT *determinant, const D3DXMATRIX *a)
{
    D3DXMATRIX r;
    float d = D3DXMatrixDeterminant(a);
    if (determinant) *determinant = d;
    if (d == 0 || !isfinite(d)) return NULL;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) r.m[j][i] = ((i + j) & 1 ? -1 : 1) * minor(a, i, j) / d;
    *out = r;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixScaling(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
    *out = unit;
    out->_11 = x, out->_22 = y, out->_33 = z;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixTranslation(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
    *out = unit;
    out->_41 = x, out->_42 = y, out->_43 = z;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationZ(D3DXMATRIX *out, FLOAT angle)
{
    float s = sinf(angle), c = cosf(angle);
    *out = unit;
    out->_11 = c, out->_12 = s, out->_21 = -s, out->_22 = c;
    return out;
}

D3DXVECTOR3 *WINAPI D3DXVec3Normalize(D3DXVECTOR3 *out, const D3DXVECTOR3 *v)
{
    float x = v->x, y = v->y, z = v->z, length = sqrtf(x * x + y * y + z * z);
    if (length < FLT_MIN) x = y = z = 0;
    else x /= length, y /= length, z /= length;
    out->x = x, out->y = y, out->z = z;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationQuaternion(D3DXMATRIX *out, const D3DXQUATERNION *q)
{
    float x = q->x, y = q->y, z = q->z, w = q->w;
    *out = unit;
    out->_11 = 1 - 2 * (y * y + z * z), out->_12 = 2 * (x * y + z * w), out->_13 = 2 * (x * z - y * w);
    out->_21 = 2 * (x * y - z * w), out->_22 = 1 - 2 * (x * x + z * z), out->_23 = 2 * (y * z + x * w);
    out->_31 = 2 * (x * z + y * w), out->_32 = 2 * (y * z - x * w), out->_33 = 1 - 2 * (x * x + y * y);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationAxis(D3DXMATRIX *out, const D3DXVECTOR3 *axis, FLOAT angle)
{
    D3DXVECTOR3 n;
    D3DXQUATERNION q;
    float s = sinf(angle / 2);
    D3DXVec3Normalize(&n, axis);
    q.x = n.x * s, q.y = n.y * s, q.z = n.z * s, q.w = cosf(angle / 2);
    return D3DXMatrixRotationQuaternion(out, &q);
}

static D3DXVECTOR3 cross(D3DXVECTOR3 a, D3DXVECTOR3 b)
{
    D3DXVECTOR3 r;
    r.x = a.y * b.z - a.z * b.y, r.y = a.z * b.x - a.x * b.z, r.z = a.x * b.y - a.y * b.x;
    return r;
}

static float dot(D3DXVECTOR3 a, D3DXVECTOR3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

D3DXMATRIX *WINAPI D3DXMatrixLookAtRH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at, const D3DXVECTOR3 *up)
{
    D3DXVECTOR3 x, y, z, e = *eye;
    z.x = e.x - at->x, z.y = e.y - at->y, z.z = e.z - at->z;
    D3DXVec3Normalize(&z, &z);
    x = cross(*up, z);
    D3DXVec3Normalize(&x, &x);
    y = cross(z, x);
    *out = unit;
    out->_11 = x.x, out->_21 = x.y, out->_31 = x.z, out->_41 = -dot(x, e);
    out->_12 = y.x, out->_22 = y.y, out->_32 = y.z, out->_42 = -dot(y, e);
    out->_13 = z.x, out->_23 = z.y, out->_33 = z.z, out->_43 = -dot(z, e);
    return out;
}

// Left-handed: z points away from the eye.
D3DXMATRIX *WINAPI D3DXMatrixLookAtLH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at, const D3DXVECTOR3 *up)
{
    D3DXVECTOR3 x, y, z, e = *eye;
    z.x = at->x - e.x, z.y = at->y - e.y, z.z = at->z - e.z;
    D3DXVec3Normalize(&z, &z);
    x = cross(*up, z);
    D3DXVec3Normalize(&x, &x);
    y = cross(z, x);
    *out = unit;
    out->_11 = x.x, out->_21 = x.y, out->_31 = x.z, out->_41 = -dot(x, e);
    out->_12 = y.x, out->_22 = y.y, out->_32 = y.z, out->_42 = -dot(y, e);
    out->_13 = z.x, out->_23 = z.y, out->_33 = z.z, out->_43 = -dot(z, e);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *out, FLOAT angle, FLOAT aspect, FLOAT front, FLOAT back)
{
    float height = 1 / tanf(angle / 2);
    *out = unit;
    out->_11 = height / aspect, out->_22 = height, out->_33 = back / (back - front), out->_34 = 1;
    out->_43 = -front * back / (back - front), out->_44 = 0;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoRH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT front, FLOAT back)
{
    *out = unit;
    out->_11 = 2 / width, out->_22 = 2 / height, out->_33 = 1 / (front - back), out->_43 = front / (front - back);
    return out;
}

// The quaternion of a rotation, from its largest part, so that no division is by a number near 0.
static void quaternion(D3DXQUATERNION *rotation, float r[3][3])
{
    float t;
    if ((t = 1 + r[0][0] + r[1][1] + r[2][2]) > 1) {
        t = 2 * sqrtf(t);
        rotation->w = t / 4, rotation->x = (r[1][2] - r[2][1]) / t, rotation->y = (r[2][0] - r[0][2]) / t, rotation->z = (r[0][1] - r[1][0]) / t;
    } else if (r[0][0] >= r[1][1] && r[0][0] >= r[2][2]) {
        t = 2 * sqrtf(1 + r[0][0] - r[1][1] - r[2][2]);
        rotation->x = t / 4, rotation->y = (r[0][1] + r[1][0]) / t, rotation->z = (r[0][2] + r[2][0]) / t, rotation->w = (r[1][2] - r[2][1]) / t;
    } else if (r[1][1] >= r[2][2]) {
        t = 2 * sqrtf(1 + r[1][1] - r[0][0] - r[2][2]);
        rotation->y = t / 4, rotation->x = (r[0][1] + r[1][0]) / t, rotation->z = (r[1][2] + r[2][1]) / t, rotation->w = (r[2][0] - r[0][2]) / t;
    } else {
        t = 2 * sqrtf(1 + r[2][2] - r[0][0] - r[1][1]);
        rotation->z = t / 4, rotation->x = (r[0][2] + r[2][0]) / t, rotation->y = (r[1][2] + r[2][1]) / t, rotation->w = (r[0][1] - r[1][0]) / t;
    }
}

D3DXQUATERNION *WINAPI D3DXQuaternionRotationMatrix(D3DXQUATERNION *out, const D3DXMATRIX *a)
{
    float r[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a->m[i][j];
    quaternion(out, r);
    return out;
}

// Scale, then rotation, then translation: the length of each row, the rows without it, the last row.
HRESULT WINAPI D3DXMatrixDecompose(D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation, const D3DXMATRIX *a)
{
    float s[3], r[3][3];
    for (int i = 0; i < 3; i++) s[i] = sqrtf(a->m[i][0] * a->m[i][0] + a->m[i][1] * a->m[i][1] + a->m[i][2] * a->m[i][2]);
    // A mirror image isn't a rotation: one scale takes the sign.
    float d = a->m[0][0] * (a->m[1][1] * a->m[2][2] - a->m[1][2] * a->m[2][1]) - a->m[0][1] * (a->m[1][0] * a->m[2][2] - a->m[1][2] * a->m[2][0]) +
              a->m[0][2] * (a->m[1][0] * a->m[2][1] - a->m[1][1] * a->m[2][0]);
    if (d < 0) s[0] = -s[0];
    scale->x = s[0], scale->y = s[1], scale->z = s[2];
    translation->x = a->_41, translation->y = a->_42, translation->z = a->_43;
    if (s[0] == 0 || s[1] == 0 || s[2] == 0) return D3DERR_INVALIDCALL;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a->m[i][j] / s[i];
    quaternion(rotation, r);
    return S_OK;
}

D3DXVECTOR3 *WINAPI D3DXVec3TransformCoord(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *a)
{
    float x = v->x, y = v->y, z = v->z, w = x * a->_14 + y * a->_24 + z * a->_34 + a->_44;
    out->x = (x * a->_11 + y * a->_21 + z * a->_31 + a->_41) / w;
    out->y = (x * a->_12 + y * a->_22 + z * a->_32 + a->_42) / w;
    out->z = (x * a->_13 + y * a->_23 + z * a->_33 + a->_43) / w;
    return out;
}

D3DXVECTOR3 *WINAPI D3DXVec3TransformNormal(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *a)
{
    float x = v->x, y = v->y, z = v->z;
    out->x = x * a->_11 + y * a->_21 + z * a->_31;
    out->y = x * a->_12 + y * a->_22 + z * a->_32;
    out->z = x * a->_13 + y * a->_23 + z * a->_33;
    return out;
}

D3DXVECTOR4 *WINAPI D3DXVec4TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR4 *in, UINT in_stride, const D3DXMATRIX *a, UINT count)
{
    for (UINT i = 0; i < count; i++) {
        const D3DXVECTOR4 v = *(const D3DXVECTOR4 *)((const char *)in + i * in_stride);
        D3DXVECTOR4 *r = (D3DXVECTOR4 *)((char *)out + i * out_stride);
        r->x = v.x * a->_11 + v.y * a->_21 + v.z * a->_31 + v.w * a->_41;
        r->y = v.x * a->_12 + v.y * a->_22 + v.z * a->_32 + v.w * a->_42;
        r->z = v.x * a->_13 + v.y * a->_23 + v.z * a->_33 + v.w * a->_43;
        r->w = v.x * a->_14 + v.y * a->_24 + v.z * a->_34 + v.w * a->_44;
    }
    return out;
}

HRESULT WINAPI D3DXComputeBoundingBox(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *low, D3DXVECTOR3 *high)
{
    if (!first || !low || !high) return D3DERR_INVALIDCALL;
    D3DXVECTOR3 a = *first, b = *first;
    for (DWORD i = 1; i < count; i++) {
        const D3DXVECTOR3 *v = (const D3DXVECTOR3 *)((const char *)first + i * stride);
        a.x = fminf(a.x, v->x), a.y = fminf(a.y, v->y), a.z = fminf(a.z, v->z);
        b.x = fmaxf(b.x, v->x), b.y = fmaxf(b.y, v->y), b.z = fmaxf(b.z, v->z);
    }
    *low = a, *high = b;
    return S_OK;
}

// The best profile that the compiler has for what the device can do.
LPCSTR WINAPI D3DXGetPixelShaderProfile(LPDIRECT3DDEVICE9 device)
{
    D3DCAPS9 caps;
    if (!device || FAILED(device->lpVtbl->GetDeviceCaps(device, &caps))) return NULL;
    switch (caps.PixelShaderVersion) {
    case D3DPS_VERSION(1, 1): return "ps_1_1";
    case D3DPS_VERSION(1, 2): return "ps_1_2";
    case D3DPS_VERSION(1, 3): return "ps_1_3";
    case D3DPS_VERSION(1, 4): return "ps_1_4";
    case D3DPS_VERSION(3, 0): return "ps_3_0";
    case D3DPS_VERSION(2, 0): break;
    default: return NULL;
    }
    const D3DPSHADERCAPS2_0 *two = &caps.PS20Caps;
    if (two->NumTemps >= 22 && (two->Caps & D3DPS20CAPS_ARBITRARYSWIZZLE) && (two->Caps & D3DPS20CAPS_GRADIENTINSTRUCTIONS) &&
        (two->Caps & D3DPS20CAPS_PREDICATION) && (two->Caps & D3DPS20CAPS_NODEPENDENTREADLIMIT) && (two->Caps & D3DPS20CAPS_NOTEXINSTRUCTIONLIMIT))
        return "ps_2_a";
    if (two->NumTemps >= 32 && (two->Caps & D3DPS20CAPS_NOTEXINSTRUCTIONLIMIT)) return "ps_2_b";
    return "ps_2_0";
}

LPCSTR WINAPI D3DXGetVertexShaderProfile(LPDIRECT3DDEVICE9 device)
{
    D3DCAPS9 caps;
    if (!device || FAILED(device->lpVtbl->GetDeviceCaps(device, &caps))) return NULL;
    switch (caps.VertexShaderVersion) {
    case D3DVS_VERSION(1, 1): return "vs_1_1";
    case D3DVS_VERSION(3, 0): return "vs_3_0";
    case D3DVS_VERSION(2, 0): break;
    default: return NULL;
    }
    const D3DVSHADERCAPS2_0 *two = &caps.VS20Caps;
    return two->NumTemps >= 13 && two->DynamicFlowControlDepth == 24 && (two->Caps & D3DVS20CAPS_PREDICATION) ? "vs_2_a" : "vs_2_0";
}

typedef HRESULT(WINAPI *compile_t)(LPCVOID, SIZE_T, LPCSTR, const D3DXMACRO *, LPD3DXINCLUDE, LPCSTR, LPCSTR, UINT, UINT, LPD3DXBUFFER *, LPD3DXBUFFER *);

// D3DXMACRO, ID3DXInclude and ID3DXBuffer are laid out like the newer compiler's D3D_SHADER_MACRO, ID3DInclude and
// ID3DBlob, and its first flags have the same values. The table of constants, which WPF doesn't ask for, isn't made.
HRESULT WINAPI D3DXCompileShader(LPCSTR source, UINT length, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR function,
                                 LPCSTR profile, DWORD flags, LPD3DXBUFFER *shader, LPD3DXBUFFER *errors, LPD3DXCONSTANTTABLE *table)
{
    static compile_t compile;
    if (shader) *shader = NULL;
    if (errors) *errors = NULL;
    if (table) {
        *table = NULL;
        return D3DERR_NOTAVAILABLE;
    }
    if (!compile) {
        HMODULE library = LoadLibraryW(L"d3dcompiler_47.dll");
        if (!library) library = LoadLibraryW(L"d3dcompiler_43.dll");
        if (library) compile = (compile_t)(void *)GetProcAddress(library, "D3DCompile");
        if (!compile) return D3DERR_NOTAVAILABLE;
    }
    return compile(source, length, NULL, defines, include, function, profile, flags, 0, shader, errors);
}
