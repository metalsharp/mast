// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/rpc.cpp: rpcrt4.dll's bindings, servers and NDR. The format strings of the interface are written by hand
// from Microsoft's "RPC NDR Engine" pages, since no MIDL compiler is at hand.
#include "check.h"
#include <rpc.h>
#include <rpcndr.h>

typedef std::vector<unsigned char> Bytes;
static void word(Bytes &f, unsigned v) { f.push_back((unsigned char)v); f.push_back((unsigned char)(v >> 8)); }
static void put(Bytes &f, std::initializer_list<int> v) { for (int x : v) f.push_back((unsigned char)x); }

struct Node { long value; Node *next; wchar_t *name; };
struct Choice { short kind; union { long l; double d; wchar_t *t; }; };
static handle_t seen;
static int closed;

// The server's procedures.
static long Add(handle_t h, long a, long b, long *c, double d, float f) { seen = h; *c += (long)(d * 2 + f * 4); return a + b; }
static long Sum(handle_t, long n, long *a, long *twice, wchar_t *name, wchar_t **answer) {
    long t = 0; for (long i = 0; i < n; i++) { t += a[i]; twice[i] = 2 * a[i]; }
    *answer = NULL;
    if (name) { size_t k = wcslen(name); *answer = (wchar_t *)CoTaskMemAlloc(2 * (k + 2)); (*answer)[0] = L'>'; wcscpy(*answer + 1, name); }
    return t;
}
static long Walk(handle_t, Node *n, Node **copy) {
    long t = 0;
    for (; n; n = n->next) { t = t * 10 + n->value; Node *c = (Node *)CoTaskMemAlloc(sizeof(Node)); c->value = n->value + 1; c->next = NULL; c->name = NULL; if (n->name) { c->name = (wchar_t *)CoTaskMemAlloc(2 * wcslen(n->name) + 2); wcscpy(c->name, n->name); } *copy = c; copy = &c->next; }
    return t;
}
static long Open(handle_t, void **context) { *context = new long(100); return 0; }
static long Use(void **context, long v) { return *(long *)*context += v; }
static long Close(void **context) { delete (long *)*context; *context = NULL; closed++; return 0; }
static long Pick(handle_t, Choice *c) { if (c->kind == 1) c->l *= 2; else if (c->kind == 2) c->d /= 2; else { c->t = (wchar_t *)CoTaskMemAlloc(8); wcscpy(c->t, L"leg"); } return c->kind; }
static long Text(handle_t, BSTR a, BSTR *b) { std::wstring t = a ? a : L"none"; t += L"?"; *b = SysAllocStringLen(t.data(), (UINT)t.size()); return SysStringLen(a); }
static long Stop(handle_t) { RpcMgmtStopServerListening(NULL); return (long)GetCurrentProcessId(); }

// Only x86 has these laid out by their pointers.
struct Pair { long value; wchar_t *name; };
struct Row { long count; Pair pairs[1]; };
struct Big { long value; wchar_t *names[2]; long more; wchar_t *last; };
static long Pairs(handle_t, long n, Pair *p) { long t = 0; for (long i = 0; i < n; i++) { t += p[i].value * (p[i].name ? (long)wcslen(p[i].name) : 100); p[i].value = -p[i].value; if (p[i].name) p[i].name[0] = L'!'; } return t; }
static long Rows(handle_t h, Row *r) { return Pairs(h, r->count, r->pairs); }
static long Value(handle_t, Big b, long v) { return b.value + b.more + v + (wcscmp(b.names[0], L"one") || b.names[1] || wcscmp(b.last, L"last") ? 0 : 1000); }
static float Half(handle_t, double d) { return (float)(d / 2); }

static void *__RPC_USER take(size_t n) { return CoTaskMemAlloc(n); }
static void __RPC_USER give(void *p) { CoTaskMemFree(p); }

static const UUID ID = {0x4B1D7C10, 0x6A5E, 0x4F0B, {0x9A, 0x31, 0x52, 0x0C, 0x77, 0xE4, 0x10, 0x21}};
static const RPC_SYNTAX_IDENTIFIER NDR = {{0x8A885D04, 0x1CEB, 0x11C9, {0x9F, 0xE8, 0x08, 0x00, 0x2B, 0x10, 0x48, 0x60}}, {2, 0}};
static Bytes types, procs;
static const int COUNT = sizeof(void *) == 8 ? 10 : 14;
static unsigned short offsets[COUNT];
static SERVER_ROUTINE routines[] = {(SERVER_ROUTINE)Add, (SERVER_ROUTINE)Sum, (SERVER_ROUTINE)Walk, (SERVER_ROUTINE)Open, (SERVER_ROUTINE)Use, (SERVER_ROUTINE)Close, (SERVER_ROUTINE)Pick, (SERVER_ROUTINE)Text, (SERVER_ROUTINE)Stop, (SERVER_ROUTINE)Pick,
    (SERVER_ROUTINE)Pairs, (SERVER_ROUTINE)Rows, (SERVER_ROUTINE)Value, (SERVER_ROUTINE)Half};
static RPC_DISPATCH_FUNCTION calls[COUNT];
static RPC_DISPATCH_TABLE table = {COUNT, calls, 0};
static MIDL_SERVER_INFO server;
static RPC_SERVER_INTERFACE spec;
static MIDL_STUB_DESC stub;
static const USER_MARSHAL_ROUTINE_QUADRUPLE users[] = {{(USER_MARSHAL_SIZING_ROUTINE)BSTR_UserSize, (USER_MARSHAL_MARSHALLING_ROUTINE)BSTR_UserMarshal, (USER_MARSHAL_UNMARSHALLING_ROUTINE)BSTR_UserUnmarshal, (USER_MARSHAL_FREEING_ROUTINE)BSTR_UserFree}};
// A failure of a call is its result, as comm_status and fault_status on the procedure make it.
static COMM_FAULT_OFFSETS faults[COUNT];

// A parameter's attributes, the bytes that it has on x86's stack, its type.
struct Parameter { int marks, size, type; };
static const int P = sizeof(void *);
static void procedure(int number, bool context, std::initializer_list<Parameter> list) {
    // Behind a primitive handle; a context handle is a parameter itself. x64 has 8 bytes for each.
    int at = context ? 0 : P, stack = at;
    for (const Parameter &p : list) stack += P == 8 ? 8 : (p.size + 3) / 4 * 4;
    offsets[number] = (unsigned short)procs.size();
    put(procs, {0, 0x68, 0, 0, 0, 0}); word(procs, number); word(procs, stack);
    if (context) put(procs, {0x30, 0x80, 0, 0, 0, 0}); else put(procs, {0x32, 0, 0, 0});
    put(procs, {0, 0, 0, 0, 0x46, (int)list.size(), 10, 1, 0, 0, 0, 0, 0, 0, 0, 0});
    for (const Parameter &p : list) { word(procs, p.marks); word(procs, at); word(procs, p.type); at += P == 8 ? 8 : (p.size + 3) / 4 * 4; }
}
static void offset(int to) { word(types, (unsigned)(to - (int)types.size())); }
static int type(std::initializer_list<int> v) { int at = (int)types.size(); put(types, v); return at; }
static void describe() {
    if (!types.empty()) return;
    type({0, 0});
    int text = type({0x12, 8, 0x25, 0x5C});                                      // a unique text
    int longs = type({0x1B, 3, 4, 0, 0x28, 0, P, 0, 1, 0, 8, 0x5B});             // longs, as many as the second argument says
    int texts = type({0x11, 0x14}); offset(text);                                // a ref to a unique text
#ifdef _WIN64
    int node = type({0x1A, 3, 24, 0, 0, 0, 8, 0, 8, 0x40, 0x36, 0x36, 0x5C, 0x5B}); // Node
    type({0x12, 0}); offset(node); type({0x12, 8, 0x25, 0x5C});                  // its two pointers
#else
    int node = type({0x16, 3, 12, 0, 0x4B, 0x5C, 0x46, 0x5C, 4, 0, 4, 0, 0x12, 0}); offset(node); // plain bytes, with a layout
    type({0x46, 0x5C, 8, 0, 8, 0, 0x12, 8, 0x25, 0x5C, 0x5B, 8, 8, 8, 0x5C, 0x5B});
#endif
    int next = type({0x12, 0}); offset(node); int nodes = type({0x11, 0x14}); offset(next);
    int context = type({0x30, 0xA0, 0, 0});
    int choice = type({0x1A, 7, 16, 0, 0, 0, 0, 0, 6, 0x4C, 6}); offset(choice + 14); type({0x5B});
    type({0x2B, 6, 6, 0, 0xF8, 0xFF, 1, 0, 2, 0});                               // its union, by the short 8 before it
    type({8, 0, 3, 0, 1, 0, 0, 0, 8, 0x80, 2, 0, 0, 0, 12, 0x80, 3, 0, 0, 0}); offset(text); type({0xFF, 0xFF});
    // Choice again, as a structure with a union at its end: 2 bytes are copied, and the union is at 8.
    int hard = type({0xB1, 7, 16, 0, 0, 0, 0, 0, 0xFF, 0xFF, 2, 0, 8, 0}); offset(choice + 14); type({6, 0x5C, 0x5C, 0x5B});
    int bstr = type({0xB4, 0x83, 0, 0, P, 0, 0, 0, 0, 0});
    const int in = 0x48, inout = 0x158, back = 0x70;
    procedure(0, false, {{in, 4, 8}, {in, 4, 8}, {inout, 4, 8}, {in, 8, 12}, {in, 4, 10}, {back, 4, 8}});
    procedure(1, false, {{in, 4, 8}, {0x10B, 4, longs}, {0x113, 4, longs}, {0xB, 4, text}, {0x13, 4, texts}, {back, 4, 8}});
    procedure(2, false, {{0x10B, 4, node}, {0x13, 4, nodes}, {back, 4, 8}});
    procedure(3, false, {{0x110, 4, context}, {back, 4, 8}});
    procedure(4, true, {{0x118, 4, context}, {in, 4, 8}, {back, 4, 8}});
    procedure(5, true, {{0x118, 4, context}, {back, 4, 8}});
    procedure(6, false, {{0x11B, 4, choice}, {back, 4, 8}});
    procedure(7, false, {{0x8B, 4, bstr}, {0x2113, 4, bstr}, {back, 4, 8}});
    procedure(8, false, {{back, 4, 8}});
    procedure(9, false, {{0x11B, 4, hard}, {back, 4, 8}});
#ifndef _WIN64
    // Pairs, as many as the second argument says: in each a pointer at 4.
    int pairs = type({0x1B, 3, 8, 0, 0x28, 0, 4, 0, 1, 0, 0x4B, 0x5C, 0x48, 0x49, 8, 0, 0, 0, 1, 0, 4, 0, 4, 0, 0x12, 8, 0x25, 0x5C, 0x5B, 8, 8, 0x5B});
    // The same at the end of a structure, as many as the long 4 before them says, listed by the structure.
    int tail = type({0x1B, 3, 8, 0, 8, 0, 0xFC, 0xFF, 1, 0, 8, 8, 0x5C, 0x5B});
    int row = type({0x18, 3, 4, 0}); offset(tail); type({0x4B, 0x5C, 0x48, 0x49, 8, 0, 4, 0, 1, 0, 4, 0, 4, 0, 0x12, 8, 0x25, 0x5C, 0x5B, 8, 0x5C, 0x5B});
    // Two texts in a fixed array at 4, and another from the end.
    int big = type({0x16, 3, 20, 0, 0x4B, 0x5C, 0x47, 0x5C, 2, 0, 4, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0x12, 8, 0x25, 0x5C, 0x46, 0x5C, 0xFC, 0xFF, 0xFC, 0xFF, 0x12, 8, 0x25, 0x5C, 0x5B, 8, 8, 8, 8, 8, 0x5B});
    procedure(10, false, {{in, 4, 8}, {0x11B, 4, pairs}, {back, 4, 8}});
    procedure(11, false, {{0x10B, 4, row}, {back, 4, 8}});
    procedure(12, false, {{0x8B, 20, big}, {in, 4, 8}, {back, 4, 8}});
    procedure(13, false, {{in, 8, 12}, {back, 4, 10}});
#endif
    for (auto &c : calls) c = NdrServerCall2;
    for (auto &f : faults) { f.CommOffset = -1; f.FaultOffset = -1; }
    spec.Length = sizeof spec; spec.InterfaceId.SyntaxGUID = ID; spec.InterfaceId.SyntaxVersion.MajorVersion = 1; spec.TransferSyntax = NDR; spec.DispatchTable = &table; spec.InterpreterInfo = &server;
    stub.RpcInterfaceInformation = &spec; stub.pfnAllocate = take; stub.pfnFree = give; stub.pFormatTypes = types.data(); stub.fCheckBounds = 1; stub.Version = 0x50002; stub.aUserMarshalQuadruple = users; stub.CommFaultOffsets = faults; stub.mFlags = 1;
    server.pStubDesc = &stub; server.DispatchTable = routines; server.ProcString = procs.data(); server.FmtStringOffset = offsets;
}
#ifdef _WIN64
#define CALL(n, ...) ((long)NdrClientCall2(&stub, procs.data() + offsets[n], __VA_ARGS__).Simple)
#else
// A stub for x86 says where its own arguments are.
template <class... T> static long CALL(int n, T... a) {
    long words[32] = {}, *p = words;
    int each[] = {(memcpy(p, &a, sizeof a), p += (sizeof a + 3) / 4, 0)...}; (void)each;
    return (long)NdrClientCall2(&stub, procs.data() + offsets[n], (unsigned char *)words).Simple;
}
#endif

static handle_t bind(const wchar_t *protocol, const wchar_t *endpoint) {
    RPC_WSTR t; handle_t h = NULL;
    IS(RpcStringBindingComposeW(NULL, (RPC_WSTR)protocol, NULL, (RPC_WSTR)endpoint, NULL, &t), RPC_S_OK); IS(RpcBindingFromStringBindingW(t, &h), RPC_S_OK); RpcStringFreeW(&t); return h;
}
static void exercise(handle_t h) {
    long c = 1; IS(CALL(0, h, -5, 7, &c, 2.5, 0.25f), 2); IS(c, 7);
    long a[] = {1, 2, 3}, tw[] = {0, 0, 0, 77}; wchar_t *t = NULL;
    IS(CALL(1, h, 3, a, tw, L"Bo", &t), 6); CHECK(tw[0] == 2 && tw[2] == 6 && tw[3] == 77); TEXT_IS(t, L">Bo"); CoTaskMemFree(t); t = (wchar_t *)1;
    IS(CALL(1, h, 0, a, tw, NULL, &t), 0); CHECK(!t);
    // More than one message each way.
    std::vector<long> big(20000), two(20000); long want = 0; for (size_t i = 0; i < big.size(); i++) { big[i] = (long)i * 3; want += big[i]; }
    IS(CALL(1, h, (long)big.size(), big.data(), two.data(), NULL, &t), want); CHECK(two[19999] == 2 * big[19999] && two[1] == 6);
    wchar_t one[] = L"one", three[] = L"three"; Node z = {3, NULL, three}, y = {2, &z, NULL}, x = {1, &y, one}, *copy = NULL;
    IS(CALL(2, h, &x, &copy), 123); CHECK(copy && copy->value == 2 && copy->next && copy->next->value == 3 && !copy->next->name && copy->next->next && !copy->next->next->next); if (copy) { TEXT_IS(copy->name, L"one"); TEXT_IS(copy->next->next->name, L"three"); }
    void *context = NULL, *other; IS(CALL(3, h, &context), 0); CHECK(context); other = context; IS(CALL(4, &context, 5), 105); IS(CALL(4, &context, 5), 110); CHECK(context == other); IS(CALL(5, &context), 0); CHECK(!context); IS(CALL(4, &other, 5), RPC_X_SS_CONTEXT_MISMATCH);
    Choice k = {}; k.kind = 1; k.l = 21; IS(CALL(6, h, &k), 1); IS(k.l, 42); k.kind = 2; k.d = 5; IS(CALL(6, h, &k), 2); CHECK(k.d == 2.5); wchar_t arm[] = L"arm"; k.kind = 3; k.t = arm; IS(CALL(6, h, &k), 3); TEXT_IS(k.t, L"leg"); k.kind = 9; IS(CALL(6, h, &k), RPC_S_INVALID_TAG);
    k.kind = 2; k.d = 7; IS(CALL(9, h, &k), 2); CHECK(k.d == 3.5); k.kind = 3; k.t = arm; IS(CALL(9, h, &k), 3); TEXT_IS(k.t, L"leg");
    BSTR in = SysAllocString(L"hey"), out = NULL; IS(CALL(7, h, in, &out), 3); TEXT_IS(out, L"hey?"); SysFreeString(in); SysFreeString(out); out = NULL; IS(CALL(7, h, NULL, &out), 0); TEXT_IS(out, L"none?"); SysFreeString(out);
#ifndef _WIN64
    wchar_t ab[] = L"ab", c1[] = L"c", last[] = L"last"; Pair p[3] = {{5, ab}, {7, NULL}, {1, c1}};
    IS(CALL(10, h, 3L, p), 711); CHECK(p[0].value == -5 && p[1].value == -7 && !p[1].name && p[0].name == ab); TEXT_IS(ab, L"!b"); TEXT_IS(c1, L"!"); IS(CALL(10, h, 0L, p), 0);
    union { Row r; char room[sizeof(Row) + 2 * sizeof(Pair)]; } q; q.r.count = 3; memcpy(q.r.pairs, p, sizeof p); IS(CALL(11, h, &q.r), -711);
    Big g = {1, {one, NULL}, 2, last}; IS(CALL(12, h, g, 4L), 1007);
    long bits = CALL(13, h, 5.0); float half; memcpy(&half, &bits, 4); CHECK(half == 2.5f);
#endif
    IS(CALL(0, h, 1, 2, NULL, 0.0, 0.0f), RPC_X_NULL_REF_POINTER);
}

static void bindings() {
    handle_t h = bind(L"ncalrpc", L"port"), c; RPC_WSTR t; UUID u, v; RPC_STATUS e;
    IS(RpcBindingToStringBindingW(h, &t), RPC_S_OK); TEXT_IS((wchar_t *)t, L"ncalrpc:[port]"); RpcStringFreeW(&t);
    UuidCreate(&u); IS(RpcBindingSetObject(h, &u), RPC_S_OK); IS(RpcBindingCopy(h, &c), RPC_S_OK); IS(RpcBindingInqObject(c, &v), RPC_S_OK); CHECK(UuidEqual(&u, &v, &e)); CHECK(c != h);
    IS(RpcBindingReset(c), RPC_S_OK); IS(RpcBindingFree(&c), RPC_S_OK); CHECK(!c); IS(RpcBindingFree(&h), RPC_S_OK);
    IS(RpcBindingFromStringBindingW((RPC_WSTR)L"nonsense:[a]", &h), RPC_S_INVALID_RPC_PROTSEQ);
    IS(RpcServerListen(1, 10, 1), RPC_S_NO_PROTSEQS_REGISTERED); IS(RpcMgmtWaitServerListen(), RPC_S_NOT_LISTENING); IS(RpcMgmtStopServerListening(NULL), RPC_S_NOT_LISTENING);
    describe(); h = bind(L"ncalrpc", L"no one is here"); long k = 0; IS(CALL(0, h, 1, 2, &k, 0.0, 0.0f), RPC_S_SERVER_UNAVAILABLE); IS(RpcBindingFree(&h), RPC_S_OK);
}
static handle_t shared;
static DWORD WINAPI many(void *) { DWORD bad = 0; for (long i = 0; i < 25; i++) { long c = i; if (CALL(0, shared, i, 1, &c, 1.0, 0.0f) != i + 1 || c != i + 2) bad++; } return bad; }
static void within() {
    describe();
    IS(RpcServerUseProtseqEpW((RPC_WSTR)L"ncalrpc", RPC_C_PROTSEQ_MAX_REQS_DEFAULT, (RPC_WSTR)L"mast tests", NULL), RPC_S_OK);
    IS(RpcServerUseProtseqEpW((RPC_WSTR)L"ncalrpc", RPC_C_PROTSEQ_MAX_REQS_DEFAULT, (RPC_WSTR)L"mast tests", NULL), RPC_S_DUPLICATE_ENDPOINT);
    IS(RpcServerListen(1, RPC_C_LISTEN_MAX_CALLS_DEFAULT, 1), RPC_S_OK); IS(RpcServerListen(1, 10, 1), RPC_S_ALREADY_LISTENING);
    handle_t h = bind(L"ncalrpc", L"mast tests"); long c = 0; IS(CALL(0, h, 1, 2, &c, 0.0, 0.0f), RPC_S_UNKNOWN_IF);
    IS(RpcServerRegisterIf(&spec, NULL, NULL), RPC_S_OK); exercise(h); CHECK(seen && seen != h); IS(closed, 1);
    // From several threads by one binding.
    HANDLE t[4]; shared = h;
    for (HANDLE &x : t) x = CreateThread(NULL, 0, many, NULL, 0, NULL);
    IS(WaitForMultipleObjects(4, t, TRUE, 30000), WAIT_OBJECT_0); for (HANDLE x : t) { DWORD bad = 1; GetExitCodeThread(x, &bad); IS(bad, 0); CloseHandle(x); }
    table.DispatchTableCount = 1; long a = 1; wchar_t *p; IS(CALL(1, h, 1, &a, &c, NULL, &p), RPC_S_PROCNUM_OUT_OF_RANGE); table.DispatchTableCount = COUNT;
    // Without an endpoint, by the interface.
    IS(RpcEpRegisterW(&spec, NULL, NULL, NULL), RPC_S_OK); handle_t free = bind(L"ncalrpc", NULL); IS(RpcEpResolveBinding(free, &spec), RPC_S_OK); c = 0; IS(CALL(0, free, 3, 4, &c, 0.0, 0.0f), 7); RpcBindingFree(&free);
    IS(RpcServerUnregisterIf(&spec, NULL, 1), RPC_S_OK); IS(CALL(0, h, 1, 2, &c, 0.0, 0.0f), RPC_S_UNKNOWN_IF); IS(RpcBindingFree(&h), RPC_S_OK);
    IS(RpcMgmtStopServerListening(NULL), RPC_S_OK); IS(RpcMgmtWaitServerListen(), RPC_S_NOT_LISTENING);
}
static PROCESS_INFORMATION child(const wchar_t *what) {
    wchar_t self[MAX_PATH], line[MAX_PATH + 40]; GetModuleFileNameW(NULL, self, MAX_PATH); swprintf(line, MAX_PATH + 40, L"\"%ls\" %ls", self, what);
    STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p = {}; CHECK(CreateProcessW(self, line, NULL, NULL, FALSE, 0, NULL, NULL, &s, &p)); return p;
}
static void between() {
    describe(); HANDLE ready = CreateEventW(NULL, TRUE, FALSE, L"mast rpc ready"); PROCESS_INFORMATION p = child(L"serve");
    IS(WaitForSingleObject(ready, 30000), WAIT_OBJECT_0); handle_t h = bind(L"ncacn_np", L"\\pipe\\mast tests"); IS(RpcMgmtIsServerListening(h), RPC_S_OK); exercise(h); IS(CALL(8, h), p.dwProcessId);
    DWORD code = 99; IS(WaitForSingleObject(p.hProcess, 30000), WAIT_OBJECT_0); GetExitCodeProcess(p.hProcess, &code); IS(code, 0); CloseHandle(p.hProcess); CloseHandle(p.hThread); CloseHandle(ready); RpcBindingFree(&h);
}
static DWORD WINAPI announce(void *) { while (RpcMgmtIsServerListening(NULL)) Sleep(5); HANDLE r = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"mast rpc ready"); SetEvent(r); return 0; }
static int serve() {
    describe(); if (RpcServerUseProtseqEpW((RPC_WSTR)L"ncacn_np", 10, (RPC_WSTR)L"\\pipe\\mast tests", NULL) || RpcServerRegisterIfEx(&spec, NULL, NULL, 0, 10, NULL)) return 1;
    HANDLE done = CreateThread(NULL, 0, announce, NULL, 0, NULL);
    RPC_STATUS e = RpcServerListen(1, 10, 0); WaitForSingleObject(done, 1000); Sleep(200); return (int)e;
}
static const Test tests[] = { { "bindings", bindings }, { "within", within }, { "between", between } };
int main(int n, char **v) { return n > 1 && !strcmp(v[1], "serve") ? serve() : run_all(tests, 3, n, v); }
