// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// draw.exe 9|11|words: with 9 and 11 d3dcompiler_47.dll compiles shaders, Direct3D draws with them into 8 by 8 pixels of
// floats, and each pixel has to have what the same sums give here. So the compiler, the engine that takes its code and the
// GPU all agree with C++. With 11 vertices also go through a geometry shader and through tessellation, and a compute
// shader counts. With words nothing is drawn: what the compiler's functions say of errors, macros and included files.
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3d11shader.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

struct Four { float v[4]; };
static Four four(double a, double b, double c, double d) { return {{float(a), float(b), float(c), float(d)}}; }
static const int EDGE = 8;

// What the shaders read: k, a matrix whose element of row r and column c is m[r][c], an array, a number, a vector.
static const float K[4] = {0.5f, -1.25f, 2.0f, 3.5f};
static const float M[4][4] = {{1, 2, 3, 4}, {0.5f, -1, 0.25f, 2}, {3, 0, -2, 1}, {0, 1, 0.5f, -0.5f}};
static const float A[4][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {-1, -2, -3, -4}, {0.5f, 0.25f, 0.125f, 0}};
static const int N = 3;
static const float Z[3] = {0.1f, 0.2f, 0.3f};
// The texture is 4 by 4, and each texel says where it is.
static Four texel(int x, int y) { return four(x / 4.0, y / 4.0, (x + y) / 8.0, 1); }

struct Case { const char *name; int least; const char *code; std::function<Four(double, double)> want; };
static double frac(double x) { return x - floor(x); }
static double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

static const Case cases[] = {
  {"numbers", 20, "return float4(t * k.xy + k.zw, t.x / (t.y + 1), 1 - t.x * t.y);",
   [](double x, double y) { return four(x * K[0] + K[2], y * K[1] + K[3], x / (y + 1), 1 - x * y); }},
  {"order of numbers", 20, "float4 r = t.xyxy; r.zw = r.wz; r.xz += k.wx; r = r.wzyx; return r * float4(1, 2, 3, 4);",
   [](double x, double y) { return four(x, 2 * (y + K[0]), 3 * y, 4 * (x + K[3])); }},
  {"matrices", 20, "float4 v = float4(t, 1, k.x); return mul(m, v) + mul(v, m) + float4(m[1].xyz, m._m23) + m._12_21_33_44;",
   [](double x, double y) {
     double v[4] = {x, y, 1, K[0]}, r[4];
     for (int i = 0; i < 4; i++) { r[i] = 0; for (int j = 0; j < 4; j++) r[i] += M[i][j] * v[j] + v[j] * M[j][i]; }
     return four(r[0] + M[1][0] + M[0][1], r[1] + M[1][1] + M[1][0], r[2] + M[1][2] + M[2][2], r[3] + M[2][3] + M[3][3]); }},
  {"small matrices", 20, "float2x3 q = {t.x, 1, 2, t.y, 3, 4}; float3x2 p = transpose(q); float2x2 s = mul(q, p); return float4(s[0], s[1]) + determinant(s).xxxx;",
   [](double x, double y) { double a = x * x + 5, b = x * y + 11, d = y * y + 25, e = a * d - b * b; return four(a + e, b + e, b + e, d + e); }},
  {"a choice", 20, "return t.x > t.y ? float4(t, 1, 2) : k;",
   [](double x, double y) { return x > y ? four(x, y, 1, 2) : four(K[0], K[1], K[2], K[3]); }},
  {"branches", 20, "float4 r = 0; if (t.x > .5) { r.x = 1; if (t.y > .25) r.y = t.y * 2; else r.y = -1; } else if (t.y < .75) r = k; else r.zw = t; return r;",
   [](double x, double y) { return x > .5 ? four(1, y > .25 ? y * 2 : -1, 0, 0) : y < .75 ? four(K[0], K[1], K[2], K[3]) : four(0, 0, x, y); }},
  {"a loop", 20, "float4 r = 0; for (int i = 0; i < 4; i++) r += a[i] * (t.x + i); return r;",
   [](double x, double) { double r[4] = {}; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) r[j] += A[i][j] * (x + i); return four(r[0], r[1], r[2], r[3]); }},
  {"a loop of unknown length", 30, "float4 r = t.xyxy; [loop] for (int i = 0; i < n; i++) { r = r * r + k; if (r.x > 3) break; } return r;",
   [](double x, double y) { double r[4] = {x, y, x, y}; for (int i = 0; i < N; i++) { for (int j = 0; j < 4; j++) r[j] = r[j] * r[j] + K[j]; if (r[0] > 3) break; } return four(r[0], r[1], r[2], r[3]); }},
  {"while, and going on", 30, "float s = 0; int i = 0; while (i < 9) { i++; if (i == 4) continue; s += t.x * i; if (s > 5) break; } return float4(s, i, 0, 1);",
   [](double x, double) { double s = 0; int i = 0; while (i < 9) { i++; if (i == 4) continue; s += x * i; if (s > 5) break; } return four(s, i, 0, 1); }},
  {"a block that may break, and what follows it", 30, "float s = 0; int i = 0; [loop] while (i <= n) { { float2 p = k.xw * (float)i * t.x; if (!all(p < 3)) { break; } s += p.y + 1; } i = i + 1; } return float4(s, i, 0, 1);",
   [](double x, double) { double s = 0; int i = 0; while (i <= N) { double p = K[0] * i * x, q = K[3] * i * x; if (!(p < 3 && q < 3)) break; s += q + 1; i++; } return four(s, i, 0, 1); }},
  {"blocks in blocks that may go on", 30, "float s = 0; int i = 0; [loop] while (i < n + 5) { i++; { { if (i * t.x > 2) { s += 10; continue; } s += 1; } s += 100; } s += 1000; } return float4(s, i, 0, 1);",
   [](double x, double) { double s = 0; int i = 0; while (i < N + 5) { i++; if (i * x > 2) { s += 10; continue; } s += 1101; } return four(s, i, 0, 1); }},
  {"a loop in a loop that returns", 30, "return float4(sought(t.x * 20), sorted(t.y * 8), 0, 1);",
   [](double x, double y) { auto sought = [](double e) { double s = 0; for (int i = 0; i < N + 1; i++) for (int j = 0; j < N; j++) { s += i + j; if (s > e) return s * 100 + i; } return s; };
     auto sorted = [](double e) { double s = 0; for (int i = 0; i < 4; i++) { int w = int(e) + i; if (w == 2) continue; if (w == 5) return s + 50; s += w; s += 100; } return s; }; return four(sought(x * 20), sorted(y * 8), 0, 1); }},
  {"rounds one after another that return", 30, "return float4(beside(t.x * 6), first(t.y), 0, 1);",
   [](double x, double y) { auto beside = [](double e) { for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) if (i * 2 + j > e) return i * 10 + j; return 99; };
     return four(beside(x * 6), y > .5 ? 7 : 2, 0, 1); }},
  {"functions", 20, "return float4(area(t, k.xy), twice(t.y), more(t.x), P.y);",
   [](double x, double y) { return four(fabs(x * K[1] - y * K[0]), 2 * y, x + 1 + 2 * x, 0.75); }},
  {"structures", 20, "S s = made(t); S u = s; u.b[1].x += 1; return float4(s.a, u.b[1]) + s.b[0].xyxy;",
   [](double x, double y) { return four(x + x * 2, y + y * 2, x * 3 + 1 + x * 2, y * 3 + y * 2); }},
  {"sine and powers", 20, "return float4(sin(t.x * 9 - 4), cos(t.y * 7), pow(t.x + .5, 2.5), exp2(t.y) + log2(t.x + 1));",
   [](double x, double y) { return four(sin(x * 9 - 4), cos(y * 7), pow(x + .5, 2.5), exp2(y) + log2(x + 1)); }},
  {"vectors", 20, "float3 v = float3(t, 1), w = k.xyz; return float4(cross(v, w), dot(v, w)) + float4(normalize(v), length(w)) + reflect(v, float3(0, 1, 0)).xyzz;",
   [](double x, double y) {
     double w[3] = {K[0], K[1], K[2]}, l = sqrt(x * x + y * y + 1);
     return four(y * w[2] - w[1] + x / l + x, w[0] - x * w[2] + y / l - y, x * w[1] - y * w[0] + 1 / l + 1, x * w[0] + y * w[1] + w[2] + sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]) + 1); }},
  {"rounding", 20, "float4 v = float4(t * 7, -t * 5); return floor(v) + ceil(v.wzyx) * 10 + frac(v) + trunc(v) * 100 + saturate(v.x) + sign(v);",
   [](double x, double y) {
     double v[4] = {x * 7, y * 7, -x * 5, -y * 5}, r[4];
     for (int i = 0; i < 4; i++) r[i] = floor(v[i]) + ceil(v[3 - i]) * 10 + frac(v[i]) + trunc(v[i]) * 100 + clamp01(v[0]) + (v[i] > 0 ? 1 : v[i] < 0 ? -1 : 0);
     return four(r[0], r[1], r[2], r[3]); }},
  {"between", 20, "return float4(lerp(k.x, k.y, t.x), smoothstep(.2, .8, t.y), step(.5, t.x), clamp(t.y * 4, 1, 3)) + min(t.x, t.y) * max(t.x, .5) + fmod(t.x * 5, 2) + abs(t.y - .5);",
   [](double x, double y) {
     double s = clamp01((y - .2) / .6), e = std::min(x, y) * std::max(x, .5) + fmod(x * 5, 2) + fabs(y - .5), c = y * 4;
     return four(K[0] + (K[1] - K[0]) * x + e, s * s * (3 - 2 * s) + e, (x >= .5) + e, (c < 1 ? 1 : c > 3 ? 3 : c) + e); }},
  {"angles", 20, "return float4(atan2(t.y - .3, t.x - .6), asin(t.x * 2 - 1), acos(t.y * 2 - 1), tan(t.x)) + float4(radians(t.y * 90), degrees(t.x), sinh(t.y), tanh(t.x));",
   [](double x, double y) { const double P = 3.14159265358979; return four(atan2(y - .3, x - .6) + y * P / 2, asin(x * 2 - 1) + x * 180 / P, acos(y * 2 - 1) + sinh(y), tan(x) + tanh(x)); }},
  {"a table", 20, "return table[2] * t.x + table[(int)(t.y * 4)];",
   [](double x, double y) { static const double T[4][4] = {{1, 0, 0, 0}, {0, 2, 0, 0}, {0, 0, 3, 0}, {4, 4, 4, 4}}; const double *q = T[int(y * 4)]; return four(q[0], q[1], 3 * x + q[2], q[3]); }},
  {"a place in an array", 40, "float4 b[3]; for (int i = 0; i < 3; i++) b[i] = a[i] + i; b[(uint)(t.x * 3)].y = t.y; return b[(uint)(t.y * 3)];",
   [](double x, double y) { double b[3][4]; for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) b[i][j] = A[i][j] + i; b[int(x * 3)][1] = y; double *q = b[int(y * 3)]; return four(q[0], q[1], q[2], q[3]); }},
  {"a texture", 20, "return tex2D(s, t) + tex2D(s, t.yx) * 2;",
   [](double x, double y) { Four a = texel(int(x * 4), int(y * 4)), b = texel(int(y * 4), int(x * 4)); return four(a.v[0] + 2 * b.v[0], a.v[1] + 2 * b.v[1], a.v[2] + 2 * b.v[2], 3); }},
  {"a texture in its perspective", 20, "return tex2Dproj(s, float4(t * 2, 0, 2));", [](double x, double y) { return texel(int(x * 4), int(y * 4)); }},
  {"a texture at a level", 30, "return tex2Dlod(s, float4(t, 0, 0)) + tex2Dgrad(s, t, 0, 0) * k.z;",
   [](double x, double y) { Four a = texel(int(x * 4), int(y * 4)); return four(a.v[0] * 3, a.v[1] * 3, a.v[2] * 3, 3); }},
  {"a texture in a structure", 20, "return at(kept, t) + at(same(kept), t.yx) * 2;",
   [](double x, double y) { Four a = texel(int(x * 4), int(y * 4)), b = texel(int(y * 4), int(x * 4)); return four(a.v[0] + 2 * b.v[0], a.v[1] + 2 * b.v[1], a.v[2] + 2 * b.v[2], 3); }},
  {"structures with textures in an array", 20, "Kept q[2] = {kept, kept}; touch(q[1]); float4 r = 0; for (int i = 0; i < 2; i++) r += at(q[i], t) * (i + 1); return r;",
   [](double x, double y) { Four a = texel(int(x * 4), int(y * 4)); return four(3 * a.v[0], 3 * a.v[1], 3 * a.v[2], 3); }},
  {"a texture's structure in a loop that is left", 30, "return summed(kept, t, 9) + summed(kept, t.yx, -1) * k.z;",
   [](double x, double y) { Four a = texel(int(x * 4), int(y * 4)); return four(3 * a.v[0] - 2, 3 * a.v[1] - 2, 3 * a.v[2] - 2, 1); }},
  {"slopes", 30, "return float4(ddx(t.x * 8), ddy(t.y * 16), fwidth(t.x * 24), 1);", [](double, double) { return four(1, 2, 3, 1); }},
  {"nothing drawn", 20, "clip(t.x - .5); return 1;", [](double x, double) { return x < .5 ? four(-9, -9, -9, -9) : four(1, 1, 1, 1); }},
  {"whole numbers", 20, "int i = t.x * 9; int j = 7 - i; return float4(i, j, i * j, (int)(t.y * -5));",
   [](double x, double y) { int i = int(x * 9), j = 7 - i; return four(i, j, i * j, int(y * -5)); }},
  {"bits", 40, "uint i = t.x * 200, j = t.y * 99; int q = -(int)i; return float4(i & j, (i | 5) ^ j, (i << 3) >> 1, q >> 2) + float4(i % 7, i / (j + 1), q / 3, q % 5) + (~j & 15);",
   [](double x, double y) { unsigned i = unsigned(x * 200), j = unsigned(y * 99); int q = -int(i); double e = ~j & 15; return four((i & j) + i % 7 + e, ((i | 5) ^ j) + i / (j + 1) + e, ((i << 3) >> 1) + double(q / 3) + e, (q >> 2) + double(q % 5) + e); }},
  {"bits of floats", 40, "return float4(asfloat(asint(t.x) + 2), asuint(1.0) >> 23, (asuint(t.y) & 0x7F800000) == 0, 1);",
   [](double x, double) { float f = float(x); int i; memcpy(&i, &f, 4); i += 2; memcpy(&f, &i, 4); return four(f, 127, 0, 1); }},
  {"switch", 40, "float4 r = 1; switch ((int)(t.x * 5)) { case 0: r = k; break; case 1: case 2: r.x = t.y; break; case 3: return -r; default: r.w = 7; } return r;",
   [](double x, double y) { switch (int(x * 5)) { case 0: return four(K[0], K[1], K[2], K[3]); case 1: case 2: return four(y, 1, 1, 1); case 3: return four(-1, -1, -1, -1); } return four(1, 1, 1, 7); }},
  {"counting bits", 50, "uint i = t.x * 250; return float4(countbits(i), firstbithigh(i | 1), firstbitlow(i | 256), reversebits(i) >> 24);",
   [](double x, double) { unsigned i = unsigned(x * 250), c = 0, r = 0, h = 0, l = 0; for (int b = 0; b < 8; b++) { c += i >> b & 1; r |= (i >> b & 1) << (7 - b); } for (int b = 0; b < 9; b++) if ((i | 1) >> b & 1) h = b; for (int b = 8; b >= 0; b--) if ((i | 256) >> b & 1) l = b; return four(c, h, l, r); }},
};
static const char *before =
  "#ifndef MODEL\n#error no MODEL\n#endif\n"
  "#if MODEL >= 40\ncbuffer C : register(b0) { float4 k; row_major float4x4 m; float4 a[4]; int n; float3 z; }\n"
  "#else\nfloat4 k : register(c0); row_major float4x4 m : register(c1); float4 a[4] : register(c5); int n : register(c9); float3 z : register(c10);\n#endif\n"
  "sampler2D s : register(s0);\n"
  // As ReShade writes its effects: a texture and its sampler go through the shader in a structure.
  "#if MODEL >= 40\nTexture2D<float4> T0 : register(t0); SamplerState S0 : register(s0);\nstruct Kept { Texture2D<float4> t; SamplerState s; }; static const Kept kept = {T0, S0};\n"
  "#define LOD(q, c) q.t.SampleLevel(q.s, c, 0)\n"
  "#else\nstruct Kept { sampler2D s; }; static const Kept kept = {s};\n#define LOD(q, c) tex2Dlod(q.s, float4(c, 0, 0))\n#endif\n"
  "#if MODEL >= 40\nfloat4 at(Kept q, float2 c) { return LOD(q, c); }\n#else\nfloat4 at(Kept q, float2 c) { return tex2D(q.s, c); }\n#endif\n"
  "Kept same(Kept q) { Kept r = q; return r; }\nvoid touch(inout Kept q) { q.s = q.s; }\n"
  "#if MODEL >= 30\nfloat4 summed(Kept q, float2 c, float end) { float4 r = 0; if (end < 0) return -1; for (int i = 0; i < n; i++) { r += LOD(q, c); if (r.w > end) break; } return r; }\n#endif\n"
  "#define JOINED(x, y) x##y\n#define P JOINED(half_, way)\n"
  "static const float2 half_way = {0.5, 0.75};\n"
  "static const float4 table[4] = {{1, 0, 0, 0}, {0, 2, 0, 0}, {0, 0, 3, 0}, {4, 4, 4, 4}};\n"
  "struct S { float2 a; float2 b[2]; };\n"
  "S made(float2 t) { S s; s.a = t; s.b[0] = t * 2; s.b[1] = t * 3; return s; }\n"
  "float area(float2 a, float2 b) { return abs(a.x * b.y - a.y * b.x); }\n"
  "float twice(float x) { x *= 2; return x; }\n"
  "#if MODEL >= 30\nfloat beside(float e) { [unroll] for (int i = 0; i < 4; i++) [unroll] for (int j = 0; j < 2; j++) { if (i * 2 + j > e) return i * 10 + j; } return 99; }\n"
  "float first(float e) { if (e > .5) return 7; for (int i = 0; i < 4; i++) { if (i >= 2) return i; } return 9; }\n#endif\n"
  "#if MODEL >= 30\nfloat sought(float e) { float s = 0; for (int i = 0; i < n + 1; i++) for (int j = 0; j < n; j++) { s += i + j; if (s > e) return s * 100 + i; } return s; }\n"
  "float sorted(float e) { float s = 0; for (int i = 0; i < 4; i++) { int w = (int)e + i; switch (w) { case 2: continue; case 5: return s + 50; default: s += w; break; } s += 100; } return s; }\n#endif\n"
  "void both(inout float x, out float y) { x += 1; y = 2 * (x - 1); }\n"
  "float more(float x) { float y; both(x, y); return x + y; }\n";

static int failed, done;
static std::string source(const Case &c) {
  // From model 4 on what a pixel shader reads has to be where the stage before wrote it, so the position comes first.
  return std::string(before) + "float4 main(\n#if MODEL >= 40\nfloat4 place : SV_Position,\n#endif\nfloat2 t : TEXCOORD0) : COLOR0 {\n  " + c.code + "\n}\n";
}
static ID3DBlob *compiled(const std::string &text, const char *entry, const char *target, int model, UINT flags = 0) {
  char number[8]; sprintf(number, "%d", model);
  D3D_SHADER_MACRO macros[] = {{"MODEL", number}, {nullptr, nullptr}};
  ID3DBlob *code = nullptr, *errors = nullptr;
  HRESULT hr = D3DCompile(text.data(), text.size(), "draw.hlsl", macros, nullptr, entry, target, flags, 0, &code, &errors);
  if (FAILED(hr)) { printf("%s %s: 0x%08lx %s\n", target, entry, (unsigned long)hr, errors ? (const char *)errors->GetBufferPointer() : ""); failed++; }
  if (errors) errors->Release();
  return code;
}
static void compare(const Case &c, const char *how, const float *data, size_t pitch) {
  for (int y = 0; y < EDGE; y++) for (int x = 0; x < EDGE; x++) {
    const float *have = reinterpret_cast<const float *>(reinterpret_cast<const char *>(data) + y * pitch) + 4 * x;
    Four want = c.want((x + .5) / EDGE, (y + .5) / EDGE);
    for (int i = 0; i < 4; i++) if (!(fabs(have[i] - want.v[i]) <= 2e-3 * std::max(1.0f, fabsf(want.v[i])))) {
      printf("%s, %s: pixel %d,%d has %g %g %g %g, not %g %g %g %g\n", c.name, how, x, y, have[0], have[1], have[2], have[3], want.v[0], want.v[1], want.v[2], want.v[3]);
      failed++; return;
    }
  }
  done++;
}
#define MUST(call) do { HRESULT hr_ = (call); if (FAILED(hr_)) { printf("line %d: 0x%08lx " #call "\n", __LINE__, (unsigned long)hr_); exit(1); } } while (0)

static void nine() {
  HWND window = CreateWindowA("STATIC", "shaders", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
  IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
  if (!d3d) { printf("no Direct3D 9\n"); exit(1); }
  D3DPRESENT_PARAMETERS p{}; p.Windowed = TRUE; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.BackBufferWidth = p.BackBufferHeight = 64;
  IDirect3DDevice9 *d; MUST(d3d->CreateDevice(0, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING, &p, &d));
  IDirect3DTexture9 *target, *texture; IDirect3DSurface9 *surface, *copy;
  MUST(d->CreateTexture(EDGE, EDGE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A32B32G32R32F, D3DPOOL_DEFAULT, &target, nullptr)); MUST(target->GetSurfaceLevel(0, &surface));
  MUST(d->CreateOffscreenPlainSurface(EDGE, EDGE, D3DFMT_A32B32G32R32F, D3DPOOL_SYSTEMMEM, &copy, nullptr));
  MUST(d->CreateTexture(4, 4, 1, 0, D3DFMT_A32B32G32R32F, D3DPOOL_MANAGED, &texture, nullptr));
  D3DLOCKED_RECT r; MUST(texture->LockRect(0, &r, nullptr, 0));
  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { Four t = texel(x, y); memcpy((char *)r.pBits + y * r.Pitch + 16 * x, &t, 16); }
  texture->UnlockRect(0);
  float c[11][4] = {}; memcpy(c[0], K, 16); memcpy(c[1], M, 64); memcpy(c[5], A, 64); c[9][0] = N; memcpy(c[10], Z, 12);
  static const float corners[3][4] = {{-1, 1, 0, 1}, {3, 1, 0, 1}, {-1, -3, 0, 1}};
  const std::string vertex = "void main(float4 p : POSITION, out float4 o : POSITION, out float2 t : TEXCOORD0) { o = p + float4(-.125, .125, 0, 0); t = p.xy * float2(.5, -.5) + .5; }";
  for (int model : {20, 21, 22, 30}) for (const Case &one : cases) {
    if (one.least > model && !(one.least == 30 && model == 21 && !strcmp(one.name, "slopes")) || one.least >= 40) continue;
    const char *vs = model == 30 ? "vs_3_0" : model == 21 ? "vs_2_a" : model == 22 ? "vs_1_1" : "vs_2_0", *ps = model == 30 ? "ps_3_0" : model == 21 ? "ps_2_a" : model == 22 ? "ps_2_b" : "ps_2_0";
    ID3DBlob *v = compiled(vertex, "main", vs, model), *q = compiled(source(one), "main", ps, model);
    if (!v || !q) { printf("%s, %s: not compiled\n", one.name, ps); continue; }
    IDirect3DVertexShader9 *a; IDirect3DPixelShader9 *b;
    MUST(d->CreateVertexShader((const DWORD *)v->GetBufferPointer(), &a)); MUST(d->CreatePixelShader((const DWORD *)q->GetBufferPointer(), &b));
    MUST(d->SetRenderTarget(0, surface)); MUST(d->BeginScene());
    D3DVIEWPORT9 view = {0, 0, EDGE, EDGE, 0, 1}; MUST(d->SetViewport(&view));
    for (int y = 0; y < 1; y++) MUST(d->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1, 0));
    MUST(d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)); MUST(d->SetRenderState(D3DRS_ZENABLE, FALSE));
    MUST(d->SetTexture(0, texture)); for (auto s : {D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER}) MUST(d->SetSamplerState(0, s, D3DTEXF_POINT));
    MUST(d->SetFVF(D3DFVF_XYZW)); MUST(d->SetVertexShader(a)); MUST(d->SetPixelShader(b)); MUST(d->SetPixelShaderConstantF(0, c[0], 11));
    int whole[4] = {N, 0, 1, 0}; MUST(d->SetPixelShaderConstantI(0, whole, 1));
    MUST(d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, corners, 16)); MUST(d->EndScene());
    MUST(d->GetRenderTargetData(surface, copy)); MUST(copy->LockRect(&r, nullptr, D3DLOCK_READONLY));
    // What isn't drawn was cleared to 0 here.
    if (!strcmp(one.name, "nothing drawn")) for (int y = 0; y < EDGE; y++) for (int x = 0; x < EDGE / 2; x++) for (int i = 0; i < 4; i++) { float *at = (float *)((char *)r.pBits + y * r.Pitch) + 4 * x + i; if (*at == 0) *at = -9; }
    compare(one, ps, (const float *)r.pBits, r.Pitch); copy->UnlockRect(); a->Release(); b->Release(); v->Release(); q->Release();
  }
}

static const char *stages = R"(
struct V { float4 p : SV_Position; float2 t : TEXCOORD0; };
V vertex(float4 p : POSITION) { V v; v.p = p; v.t = p.xy * float2(.5, -.5) + .5; return v; }
V corner(uint i : SV_VertexID) { V v; v.t = float2(i & 1, i >> 1); v.p = float4(v.t * float2(2, -2) + float2(-1, 1), 0, 1); return v; }
[maxvertexcount(4)] void geometry(triangle V i[3], uint which : SV_PrimitiveID, inout TriangleStream<V> o) {
  for (int k = 0; k < 4; k++) { V v; v.t = float2(k & 1, k / 2); v.p = float4(v.t.x * 2 - 1, 1 - v.t.y * 2, i[0].p.z, 1); o.Append(v); }
  o.RestartStrip();
}
struct T { float edge[4] : SV_TessFactor; float inside[2] : SV_InsideTessFactor; };
T factors(InputPatch<V, 4> p) { T t; t.edge[0] = t.edge[1] = t.edge[2] = t.edge[3] = 3; t.inside[0] = t.inside[1] = 2; return t; }
[domain("quad")] [partitioning("integer")] [outputtopology("triangle_cw")] [outputcontrolpoints(4)] [patchconstantfunc("factors")]
V hull(InputPatch<V, 4> p, uint i : SV_OutputControlPointID) { return p[i]; }
[domain("quad")] V domain(T t, float2 at : SV_DomainLocation, const OutputPatch<V, 4> p) {
  V v; v.p = lerp(lerp(p[0].p, p[1].p, at.x), lerp(p[2].p, p[3].p, at.x), at.y); v.t = lerp(lerp(p[0].t, p[1].t, at.x), lerp(p[2].t, p[3].t, at.x), at.y); return v;
}
)";
static const char *compute = R"(
struct Row { uint sum; uint most; float3 where; };
RWStructuredBuffer<Row> rows : register(u0); RWByteAddressBuffer raw : register(u1); groupshared uint shared_sum, shared_most;
[numthreads(4, 2, 1)] void main(uint3 g : SV_GroupID, uint i : SV_GroupIndex, uint3 d : SV_DispatchThreadID) {
  if (i == 0) { shared_sum = 0; shared_most = 0; }
  GroupMemoryBarrierWithGroupSync();
  uint was; InterlockedAdd(shared_sum, i + g.x, was); InterlockedMax(shared_most, d.x * d.y);
  GroupMemoryBarrierWithGroupSync();
  if (i == 7) { Row r; r.sum = shared_sum; r.most = shared_most; r.where = float3(d) / 2; rows[g.x] = r; }
  raw.InterlockedAdd(0, 1); raw.Store2(16 + 8 * (g.x * 8 + i), uint2(i, g.x) * 3);
}
)";
static void eleven() {
  ID3D11Device *d; ID3D11DeviceContext *c; D3D_FEATURE_LEVEL level;
  MUST(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &level, &c));
  D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = EDGE; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_RENDER_TARGET;
  ID3D11Texture2D *target, *copy, *texture; MUST(d->CreateTexture2D(&td, nullptr, &target));
  td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; MUST(d->CreateTexture2D(&td, nullptr, &copy));
  Four all[16]; for (int i = 0; i < 16; i++) all[i] = texel(i % 4, i / 4);
  D3D11_SUBRESOURCE_DATA with{all, 64, 0}; td.Width = td.Height = 4; td.Usage = D3D11_USAGE_DEFAULT; td.CPUAccessFlags = 0; td.BindFlags = D3D11_BIND_SHADER_RESOURCE; MUST(d->CreateTexture2D(&td, &with, &texture));
  ID3D11RenderTargetView *view; ID3D11ShaderResourceView *seen; MUST(d->CreateRenderTargetView(target, nullptr, &view)); MUST(d->CreateShaderResourceView(texture, nullptr, &seen));
  D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sd.MaxLOD = 100; sd.ComparisonFunc = D3D11_COMPARISON_NEVER; ID3D11SamplerState *sampler; MUST(d->CreateSamplerState(&sd, &sampler));
  struct { float k[4], m[4][4], a[4][4]; int n; float z[3]; } values; memcpy(values.k, K, 16); memcpy(values.m, M, 64); memcpy(values.a, A, 64); values.n = N; memcpy(values.z, Z, 12);
  D3D11_BUFFER_DESC bd{sizeof values, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; with = {&values, 0, 0}; ID3D11Buffer *constants, *corners; MUST(d->CreateBuffer(&bd, &with, &constants));
  static const float points[3][4] = {{-1, 1, 0, 1}, {3, 1, 0, 1}, {-1, -3, 0, 1}}; bd.ByteWidth = sizeof points; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; with = {points, 0, 0}; MUST(d->CreateBuffer(&bd, &with, &corners));
  D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; ID3D11RasterizerState *raster; MUST(d->CreateRasterizerState(&rd, &raster));
  D3D11_VIEWPORT port{0, 0, EDGE, EDGE, 0, 1};
  auto draw = [&](const Case &one, const char *how, ID3DBlob *v, ID3DBlob *p, int way, ID3DBlob *g = nullptr, ID3DBlob *h = nullptr, ID3DBlob *e = nullptr) {
    ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11GeometryShader *gs = nullptr; ID3D11HullShader *hs = nullptr; ID3D11DomainShader *ds = nullptr; ID3D11InputLayout *layout = nullptr;
    MUST(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs)); MUST(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps));
    if (g) MUST(d->CreateGeometryShader(g->GetBufferPointer(), g->GetBufferSize(), nullptr, &gs));
    if (h) { MUST(d->CreateHullShader(h->GetBufferPointer(), h->GetBufferSize(), nullptr, &hs)); MUST(d->CreateDomainShader(e->GetBufferPointer(), e->GetBufferSize(), nullptr, &ds)); }
    D3D11_INPUT_ELEMENT_DESC in{"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}; if (way != 2) MUST(d->CreateInputLayout(&in, 1, v->GetBufferPointer(), v->GetBufferSize(), &layout));
    float none[4] = {-9, -9, -9, -9}; c->ClearRenderTargetView(view, none); c->OMSetRenderTargets(1, &view, nullptr); c->RSSetViewports(1, &port); c->RSSetState(raster);
    UINT stride = 16, zero = 0; c->IASetInputLayout(layout); c->IASetVertexBuffers(0, 1, &corners, &stride, &zero); c->IASetPrimitiveTopology(way == 2 ? D3D11_PRIMITIVE_TOPOLOGY_4_CONTROL_POINT_PATCHLIST : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vs, nullptr, 0); c->GSSetShader(gs, nullptr, 0); c->HSSetShader(hs, nullptr, 0); c->DSSetShader(ds, nullptr, 0); c->PSSetShader(ps, nullptr, 0);
    c->PSSetConstantBuffers(0, 1, &constants); c->PSSetShaderResources(0, 1, &seen); c->PSSetSamplers(0, 1, &sampler); c->Draw(way == 2 ? 4 : 3, 0);
    c->CopyResource(copy, target); D3D11_MAPPED_SUBRESOURCE map; MUST(c->Map(copy, 0, D3D11_MAP_READ, 0, &map)); compare(one, how, (const float *)map.pData, map.RowPitch); c->Unmap(copy, 0);
    vs->Release(); ps->Release(); if (gs) gs->Release(); if (hs) hs->Release(), ds->Release(); if (layout) layout->Release();
  };
  for (int model : {40, 41, 50}) {
    const char *vs = model == 40 ? "vs_4_0" : model == 41 ? "vs_4_1" : "vs_5_0", *ps = model == 40 ? "ps_4_0" : model == 41 ? "ps_4_1" : "ps_5_0", *gs = model == 40 ? "gs_4_0" : model == 41 ? "gs_4_1" : "gs_5_0";
    ID3DBlob *v = compiled(stages, "vertex", vs, model), *g = compiled(stages, "geometry", gs, model); if (!v || !g) continue;
    for (const Case &one : cases) {
      if (one.least > model) continue;
      ID3DBlob *p = compiled(source(one), "main", ps, model); if (!p) { printf("%s, %s: not compiled\n", one.name, ps); continue; }
      draw(one, ps, v, p, 0);
      if (&one < cases + 3) draw(one, gs, v, p, 1, g);
      p->Release();
    }
    ID3DBlob *plain = compiled(source(cases[2]), "main", ps, model, D3DCOMPILE_SKIP_OPTIMIZATION | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR); if (plain) draw(cases[2], "without tidying", v, plain, 0);
  }
  ID3DBlob *v = compiled(stages, "corner", "vs_5_0", 50), *h = compiled(stages, "hull", "hs_5_0", 50), *e = compiled(stages, "domain", "ds_5_0", 50), *p = compiled(source(cases[0]), "main", "ps_5_0", 50);
  if (v && h && e && p) draw(cases[0], "tessellated", v, p, 2, nullptr, h, e);
  if (ID3DBlob *q = compiled(compute, "main", "cs_5_0", 50)) {
    ID3D11ComputeShader *cs; MUST(d->CreateComputeShader(q->GetBufferPointer(), q->GetBufferSize(), nullptr, &cs));
    ID3D11Buffer *b[2], *back[2]; ID3D11UnorderedAccessView *u[2]; UINT sizes[2] = {3 * 20, 16 + 8 * 24};
    for (int i = 0; i < 2; i++) {
      D3D11_BUFFER_DESC x{sizes[i], D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, UINT(i ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS : D3D11_RESOURCE_MISC_BUFFER_STRUCTURED), UINT(i ? 0 : 20)};
      std::vector<char> zero(sizes[i]); D3D11_SUBRESOURCE_DATA start{zero.data(), 0, 0}; MUST(d->CreateBuffer(&x, &start, &b[i]));
      D3D11_UNORDERED_ACCESS_VIEW_DESC y{}; y.ViewDimension = D3D11_UAV_DIMENSION_BUFFER; y.Format = i ? DXGI_FORMAT_R32_TYPELESS : DXGI_FORMAT_UNKNOWN; y.Buffer.NumElements = i ? sizes[i] / 4 : 3; y.Buffer.Flags = i ? D3D11_BUFFER_UAV_FLAG_RAW : 0; MUST(d->CreateUnorderedAccessView(b[i], &y, &u[i]));
      x = {sizes[i], D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0}; MUST(d->CreateBuffer(&x, nullptr, &back[i]));
    }
    c->CSSetShader(cs, nullptr, 0); c->CSSetUnorderedAccessViews(0, 2, u, nullptr); c->Dispatch(3, 1, 1); for (int i = 0; i < 2; i++) c->CopyResource(back[i], b[i]);
    D3D11_MAPPED_SUBRESOURCE map; MUST(c->Map(back[0], 0, D3D11_MAP_READ, 0, &map)); const UINT *w = (const UINT *)map.pData; const float *f = (const float *)map.pData; bool good = true;
    for (UINT i = 0; i < 3; i++) good = good && w[5 * i] == 28 + 8 * i && w[5 * i + 1] == 4 * i + 3 && f[5 * i + 2] == (4 * i + 3) / 2.0f && f[5 * i + 3] == .5f && f[5 * i + 4] == 0;
    c->Unmap(back[0], 0); MUST(c->Map(back[1], 0, D3D11_MAP_READ, 0, &map)); w = (const UINT *)map.pData; good = good && w[0] == 24;
    for (UINT i = 0; i < 24; i++) good = good && w[4 + 2 * i] == i % 8 * 3 && w[5 + 2 * i] == i / 8 * 3;
    c->Unmap(back[1], 0); if (good) done++; else { failed++; printf("the compute shader's sums are wrong\n"); }
  }
}
static void is(const char *what, bool right, const std::string &have = "") {
  if (right) done++; else { failed++; printf("%s: wrong: %s\n", what, have.c_str()); }
}
static std::string taken(ID3DBlob *&b) {
  std::string t; if (b) t.assign((const char *)b->GetBufferPointer(), b->GetBufferSize()), b->Release(), b = nullptr;
  while (!t.empty() && !t.back()) t.pop_back();
  return t;
}
struct Files : ID3DInclude {
  int opened = 0, closed = 0;
  HRESULT WINAPI Open(D3D_INCLUDE_TYPE, LPCSTR name, LPCVOID parent, LPCVOID *data, UINT *size) {
    static const char *one = "#include \"two\"\nfloat4 f() { return TWO; }\n", *two = "#define TWO 2\n";
    const char *t = !strcmp(name, "one") ? one : !strcmp(name, "two") && parent == one ? two : nullptr;
    if (!t) return E_FAIL;
    *data = t; *size = strlen(t); opened++; return S_OK;
  }
  HRESULT WINAPI Close(LPCVOID) { closed++; return S_OK; }
};
static void words() {
  const std::string good = "float4 main() : SV_Target { return V; }\n";
  D3D_SHADER_MACRO v[] = {{"V", "0.5"}, {nullptr, nullptr}};
  ID3DBlob *code = nullptr, *errors = nullptr; Files files; std::string t;
  auto go = [&](const std::string &text, const char *target, UINT flags = 0, ID3DInclude *includes = nullptr, const char *entry = "main") {
    HRESULT hr = D3DCompile(text.data(), text.size(), "words.hlsl", v, includes, entry, target, flags, 0, &code, &errors); t = taken(errors); return hr; };
  auto ends = [&](const char *with) { size_t n = strlen(with); return t.size() >= n && !t.compare(t.size() - n, n, with); };
  is("a macro", go(good, "ps_5_0") == S_OK && code && t.empty(), t); taken(code);
  is("no such name", go("float4 main() : SV_Target {\n  return y; }", "ps_4_0") == E_FAIL && !code && t.find("words.hlsl(2,10): error X3004: undeclared identifier 'y'\n") != t.npos, t);
  is("no such entry", go(good, "ps_4_0", 0, nullptr, "other") == E_FAIL && t == "error X3501: 'other': entrypoint not found\n", t);
  is("no such target", go(good, "ps_9_9") == HRESULT(0x8876086C) && t == "error X3506: unrecognized compiler target 'ps_9_9'\n", t);
  const std::string narrower = "float4 main(float4 c : C) : SV_Target {\n float2 r = c; return r.xyxy; }";
  is("a warning", go(narrower, "ps_4_0") == S_OK && ends("): warning X3206: implicit truncation of vector type\n"), t); taken(code);
  is("a warning as an error", go(narrower, "ps_4_0", D3DCOMPILE_WARNINGS_ARE_ERRORS) == HRESULT(0x88760B59) && !code && ends("): error X3206: implicit truncation of vector type\n"), t);
  is("a warning that is turned off", go("#pragma warning(disable: 3206)\n" + narrower, "ps_4_0") == S_OK && t.empty(), t); taken(code);
  is("#error", go("a\n#error some text\n", "ps_4_0") == E_FAIL && ends("words.hlsl(2,2-6): error: some text\n"), t);
  // What an #if says: `?:` binds weaker than all else and from the right, a character is its code, and what is left over is an error.
  for (auto &c : std::vector<std::pair<const char *, int>>{ { "0?0:1", 1 }, { "1?0:1", 0 }, { "(0?0:1)", 1 }, { "0?1:0?0:1", 1 }, { "1||0?1:0", 1 }, { "2==1+1?1:0", 1 }, { "'a'==97", 1 }, { "'+'==43", 1 }, { "1 0", -1 }, { "1?1", -1 }, { "", -1 } }) {
    HRESULT hr = go(std::string("#if ") + c.first + "\nfloat4 main() : SV_Target { return 1; }\n#else\nfloat4 main() : SV_Target { return no; }\n#endif\n", "ps_4_0");
    is(c.first, c.second < 0 ? hr == E_FAIL && t.find("X3004") == t.npos : c.second ? hr == S_OK : hr == E_FAIL && t.find("X3004") != t.npos, t); taken(code);
  }
  // Which texture it is has to be known by now: picked by a number of the draw, or never given, it is an error at the call.
  const std::string things = "Texture2D<float4> A, B; SamplerState S; int n; struct Q { Texture2D<float4> t; SamplerState s; }; static const Q a = {A, S}, b = {B, S}; static const Texture2D<float4> c = B;\n"
    "float4 at(Q q) { return q.t.SampleLevel(q.s, .5, 0); }\nQ pick(int i) { if (i == 1) return a; return b; }\nfloat4 main() : SV_Target {\n";
  for (auto &c : std::vector<std::pair<const char *, bool>>{ { "return at(pick(1)) + at(pick(0)) + c.Load(0);", true }, { "Q q = a; q = b; return at(q);", true }, { "Q q[2] = {a, b}; return at(q[1]);", true },
      { "return at(pick(n));", false }, { "Q q; return at(q);", false }, { "Q q = a; if (n) q = b; return at(q);", false }, { "Q q[2] = {a, b}; return at(q[n]);", false },
      { "Q q = a; float4 r = 0; for (int i = 0; i < n; i++) { r += at(q); q = b; } return r;", false }, { "Q q = a; switch (n) { case 1: q = b; break; default: break; } return at(q);", false } })
    for (const char *target : {"ps_4_0", "ps_5_0"}) {
      HRESULT hr = go(things + c.first + " }\n", target);
      is(c.first, c.second ? hr == S_OK && t.empty() : hr == E_FAIL && !code && ends((std::string("): error X4532: cannot map expression to ") + target + " instruction set\n").c_str()), t); taken(code);
    }
  const std::string uses = "#include \"one\"\nfloat4 main() : SV_Target { return f(); }\n";
  is("included files", go(uses, "ps_4_0", 0, &files) == S_OK && files.opened == 2 && files.closed == 2, t); taken(code);
  is("no handler", go(uses, "ps_4_0") == E_FAIL && t.find("(1,10-14): error X1505: ") != t.npos, t);
  is("no such file", go("#include \"none\"\n", "ps_4_0", 0, &files) == E_FAIL && ends("(1,10-15): error X1507: failed to open source file: 'none'\n"), t);
  const std::string text = "x V\n#include \"one\"\n#define F(a, b) a##b + #a\n\n\nF(q,2);\n";
  HRESULT hr = D3DPreprocess(text.data(), text.size(), "words.hlsl", v, &files, &code, &errors); t = taken(code);
  size_t at = t.find("words.hlsl\"\n"); std::string rest = at == t.npos ? t : t.substr(at + 12); at = rest.rfind("#line"); if (at != rest.npos) at = rest.find('\n', at);
  is("preprocessing", hr == S_OK && !t.find("#line 1 \"") && !rest.find("x 0.5 \n\n\n#line 1 \"one\"\n\n\n#line 1 \"two\"\n") && rest.find("float4 f ( ) { return 2 ; } \n") != rest.npos && at != rest.npos && rest.substr(at) == "\nq2 + \"q\" ; \n", t); taken(errors);
  CreateDirectoryA("words", nullptr);
  auto put = [](const char *name, const char *what) { FILE *f = fopen(name, "wb"); fputs(what, f); fclose(f); };
  put("words\\main.hlsl", "#include \"more.h\"\nfloat4 main() : SV_Target { return W; }\n"); put("words\\more.h", "#define W V\n");
  hr = D3DCompileFromFile(L"words\\main.hlsl", v, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &code, &errors); t = taken(errors);
  is("a file", hr == S_OK && code, t);
  ID3D11ShaderReflection *r = nullptr; D3D11_SHADER_DESC d{};
  hr = code ? D3DReflect(code->GetBufferPointer(), code->GetBufferSize(), IID_ID3D11ShaderReflection, (void **)&r) : E_FAIL; if (r) r->GetDesc(&d), r->Release();
  is("what it made", hr == S_OK && d.Version == 0x50 && d.OutputParameters == 1 && d.InstructionCount == 2, d.Creator ? d.Creator : ""); taken(code);
}
int main(int count, char **words) {
  if (count > 1 && !strcmp(words[1], "9")) nine(); else if (count > 1 && !strcmp(words[1], "words")) ::words(); else eleven();
  printf("%d right, %d wrong: %s\n", done, failed, failed ? "FAILED" : "done");
  return failed != 0;
}
