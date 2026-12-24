// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// program.exe look FILE…   what d3dcompiler_47.dll says of shaders: reflection for Direct3D 11 and 12, disassembly, parts
// program.exe functions FILE   the other functions, on one shader
// program.exe arguments    what D3DCompile and the like refuse before they compile
// MAST_TEST_DLL names another DLL, to compare with.
#include <initguid.h>
#include <windows.h>
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <d3d12shader.h>
#include <stdio.h>
#include <string>
#include <type_traits>
typedef std::string S;
static HMODULE m;
template <class F> static F fn(const char *n) { F f = (F)(void *)GetProcAddress(m, n); if (!f) { printf("%s is absent\n", n); fflush(stdout); ExitProcess(1); } return f; }
static S load(const char *n) { S r; FILE *f = fopen(n, "rb"); if (!f) return r; char b[65536]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) r.append(b, k); fclose(f); return r; }
static const char *t(const char *s) { return s ? s : "(null)"; }
static unsigned sum(const void *p, size_t n) { unsigned h = 0x811C9DC5; for (size_t i = 0; i < n; i++) h = (h ^ ((const unsigned char *)p)[i]) * 0x01000193; return h; }
static void blob(const char *w, HRESULT h, ID3DBlob *b) { printf("%s %08lx", w, h); if (b) { printf(" %u %08x", (unsigned)b->GetBufferSize(), sum(b->GetBufferPointer(), b->GetBufferSize())); b->Release(); } printf("\n"); }

template <class T> static void type(T *y, int depth, const char *name) {
  typename std::remove_reference<decltype(*y)>::type *p = y;
  if (depth > 6) return;
  if constexpr (std::is_same<T, ID3D11ShaderReflectionType>::value) {
    D3D11_SHADER_TYPE_DESC d; memset(&d, 0xEE, sizeof d); HRESULT h = p->GetDesc(&d);
    printf("%*s type %s: %08lx", 6 + 2 * depth, "", name, h);
    if (SUCCEEDED(h)) printf(" class %d type %d %ux%u elements %u members %u offset %u name %s", d.Class, d.Type, d.Rows, d.Columns, d.Elements, d.Members, d.Offset, t(d.Name));
    ID3D11ShaderReflectionType *su = p->GetSubType(), *bc = p->GetBaseClass();
    printf(" | eq %08lx sub %d base %d ifs %u of %08lx impl %08lx", p->IsEqual(p), su != 0, bc != 0, p->GetNumInterfaces(), p->IsOfType(p), p->ImplementsInterface(p));
    if (su) { D3D11_SHADER_TYPE_DESC e; if (SUCCEEDED(su->GetDesc(&e))) printf(" subname %s", t(e.Name)); }
    if (bc) { D3D11_SHADER_TYPE_DESC e; HRESULT q = bc->GetDesc(&e); printf(" base %08lx %s", q, SUCCEEDED(q) ? t(e.Name) : "-"); }
    printf("\n");
    if (SUCCEEDED(h)) for (unsigned i = 0; i < d.Members + 1; i++) {
      const char *n = p->GetMemberTypeName(i); auto *q = p->GetMemberTypeByIndex(i); D3D11_SHADER_TYPE_DESC e;
      if (i == d.Members) { printf("%*s past: %s %d %08lx\n", 6 + 2 * depth, "", t(n), q != 0, q ? q->GetDesc(&e) : 1); break; }
      auto *b = n ? p->GetMemberTypeByName(n) : 0; printf("%*s byname %d eq %08lx\n", 6 + 2 * depth, "", b == q, q->IsEqual(b));
      type(q, depth + 1, t(n));
    }
  } else {
    D3D12_SHADER_TYPE_DESC d; memset(&d, 0xEE, sizeof d); HRESULT h = p->GetDesc(&d);
    printf("%*s type %s: %08lx", 6 + 2 * depth, "", name, h);
    if (SUCCEEDED(h)) printf(" class %d type %d %ux%u elements %u members %u offset %u name %s", d.Class, d.Type, d.Rows, d.Columns, d.Elements, d.Members, d.Offset, t(d.Name));
    printf("\n");
    if (SUCCEEDED(h)) for (unsigned i = 0; i < d.Members; i++) type(p->GetMemberTypeByIndex(i), depth + 1, t(p->GetMemberTypeName(i)));
  }
}
template <class V> static void variable(V *v, const char *how) {
  typename std::conditional<std::is_same<V, ID3D11ShaderReflectionVariable>::value, D3D11_SHADER_VARIABLE_DESC, D3D12_SHADER_VARIABLE_DESC>::type d; memset(&d, 0xEE, sizeof d);
  HRESULT h = v->GetDesc(&d); printf("    %s: %08lx", how, h);
  if (SUCCEEDED(h)) { printf(" %s offset %u size %u flags %x default %d", t(d.Name), d.StartOffset, d.Size, d.uFlags, d.DefaultValue != 0);
    if (d.DefaultValue) for (unsigned i = 0; i < d.Size; i++) printf("%s%02x", i % 4 ? "" : " ", ((unsigned char *)d.DefaultValue)[i]);
    printf(" tex %d %d samp %d %d", (int)d.StartTexture, (int)d.TextureSize, (int)d.StartSampler, (int)d.SamplerSize); }
  printf(" slot %d %d buffer %d\n", (int)v->GetInterfaceSlot(0), (int)v->GetInterfaceSlot(1), v->GetBuffer() != 0);
  type(v->GetType(), 0, "-");
}
template <class D> static void sig(const char *w, unsigned i, HRESULT h, D &p) {
  printf("  %s %u: %08lx", w, i, h);
  if (SUCCEEDED(h)) printf(" %s %u reg %d sv %d type %d mask %x rw %x stream %u minp %d", t(p.SemanticName), p.SemanticIndex, (int)p.Register, p.SystemValueType, p.ComponentType, p.Mask, p.ReadWriteMask, p.Stream, p.MinPrecision);
  printf("\n");
}
template <class R, class SD, class BD, class ID, class PD> static void reflect(R *r) {
  SD d; memset(&d, 0xEE, sizeof d); HRESULT h = r->GetDesc(&d); printf("desc %08lx\n", h);
  printf("version %x creator %s flags %x cbs %u res %u in %u out %u\n", d.Version, t(d.Creator), d.Flags, d.ConstantBuffers, d.BoundResources, d.InputParameters, d.OutputParameters);
  printf("ins %u temps %u arrays %u defs %u dcls %u\n", d.InstructionCount, d.TempRegisterCount, d.TempArrayCount, d.DefCount, d.DclCount);
  printf("tex %u %u %u %u %u float %u int %u uint %u flow %u %u macro %u array %u cut %u emit %u\n", d.TextureNormalInstructions, d.TextureLoadInstructions, d.TextureCompInstructions, d.TextureBiasInstructions, d.TextureGradientInstructions,
    d.FloatInstructionCount, d.IntInstructionCount, d.UintInstructionCount, d.StaticFlowControlCount, d.DynamicFlowControlCount, d.MacroInstructionCount, d.ArrayInstructionCount, d.CutInstructionCount, d.EmitInstructionCount);
  printf("gs %d %u patch %u inst %u cp %u hs %d %d %d barrier %u ilk %u store %u\n", d.GSOutputTopology, d.GSMaxOutputVertexCount, d.PatchConstantParameters, d.cGSInstanceCount, d.cControlPoints, d.InputPrimitive, d.HSOutputPrimitive, d.HSPartitioning, d.TessellatorDomain, d.cBarrierInstructions, d.cInterlockedInstructions);
  printf("store %u\n", d.cTextureStoreInstructions);
  UINT x = 77, y = 77, z = 77; UINT g = r->GetThreadGroupSize(&x, &y, &z); D3D_FEATURE_LEVEL fl = (D3D_FEATURE_LEVEL)0; h = r->GetMinFeatureLevel(&fl);
  printf("mov %u movc %u conv %u bit %u prim %d sample %d slots %u level %08lx %x group %u %u %u %u requires %llx\n", r->GetMovInstructionCount(), r->GetMovcInstructionCount(), r->GetConversionInstructionCount(), r->GetBitwiseInstructionCount(), r->GetGSInputPrimitive(), r->IsSampleFrequencyShader(), r->GetNumInterfaceSlots(), h, fl, g, x, y, z, (unsigned long long)r->GetRequiresFlags());
  for (unsigned i = 0; i <= d.ConstantBuffers; i++) {
    auto *b = r->GetConstantBufferByIndex(i); BD c; memset(&c, 0xEE, sizeof c); h = b->GetDesc(&c); printf("  buffer %u: %08lx", i, h);
    if (FAILED(h)) { printf(" var %08lx\n", b->GetVariableByIndex(0)->GetDesc(0)); continue; }
    printf(" %s type %d vars %u size %u flags %x byname %d\n", t(c.Name), c.Type, c.Variables, c.Size, c.uFlags, c.Name ? r->GetConstantBufferByName(c.Name) == b : -1);
    for (unsigned k = 0; k <= c.Variables; k++) { auto *v = b->GetVariableByIndex(k); variable(v, "var"); 
      if (k < c.Variables) { typename std::conditional<std::is_same<R, ID3D11ShaderReflection>::value, D3D11_SHADER_VARIABLE_DESC, D3D12_SHADER_VARIABLE_DESC>::type e; v->GetDesc(&e); if (e.Name) printf("    same %d %d\n", b->GetVariableByName(e.Name) == v, r->GetVariableByName(e.Name) == v); } }
  }
  for (unsigned i = 0; i <= d.BoundResources; i++) { ID b; memset(&b, 0xEE, sizeof b); h = r->GetResourceBindingDesc(i, &b); printf("  bind %u: %08lx", i, h);
    if (SUCCEEDED(h)) { printf(" %s type %d point %u count %u flags %x ret %d dim %d samples %u", t(b.Name), b.Type, b.BindPoint, b.BindCount, b.uFlags, b.ReturnType, b.Dimension, b.NumSamples);
      if constexpr (std::is_same<ID, D3D12_SHADER_INPUT_BIND_DESC>::value) printf(" space %u id %u", b.Space, b.uID);
      ID e; h = r->GetResourceBindingDescByName(b.Name, &e); printf(" again %08lx %u", h, e.BindPoint); }
    printf("\n"); }
  PD p;
  for (unsigned i = 0; i <= d.InputParameters; i++) { h = r->GetInputParameterDesc(i, &p); sig("in", i, h, p); }
  for (unsigned i = 0; i <= d.OutputParameters; i++) { h = r->GetOutputParameterDesc(i, &p); sig("out", i, h, p); }
  for (unsigned i = 0; i <= d.PatchConstantParameters; i++) { h = r->GetPatchConstantParameterDesc(i, &p); sig("patch", i, h, p); }
  { ID b; printf("none: %08lx %08lx %08lx %08lx\n", r->GetConstantBufferByName("nope")->GetDesc(0), r->GetVariableByName("nope")->GetDesc(0), r->GetResourceBindingDescByName("nope", &b), r->GetResourceBindingDesc(0, 0)); }
}

static ID3DBlob *text(const S &d, unsigned flags, HRESULT &h, const char *say = 0) { ID3DBlob *b = 0; h = fn<pD3DDisassemble>("D3DDisassemble")(d.data(), d.size(), flags, say, &b); return b; }
typedef HRESULT(WINAPI *Part)(LPCVOID, SIZE_T, D3D_BLOB_PART, UINT, ID3DBlob **);
typedef HRESULT(WINAPI *Set)(LPCVOID, SIZE_T, D3D_BLOB_PART, UINT, LPCVOID, SIZE_T, ID3DBlob **);
typedef HRESULT(WINAPI *Strip)(LPCVOID, SIZE_T, UINT, ID3DBlob **);
typedef HRESULT(WINAPI *Get)(LPCVOID, SIZE_T, ID3DBlob **);
typedef HRESULT(WINAPI *Reflect)(LPCVOID, SIZE_T, REFIID, void **);
static void look(const char *file) {
  S d = load(file); HRESULT h; char w[40]; ID3DBlob *b;
  printf("==== %s, %u bytes\n", file, (unsigned)d.size());
  ID3D11ShaderReflection *r = 0; h = fn<Reflect>("D3DReflect")(d.data(), d.size(), IID_ID3D11ShaderReflection, (void **)&r); printf("reflect 11 %08lx %d\n", h, r != 0);
  if (r) { reflect<ID3D11ShaderReflection, D3D11_SHADER_DESC, D3D11_SHADER_BUFFER_DESC, D3D11_SHADER_INPUT_BIND_DESC, D3D11_SIGNATURE_PARAMETER_DESC>(r); printf("release %lu\n", r->Release()); }
  ID3D12ShaderReflection *q = 0; h = fn<Reflect>("D3DReflect")(d.data(), d.size(), IID_ID3D12ShaderReflection, (void **)&q); printf("reflect 12 %08lx %d\n", h, q != 0);
  if (q) { reflect<ID3D12ShaderReflection, D3D12_SHADER_DESC, D3D12_SHADER_BUFFER_DESC, D3D12_SHADER_INPUT_BIND_DESC, D3D12_SIGNATURE_PARAMETER_DESC>(q); printf("release %lu\n", q->Release()); }
  static const unsigned whole[] = {0, 0xA6}, other[] = {1, 2, 4, 5, 0x10, 0x20, 0x24, 0x35, 0x40, 0x41, 0x80, 0x100};
  for (unsigned f : whole) { b = text(d, f, h); printf("disassemble %x: %08lx\n", f, h); if (b) { printf("%s<<\n", (char *)b->GetBufferPointer()); b->Release(); } }
  for (unsigned f : other) { b = text(d, f, h); sprintf(w, "disassemble %x:", f); blob(w, h, b); }
  static const int kinds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 0x8000, 0x8001};
  for (int k : kinds) { b = 0; sprintf(w, "part %x", k); h = fn<Part>("D3DGetBlobPart")(d.data(), d.size(), (D3D_BLOB_PART)k, 0, &b); blob(w, h, b); }
  for (unsigned f = 0; f < 17; f++) { b = 0; sprintf(w, "strip %x", f); h = fn<Strip>("D3DStripShader")(d.data(), d.size(), f, &b); blob(w, h, b); }
  for (const char *n : {"D3DGetInputSignatureBlob", "D3DGetOutputSignatureBlob", "D3DGetInputAndOutputSignatureBlob", "D3DGetDebugInfo"}) { b = 0; h = fn<Get>(n)(d.data(), d.size(), &b); blob(n, h, b); }
}
static void functions(const char *file) {
  S d = load(file); HRESULT h; ID3DBlob *b = 0, *c = 0; char w[40];
  auto create = fn<HRESULT(WINAPI *)(SIZE_T, ID3DBlob **)>("D3DCreateBlob");
  h = create(10, &b); void *q = 0; printf("create %08lx %u zero %d", h, (unsigned)b->GetBufferSize(), ((char *)b->GetBufferPointer())[3]); h = b->QueryInterface(IID_IUnknown, &q); printf(" same %08lx %d", h, q == b); h = b->QueryInterface(IID_ID3D11ShaderReflection, &q); printf(" other %08lx %d", h, q != 0); printf(" %lu %lu\n", b->Release(), b->Release());
  printf("create nowhere %08lx\n", create(1, 0));
  for (int k : {0, 5, 11, 12, 13}) { b = 0; sprintf(w, "set %x", k); h = fn<Set>("D3DSetBlobPart")(d.data(), d.size(), (D3D_BLOB_PART)k, 0, "0123456", 7, &b); if (b) { c = 0; HRESULT g = fn<Part>("D3DGetBlobPart")(b->GetBufferPointer(), b->GetBufferSize(), (D3D_BLOB_PART)k, 0, &c); blob("  back", g, c); } blob(w, h, b); }
  S x = d; x[x.size() - 1] ^= 1; void *r = 0; printf("changed: reflect %08lx", fn<Reflect>("D3DReflect")(x.data(), x.size(), IID_ID3D11ShaderReflection, &r)); b = text(x, 0, h); printf(" disassemble %08lx %d", h, b != 0); x = d.substr(0, d.size() - 4); printf(" cut: reflect %08lx", fn<Reflect>("D3DReflect")(x.data(), x.size(), IID_ID3D11ShaderReflection, &r)); b = text(x, 0, h); printf(" disassemble %08lx %d\n", h, b != 0);
  WCHAR f[300], dir[260]; GetTempPathW(260, dir); swprintf(f, 300, L"%lsshader.bin", dir); DeleteFileW(f);
  auto put = fn<HRESULT(WINAPI *)(ID3DBlob *, LPCWSTR, BOOL)>("D3DWriteBlobToFile"); auto read = fn<HRESULT(WINAPI *)(LPCWSTR, ID3DBlob **)>("D3DReadFileToBlob");
  b = 0; printf("read none %08lx %d", read(f, &b), b != 0); create(5, &b); memcpy(b->GetBufferPointer(), "hello", 5); h = put(b, f, FALSE); printf(" write %08lx", h); h = put(b, f, FALSE); printf(" again %08lx", h); h = put(b, f, TRUE); printf(" over %08lx\n", h); b->Release(); b = 0; h = read(f, &b); blob("read", h, b); DeleteFileW(f);
  auto region = fn<HRESULT(WINAPI *)(LPCVOID, SIZE_T, UINT, LPCSTR, SIZE_T, SIZE_T, SIZE_T *, ID3DBlob **)>("D3DDisassembleRegion");
  static const unsigned rg[][3] = {{0x40, 0, 3}, {0x64, 0x40, 4}, {0x40, 0x42, 2}, {0x60, 0x140, 60}, {0x40, 0xFFFFFF, 3}};
  for (auto &i : rg) { b = 0; SIZE_T e = 0x7777; h = region(d.data(), d.size(), i[0], 0, i[1], i[2], &e, &b); printf("region %x %x %x: %08lx end %x\n", i[0], i[1], i[2], h, (unsigned)e); if (b) { printf("%s<<\n", (char *)b->GetBufferPointer()); b->Release(); } }
  b = text(d, 0, h, "a comment\nof two lines"); S y = (char *)b->GetBufferPointer(); printf("comment %08lx %.120s<<\n", h, y.c_str()); b->Release();
  SIZE_T of[8] = {0}, all = 0; h = fn<HRESULT(WINAPI *)(LPCVOID, SIZE_T, UINT, SIZE_T, SIZE_T, SIZE_T *, SIZE_T *)>("D3DGetTraceInstructionOffsets")(d.data(), d.size(), 0, 1, 7, of, &all); printf("offsets %08lx of %u:", h, (unsigned)all); for (auto i : of) printf(" %x", (unsigned)i); printf("\n");
  // Two reflections of one shader have equal types; a variable's isn't another's.
  ID3D11ShaderReflection *u = 0, *v = 0; fn<Reflect>("D3DReflect")(d.data(), d.size(), IID_ID3D11ShaderReflection, (void **)&u); fn<Reflect>("D3DReflect")(d.data(), d.size(), IID_ID3D11ShaderReflection, (void **)&v);
  auto *a = u->GetVariableByName("world")->GetType(); printf("types %08lx %08lx %08lx\n", a->IsEqual(v->GetVariableByName("world")->GetType()), a->IsEqual(u->GetVariableByName("light")->GetType()), a->IsOfType(a)); u->Release(); v->Release();
}
static void line(const char *w, HRESULT h, ID3DBlob *b, ID3DBlob *e) { printf("%-22s %08lx %d", w, h, b != 0); if (e) { S s((char *)e->GetBufferPointer()); printf(" %s", s.substr(0, s.find('\n')).c_str()); e->Release(); } if (b) b->Release(); printf("\n"); }
static void arguments() {
  auto comp = fn<pD3DCompile>("D3DCompile"); auto comp2 = fn<HRESULT(WINAPI *)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, UINT, LPCVOID, SIZE_T, ID3DBlob **, ID3DBlob **)>("D3DCompile2");
  auto file = fn<HRESULT(WINAPI *)(LPCWSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **)>("D3DCompileFromFile");
  const char *s = "float4 main() : SV_Target { return 1; }"; size_t z = strlen(s); ID3DBlob *b, *e; HRESULT h;
  for (const char *x : {"ps_1_1", "ps_1_4", "ps_2_x", "ps_4_2", "ps_5_2", "ps_6_0", "ps_5_0 ", "PS_5_0", "vs_1_4", "vs_4_0_level_9_2", "gs_3_0", "hs_4_0", "cs_3_0", "xx_5_0", ""}) { b = e = 0; h = comp(s, z, "n", 0, 0, "main", x, 0, 0, &b, &e); line(x, h, b, e); }
  b = e = 0; h = comp(0, 0, "n", 0, 0, "main", "ps_5_0", 0, 0, &b, &e); line("no source", h, b, e); b = e = 0; h = comp(s, z, "n", 0, 0, 0, "ps_5_0", 0, 0, &b, &e); line("no entry", h, b, e);
  b = e = 0; h = comp2(s, z, "n", 0, 0, "main", "ps_5_0", 0, 0, 8, 0, 0, &b, &e); line("secondary flags 8", h, b, e); b = e = 0; h = comp2(s, z, "n", 0, 0, "main", "ps_5_0", 0, 0, 0, "x", 1, &b, &e); line("secondary data", h, b, e);
  b = e = 0; h = file(L"no such file.hlsl", 0, 0, "main", "ps_5_0", 0, 0, &b, &e); line("no file", h, b, e); b = e = 0; h = file(0, 0, 0, "main", "ps_5_0", 0, 0, &b, &e); line("no name", h, b, e);
}
int main(int c, char **v) {
  const char *n = getenv("MAST_TEST_DLL"); m = LoadLibraryA(n && *n ? n : "d3dcompiler_47.dll"); if (!m || c < 2) { printf("no DLL: %lu\n", GetLastError()); return 1; }
  if (S(v[1]) == "look") for (int i = 2; i < c; i++) look(v[i]);
  if (S(v[1]) == "functions") functions(v[2]);
  if (S(v[1]) == "arguments") arguments();
  printf("%s: done\n", v[1]);
}
