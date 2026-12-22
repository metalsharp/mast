// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Functions of several DLLs whose rows say more than a pointer's size: how much of the stack they take, and the VARIANT, PROPVARIANT,
// SAFEARRAY, RPC bindings and strings that they read and write in the program's own layout.
#define COBJMACROS
#include <windows.h>
#include <evntrace.h>
#include <dbghelp.h>
#include <oleauto.h>
#include <propsys.h>
#include <propvarutil.h>
#include <rpc.h>
#include <winstring.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
// What the headers' PropVariantInit calls.
void *memset(void *to, int v, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)to)[i] = (char)v; return to; }
static void *function(const char *dll, const char *name) { return (void *)GetProcAddress(LoadLibraryA(dll), name); }
// How many bytes of arguments, all 0, a function takes off the stack; as many as were given where that isn't its work.
static int taken(void *f, int slots) {
#ifdef _WIN64
    return f ? 4 * slots : -1;
#else
    int left;
    if (!f) return -1;
    __asm__ volatile("movl %%esp, %%esi\n1: pushl $0\ndecl %%ecx\njnz 1b\nmovl %%esp, %%edi\ncall *%%eax\nmovl %%esp, %%ebx\nsubl %%edi, %%ebx\nmovl %%esi, %%esp"
                     : "=b"(left), "+a"(f), "+c"(slots) : : "edx", "esi", "edi", "memory", "cc");
    return left;
#endif
}
static void stack(void) {
    static const struct { const char *dll, *name; int slots; } all[] = {
        {"advapi32", "StopTraceW", 4}, {"advapi32", "StopTraceA", 4}, {"advapi32", "ControlTraceA", 5}, {"advapi32", "EnableTrace", 6},
        {"advapi32", "EnableTraceEx2", 11}, {"advapi32", "CloseTrace", 2},
        {"dbghelp", "SymLoadModule", 6}, {"dbghelp", "SymLoadModule64", 7}, {"dbghelp", "SymGetSymFromAddr64", 5},
        {"combase", "WindowsPreallocateStringBuffer", 3}, {"combase", "WindowsPromoteStringBuffer", 2}, {"combase", "WindowsDeleteStringBuffer", 1},
        {"user32", "InjectTouchInput", 2}, {"rpcrt4", "RpcServerRegisterAuthInfoW", 4}, {"rpcrt4", "RpcBindingInqAuthInfoW", 6},
        {"propsys", "PSPropertyBag_WriteULONGLONG", 4}, {"propsys", "PropVariantToInt64WithDefault", 3}, {"oleaut32", "VarCyMul", 5},
    };
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++) say("%s %d\n", all[i].name, taken(function(all[i].dll, all[i].name), all[i].slots));
}
static void traces(void) {
    ULONG (WINAPI *stop)(TRACEHANDLE, LPCSTR, EVENT_TRACE_PROPERTIES *) = function("advapi32", "StopTraceA");
    ULONG (WINAPI *enable)(ULONG, ULONG, ULONG, LPCGUID, TRACEHANDLE) = function("advapi32", "EnableTrace");
    static struct { EVENT_TRACE_PROPERTIES p; char names[200]; } room;
    GUID id = { 1 };
    room.p.Wnode.BufferSize = sizeof room;
    say("trace %d %d\n", stop(0x500000001ull, "none", &room.p), stop(0x500000001ull, "none", NULL));
    say("enable %d %d\n", enable(1, 0, 5, &id, 0x500000001ull), enable(1, 0, 5, NULL, 0x500000001ull));
}
static void strings(void) {
    WCHAR *buffer = NULL;
    HSTRING_BUFFER made[2] = { NULL, (HSTRING_BUFFER)7 };
    HRESULT (WINAPI *preallocate)(UINT32, WCHAR **, HSTRING_BUFFER *) = function("combase", "WindowsPreallocateStringBuffer");
    HRESULT (WINAPI *promote)(HSTRING_BUFFER, HSTRING *) = function("combase", "WindowsPromoteStringBuffer");
    HRESULT (WINAPI *forget)(HSTRING_BUFFER) = function("combase", "WindowsDeleteStringBuffer");
    PCWSTR (WINAPI *raw)(HSTRING, UINT32 *) = function("combase", "WindowsGetStringRawBuffer");
    HRESULT (WINAPI *drop)(HSTRING) = function("combase", "WindowsDeleteString");
    HRESULT r = preallocate(3, &buffer, made);
    lstrcpyW(buffer, L"abc");
    HSTRING text = NULL;
    HRESULT q = promote(made[0], &text);
    UINT32 n = 0;
    say("string %x %x %d", r, q, made[1] == (HSTRING_BUFFER)7);
    say(" %ls", raw(text, &n));
    say(" %d %x", n, drop(text));
    r = preallocate(3, &buffer, made);
    say(" %x %x\n", r, forget(made[0]));
}
static void variants(void) {
    // Two next to each other: what is written past one is seen in the next.
    VARIANT v[3];
    for (int i = 0; i < 3; i++) { VariantInit(&v[i]); V_VT(&v[i]) = VT_I4; V_I4(&v[i]) = 100 + i; }
    say("change %x", VariantChangeType(&v[1], &v[1], 0, VT_BSTR));
    say(" %ls %d %d\n", V_BSTR(&v[1]), V_I4(&v[0]), V_I4(&v[2]));
    SAFEARRAYBOUND bound = { 4, 10 };
    SAFEARRAY *a = SafeArrayCreate(VT_VARIANT, 1, &bound);
    LONG at = 11, low = 0, high = 0;
    HRESULT r = SafeArrayPutElement(a, &at, &v[1]);
    VARIANT *data = NULL, got[2];
    V_VT(&got[1]) = VT_I2;
    V_I2(&got[1]) = 55;
    HRESULT q = SafeArrayAccessData(a, (void **)&data);
    say("array %x %x %d %d %ls", r, q, a->cbElements == sizeof(VARIANT), V_VT(&data[1]), V_BSTR(&data[1]));
    SafeArrayUnaccessData(a);
    SafeArrayGetLBound(a, 1, &low);
    SafeArrayGetUBound(a, 1, &high);
    VariantInit(&got[0]);
    r = SafeArrayGetElement(a, &at, &got[0]);
    say(" %d %d %x %ls %d", low, high, r, V_BSTR(&got[0]), V_I2(&got[1]));
    say(" %x\n", SafeArrayDestroy(a));
    VARIANT left, right, sum;
    V_VT(&left) = VT_CY;
    V_CY(&left).int64 = 50000000000ll;
    V_VT(&right) = VT_I4;
    V_I4(&right) = 3;
    VariantInit(&sum);
    r = VarMul(&left, &right, &sum);
    q = VariantChangeType(&sum, &sum, 0, VT_BSTR);
    say("product %x %x %ls\n", r, q, V_BSTR(&sum));
    BSTR parts[2] = { NULL, (BSTR)7 };
    r = VarBstrCat(V_BSTR(&sum), V_BSTR(&v[1]), &parts[0]);
    say("cat %x %ls %d", r, parts[0], parts[1] == (BSTR)7);
    r = VarFormatNumber(&left, 1, -2, -2, -2, 0, &parts[0]);
    say(" %x %ls %d\n", r, parts[0], parts[1] == (BSTR)7);
}
static void properties(void) {
    PROPVARIANT p[2], copy;
    PCWSTR list[] = { L"one", L"two", L"three" };
    PropVariantInit(&p[1]);
    p[1].vt = VT_I4;
    p[1].lVal = 9;
    HRESULT (WINAPI *from)(PCWSTR *, ULONG, PROPVARIANT *) = function("propsys", "InitPropVariantFromStringVector");
    HRESULT (WINAPI *to)(REFPROPVARIANT, PWSTR **, ULONG *) = function("propsys", "PropVariantToStringVectorAlloc");
    HRESULT (WINAPI *change)(PROPVARIANT *, REFPROPVARIANT, int, VARTYPE) = function("propsys", "PropVariantChangeType");
    LONGLONG (WINAPI *other)(REFPROPVARIANT, LONGLONG) = function("propsys", "PropVariantToInt64WithDefault");
    HRESULT (WINAPI *serialize)(REFPROPVARIANT, void **, ULONG *) = function("propsys", "StgSerializePropVariant");
    HRESULT (WINAPI *deserialize)(const void *, ULONG, PROPVARIANT *) = function("propsys", "StgDeserializePropVariant");
    HRESULT (WINAPI *store_new)(REFIID, void **) = function("propsys", "PSCreateMemoryPropertyStore");
    HRESULT r = from(list, 3, &p[0]);
    say("vector %x %x %d %ls %d", r, p[0].vt, p[0].calpwstr.cElems, p[0].calpwstr.pElems[2], p[1].lVal);
    PWSTR *made[2] = { NULL, (PWSTR *)7 };
    ULONG n = 0;
    r = to(&p[0], &made[0], &n);
    say(" %x %d %ls %d\n", r, n, made[0][1], made[1] == (PWSTR *)7);
    void *bytes[2] = { NULL, (void *)7 };
    r = serialize(&p[0], &bytes[0], &n);
    PropVariantInit(&copy);
    HRESULT q = deserialize(bytes[0], n, &copy);
    say("bytes %x %d %d %x %ls\n", r, n, bytes[1] == (void *)7, q, copy.calpwstr.pElems[1]);
    r = change(&copy, &p[1], 0, VT_LPWSTR);
    say("changed %x %ls %d\n", r, copy.pwszVal, p[1].lVal);
    p[1].vt = VT_ILLEGAL;
    LONGLONG big = other(&p[1], 0x123456789ABCll);
    say("default %x %x\n", (int)(big >> 32), (int)big);
    IPropertyStore *store = NULL;
    static const IID wanted = { 0x886d8eeb, 0x8cf2, 0x4446, { 0x8d, 0x02, 0xcd, 0xba, 0x1d, 0xbd, 0xcf, 0x99 } };
    PROPERTYKEY key = { { 1, 2, 3, { 4 } }, 5 }, back = { { 0 } };
    r = store_new(&wanted, (void **)&store);
    q = IPropertyStore_SetValue(store, &key, &p[0]);
    DWORD count = 0;
    IPropertyStore_GetCount(store, &count);
    IPropertyStore_GetAt(store, 0, &back);
    PROPVARIANT out[2];
    out[1].vt = VT_UI2;
    out[1].uiVal = 77;
    say("store %x %x %d %d", r, q, count, back.pid);
    r = IPropertyStore_GetValue(store, &key, &out[0]);
    say(" %x %d %ls %d %d\n", r, out[0].calpwstr.cElems, out[0].calpwstr.pElems[0], out[1].uiVal, IPropertyStore_Release(store));
}
static void bindings(void) {
    RPC_WSTR text[2] = { NULL, (RPC_WSTR)7 }, protocol = NULL, address = NULL, endpoint = NULL, options = NULL, object = NULL;
    RPC_BINDING_HANDLE h[2] = { NULL, (RPC_BINDING_HANDLE)7 }, copy = NULL;
    int a = RpcStringBindingComposeW(NULL, (RPC_WSTR)L"ncalrpc", NULL, (RPC_WSTR)L"mast-rows", NULL, &text[0]);
    int b = RpcBindingFromStringBindingW(text[0], &h[0]);
    say("binding %d %d %ls %d %d", a, b, text[0], text[1] == (RPC_WSTR)7, h[1] == (RPC_BINDING_HANDLE)7);
    a = RpcBindingCopy(h[0], &copy);
    b = RpcStringFreeW(&text[0]);
    int c = RpcBindingToStringBindingW(copy, &text[0]);
    say(" %d %d %d %ls\n", a, b, c, text[0]);
    a = RpcStringBindingParseW(text[0], &object, &protocol, &address, &endpoint, &options);
    say("parsed %d %ls %ls [%ls]", a, protocol, endpoint, address);
    a = RpcBindingFree(&h[0]);
    b = RpcBindingFree(&copy);
    say(" %d %d %d %d\n", a, b, h[0] == NULL && copy == NULL, h[1] == (RPC_BINDING_HANDLE)7);
    UUID id = { 0x12345678, 0x9abc, 0xdef0, { 1, 2, 3, 4, 5, 6, 7, 8 } };
    RPC_CSTR small[2] = { NULL, (RPC_CSTR)7 };
    a = UuidToStringA(&id, &small[0]);
    say("uuid %d %s", a, small[0]);
    a = RpcStringFreeA(&small[0]);
    say(" %d %d %d\n", a, small[0] == NULL, small[1] == (RPC_CSTR)7);
    RPC_BINDING_VECTOR *all = NULL;
    a = RpcServerUseProtseqEpW((RPC_WSTR)L"ncalrpc", 10, (RPC_WSTR)L"mast-rows-server", NULL);
    b = RpcServerInqBindings(&all);
    c = RpcBindingToStringBindingW(all->BindingH[0], &text[0]);
    say("server %d %d %d %d %ls", a, b, all->Count, c, text[0]);
    a = RpcBindingVectorFree(&all);
    say(" %d %d", a, all == NULL);
    h[0] = (RPC_BINDING_HANDLE)5;
    RPC_STATUS (RPC_ENTRY *serving)(RPC_BINDING_HANDLE *) = function("rpcrt4", "RpcServerInqBindingHandle");
    a = serving(&h[0]);
    say(" %d %d %d\n", a, h[0] == NULL, h[1] == (RPC_BINDING_HANDLE)7);
}
static void symbols(void) {
    // The old names, whose addresses have 32 bits in both.
    DWORD (WINAPI *load)(HANDLE, HANDLE, PCSTR, PCSTR, DWORD, DWORD) = function("dbghelp", "SymLoadModule");
    BOOL (WINAPI *find)(HANDLE, DWORD, DWORD *, void *) = function("dbghelp", "SymGetSymFromAddr");
    DWORD off[2] = { 0, 7 };
    struct { DWORD size, address, length, flags, most; char name[64]; } symbol = { 24, 0, 0, 0, 60 };
    SetLastError(0);
    BOOL r = find(GetCurrentProcess(), 0x10, off, &symbol);
    say("symbols %d %d %d %d\n", load && find, r, GetLastError() != 0, off[1]);
}

void start(void) {
    stack();
    traces();
    strings();
    variants();
    properties();
    bindings();
    symbols();
    ExitProcess(0);
}
