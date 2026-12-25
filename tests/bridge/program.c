// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The guest's side of tests/bridge: calls every function of the test bridge, whose native side is echo.m.

#define COBJMACROS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { int32_t x, y; } Two;
typedef struct { uint8_t r, g, b; } Three;
typedef struct { int32_t a, b, c; } Twelve;
typedef struct { uint64_t a, b; } Sixteen;
typedef struct { uint64_t a, b, c; } Large;
typedef struct { float x, y, z, w; } Vector;
typedef struct { float x, y; } Pair;
typedef struct Thing Thing;
typedef struct Other Other;
typedef struct Guest Guest;
struct Thing { const struct {
    int32_t (*QueryInterface)(Thing *, const GUID *, void **); uint32_t (*AddRef)(Thing *), (*Release)(Thing *);
    int32_t (*Set)(Thing *, int32_t, float), (*Get)(Thing *), (*Clone)(Thing *, Thing **); void (*Describe)(Thing *, uint64_t *);
    int32_t (*Use)(Thing *, Guest *); } *v; };
struct Other { const struct {
    int32_t (*QueryInterface)(Other *, const GUID *, void **); uint32_t (*AddRef)(Other *), (*Release)(Other *);
    double (*Twice)(Other *, double); } *v; };
struct Guest { const struct {
    int32_t (*QueryInterface)(Guest *, const GUID *, void **); uint32_t (*AddRef)(Guest *), (*Release)(Guest *);
    int32_t (*Sum)(Guest *, int32_t, double); } *v; int count; };
typedef double (*Typed)(int32_t, double, float, const int32_t *, int32_t, float);
typedef int64_t (*Plain)(void *, int64_t);

#define IMPORT __declspec(dllimport)
IMPORT uint64_t Many(int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, int8_t, uint8_t, int16_t, uint16_t, int32_t, int64_t, uint8_t);
IMPORT double AsWindows(double (*)(int32_t, double, uint8_t, float, int64_t, double, int32_t), int32_t, double, float, int64_t, double, uint8_t, float);
IMPORT double Mixed(int32_t, double, float, int64_t, float, double, int32_t, double, float, double, double, double, float);
IMPORT float Half(float);
IMPORT int64_t Structures(Two, Three, Twelve, Sixteen, Large, Two, Sixteen);
IMPORT float Reals(Vector, Pair, float, Vector);
IMPORT int8_t Small(int32_t);
IMPORT void Nothing(void);
IMPORT int32_t MakeThing(int32_t, const GUID *, void **);
IMPORT Thing *GiveThing(int32_t);
IMPORT int32_t MakeNewer(int32_t, Thing **);
IMPORT double CallTyped(Typed, int32_t);
IMPORT int64_t CallPlain(Plain, void *, int64_t);
IMPORT int64_t CallOnThread(Plain, void *);
IMPORT uint64_t ExportOnThread(const char *, const char *);
IMPORT uint64_t CallLater(Plain, void *, HANDLE);
IMPORT HANDLE MakeEvent(void);
IMPORT int32_t WaitFor(HANDLE, uint32_t);
IMPORT int32_t SignalAny(HANDLE);
IMPORT uint32_t *MetalMemory(uint32_t);
IMPORT uint32_t *OwnMemory(int);
IMPORT const char *Text(void);
IMPORT void *GetFunction(const char *);
IMPORT int32_t Facts(char *, uint32_t);
IMPORT uint64_t CallBackThrough(Typed, uint32_t *);

static const GUID IID_IThing = { 1, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } };
static const GUID IID_Hidden = { 8, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } };
static const GUID IID_IOther = { 2, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } };
static const GUID IID_IGuest = { 3, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } };
static const GUID IID_None = { 9, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } };

static int tests, failed;
#define CHECK(what, ...) do { tests++; if (!(what)) { failed++; printf("FAIL line %d: %s: ", __LINE__, #what); printf(" " __VA_ARGS__); printf("\n"); } } while (0)

static int32_t guest_query(Guest *g, const GUID *iid, void **out) { if (IsEqualGUID(iid, &IID_IGuest)) { g->count++; *out = g; return 0; } *out = 0; return E_NOINTERFACE; }
static uint32_t guest_add(Guest *g) { return ++g->count; }
static uint32_t guest_release(Guest *g) { return --g->count; }
static int32_t guest_sum(Guest *g, int32_t a, double b) { return (int32_t)(a * 10 + b * 100) + g->count; }
static __typeof__(*((Guest *)0)->v) guest_table = { guest_query, guest_add, guest_release, guest_sum };

static double typed(int32_t a, double b, float c, const int32_t *d, int32_t e, float f) { return a + b * 10 + c * 100 + d[0] * 1000 + d[3] * 10000 + e + f; }
static __thread int own_count;
static LONG attached, detached;
static int64_t plain(void *context, int64_t i) { own_count++; InterlockedAdd64((LONG64 *)context, i); return i * 2; }
static int64_t nested(void *context, int64_t i) { return i ? CallPlain(nested, context, i) + 1 : 1; }
static DWORD later_thread;
static int64_t later(void *context, int64_t i) { *(int64_t *)context = i; later_thread = GetCurrentThreadId(); Sleep(5); return 0; }
static int64_t sees_error(void *context, int64_t i) { (void)context; SetLastError(4321); return i; }

static void NTAPI on_thread(void *module, DWORD reason, void *reserved) {
    (void)module; (void)reserved;
    if (reason == DLL_THREAD_ATTACH) InterlockedIncrement(&attached);
    if (reason == DLL_THREAD_DETACH) InterlockedIncrement(&detached);
}
__attribute__((section(".CRT$XLC"), used)) static PIMAGE_TLS_CALLBACK tls_callback = on_thread;

static DWORD WINAPI in_parallel(void *at) {
    int64_t *bad = at;
    for (int i = 0; i < 20000; i++) {
        if (Mixed(i, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12) != i + 2.0 + 6 + 12 + 20 + 30 + 42 + 56 + 72 + 90 + 110 + 132 + 156) InterlockedIncrement64(bad);
        if (i % 100 == 0) { Thing *t = GiveThing(i); if (t->v->Get(t) != i || t->v->Release(t)) InterlockedIncrement64(bad); }
    }
    return 0;
}

static double as_windows(int32_t a, double b, uint8_t c, float d, int64_t e, double f, int32_t g) { return a + b + c + d + e + f + 10 * g; }
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    // Arguments of every size, on the stack too, with what is above a small one's bits left as it is.
    int64_t v[] = { -5, 200, -30000, 60000, -2000000000, 4000000000u, -5000000000000, 6000000000000, -7, 250, -8, 65000, -9, -10, 255 };
    uint64_t sum = 0;
    for (int i = 0; i < 15; i++) sum = sum * 31 + (uint64_t)v[i];
    CHECK(Many(-5, 200, -30000, 60000, -2000000000, 4000000000u, -5000000000000, 6000000000000, -7, 250, -8, 65000, -9, -10, 255) == sum);
    double windows = AsWindows(as_windows, -5, 0.5, 0.25f, 5000000000, 0.125, 200, 1000);
    CHECK(windows == 3 * 5000000195.875 + 33 + 3000, "%f", windows);
    CHECK(Mixed(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13) == 1 + 4 + 9 + 16 + 25 + 36 + 49 + 64 + 81 + 100 + 121 + 144 + 169);
    CHECK(Half(5) == 2.5f);
    CHECK(Small(0x1FF) == -1 && Small(0x17F) == 127);
    Nothing();
    int64_t s = Structures((Two){ 1, 2 }, (Three){ 1, 2, 3 }, (Twelve){ 1, 2, 3 }, (Sixteen){ 1, 2 }, (Large){ 1, 2, 3 }, (Two){ 3, 4 }, (Sixteen){ 2, 3 });
    CHECK(s == 21 + 600 + 6000 + 300000 + 60000000 + 7000000000 + 500000000000, "%lld", (long long)s);
    float r = Reals((Vector){ 1, 2, 3, 4 }, (Pair){ 5, 6 }, 7, (Vector){ 8, 9, 10, 11 });
    CHECK(r == 1 + 4 + 9 + 16 + 25 + 36 + 49 + 64 + 81 + 100 + 121, "%g", r);

    // The modules.
    HMODULE m = GetModuleHandleA("mbiecho.dll");
    char path[MAX_PATH] = "";
    GetModuleFileNameA(m, path, MAX_PATH);
    CHECK(m && !lstrcmpiA(path, "C:\\Windows\\System32\\mbiecho.dll"), "%s", path);
    CHECK((void *)GetProcAddress(m, "Half") == (void *)Half);
    int64_t (*added)(int64_t, int64_t) = (void *)GetProcAddress(m, MAKEINTRESOURCEA(42));
    CHECK(added && added(40, 2) == 42);
    CHECK(GetProcAddress(m, MAKEINTRESOURCEA(5)) == GetProcAddress(m, "Nothing"));
    CHECK(!GetProcAddress(m, "NotThere"));
    HMODULE other = LoadLibraryA("MbiOther.dll");
    added = (void *)GetProcAddress(other, "Added");
    CHECK(other && added && added(-1, 2) == 1);
    CHECK(LoadLibraryA("C:\\Windows\\System32\\mbiother.dll") == other);
    CHECK(GetFunction("added") && ((int64_t (*)(int64_t, int64_t))GetFunction("added"))(5, 6) == 11);
    CHECK(GetFunction("Half") && ((float (*)(float))GetFunction("Half"))(9) == 4.5f);

    // Objects.
    Thing *t = 0, *clone = 0, *same = 0;
    Other *o = 0;
    CHECK(MakeThing(21, &IID_IThing, (void **)&t) == 0 && t);
    CHECK(t->v->Get(t) == 21);
    CHECK(t->v->Set(t, 10, 2.5f) == 0 && t->v->Get(t) == 25);
    CHECK(t->v->QueryInterface(t, &IID_IOther, (void **)&o) == 0 && o && (void *)o != (void *)t);
    CHECK(o->v->Twice(o, 1.5) == 75);
    CHECK(o->v->QueryInterface(o, &IID_IThing, (void **)&same) == 0 && same == t);
    CHECK(t->v->QueryInterface(t, &IID_None, (void **)&same) == E_NOINTERFACE && !same);
    // One that the bridge doesn't describe has IUnknown's methods.
    Other *hidden = 0;
    CHECK(t->v->QueryInterface(t, &IID_Hidden, (void **)&hidden) == 0 && hidden && (void *)hidden != (void *)t);
    CHECK(hidden->v->AddRef(hidden) == 5 && hidden->v->Release(hidden) == 4);
    same = 0;
    CHECK(hidden->v->QueryInterface(hidden, &IID_IThing, (void **)&same) == 0 && same == t && t->v->Release(t) == 4);
    CHECK(hidden->v->Release(hidden) == 3);
    CHECK(t->v->Release(t) == 2 && o->v->Release(o) == 1);
    CHECK(t->v->Clone(t, &clone) == 0 && clone->v->Get(clone) == 26);
    CHECK(clone->v->Release(clone) == 0);
    uint64_t d[3] = { 0 };
    t->v->Describe(t, d);
    CHECK(d[0] == 7 && d[1] == 25 && d[2] == 9);
    Guest guest = { &guest_table, 1 };
    int used = t->v->Use(t, &guest);
    CHECK(used == 302 && guest.count == 1, "%d %d", used, guest.count);
    CHECK(t->v->Release(t) == 0);
    // A newer interface's method on an object that came as the older one, without asking: on Windows both are one object.
    t = 0;
    CHECK(MakeNewer(6, &t) == 0 && t && ((int32_t (**)(Thing *, int32_t))t->v)[8](t, 7) == 42 && t->v->Release(t) == 0);
    t = GiveThing(5);
    CHECK(t && t->v->Get(t) == 5 && t->v->Release(t) == 0);

    // Callbacks.
    double x = CallTyped(typed, 3);
    CHECK(x == 3 + 15 + 250 + 5000 + 80000 + 100 + 0.25, "%g", x);
    int64_t total = 0;
    CHECK(CallPlain(plain, &total, 100) == 9900 && total == 4950);
    CHECK(CallPlain(nested, &total, 9) == 511, "nested");
    own_count = 0;
    total = 0;
    CHECK(CallOnThread(plain, &total) == 4 * 9900 && total == 4 * 4950, "%lld", (long long)total);
    CHECK(own_count == 0, "threads share their storage");
    for (int i = 0; i < 100 && detached < 4; i++) Sleep(10);
    CHECK(attached == 4 && detached == 4, "%ld %ld", (long)attached, (long)detached);
    CHECK(ExportOnThread("mast-none.dll", "Nothing") == 0, "a DLL that isn't there");
    CHECK(ExportOnThread("brokendep.dll", "Nothing") == 0, "a DLL whose start fails");
    CHECK(ExportOnThread("version.dll", "GetFileVersionInfoSizeA") == (uint64_t)GetProcAddress(LoadLibraryA("version.dll"), "GetFileVersionInfoSizeA"), "version.dll");
    HANDLE done = CreateEventA(0, 0, 0, 0);
    int64_t from_later = 0;
    CHECK(CallLater(later, &from_later, done) == 1);
    CHECK(WaitForSingleObject(done, 5000) == 0 && from_later == 1000 && later_thread && later_thread != GetCurrentThreadId());
    uint32_t error = 0;
    uint64_t raw = CallBackThrough(typed, &error);
    double back;
    memcpy(&back, &raw, 8);
    CHECK(back == 3 + 15 + 250 + 1000 + 40000 + 100 + 0.25, "%g", back);
    CallPlain(sees_error, 0, 1);
    CHECK(GetLastError() == 4321);

    // Events.
    HANDLE made = MakeEvent();
    CHECK(made && WaitForSingleObject(made, 5000) == 0);
    CHECK(CloseHandle(made));
    SetEvent(done);
    int32_t first = WaitFor(done, 1000), second = WaitFor(done, 20);
    CHECK(first == 0 && second != 0, "%d %d", first, second);
    // An engine that signals a handle which is another object's by now does nothing to it.
    {
    char path[MAX_PATH], got[8] = "";
    DWORD n = 0;
    GetTempPathA(sizeof path - 16, path); lstrcatA(path, "mbi-signal.txt");
    HANDLE file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    CHECK(file != INVALID_HANDLE_VALUE && WriteFile(file, "signal", 6, &n, NULL) && n == 6);
    CHECK(SignalAny(file) == 0 && SetFilePointer(file, 0, NULL, FILE_BEGIN) == 0 && ReadFile(file, got, 6, &n, NULL) && n == 6 && !memcmp(got, "signal", 6));
    HANDLE semaphore = CreateSemaphoreA(NULL, 0, 2, NULL), event = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(SignalAny(semaphore) == 1 && WaitForSingleObject(semaphore, 0) == 0 && WaitForSingleObject(semaphore, 0) == WAIT_TIMEOUT);
    CHECK(SignalAny(event) == 0 && WaitForSingleObject(event, 0) == WAIT_TIMEOUT && SignalAny(GetCurrentThread()) <= 0);
    CloseHandle(file); CloseHandle(semaphore); CloseHandle(event);
    }

    // Memory: Metal's, the bridge's own, and constants.
    uint32_t *metal = MetalMemory(100000);
    int fine = 1;
    for (uint32_t i = 0; i < 100000; i++) fine &= metal[i] == i * 3;
    metal[99999] = 5;
    CHECK(fine && metal[99999] == 5);
    CHECK(OwnMemory(1)[0] == 77);
    CHECK(!strcmp(Text(), "a constant of the bridge's"));
    // The system reads it too.
    DWORD wrote = 0;
    HANDLE file = CreateFileA("metal.bin", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    CHECK(WriteFile(file, metal, 4096, &wrote, 0) && wrote == 4096);
    CloseHandle(file);

    // What the host says.
    HKEY key;
    RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Mast\\Bridges\\echo", 0, 0, 0, KEY_ALL_ACCESS, 0, &key, 0);
    RegSetValueExA(key, "Quality", 0, REG_SZ, (const BYTE *)"high", 5);
    RegCloseKey(key);
    char facts[256] = "";
    Facts(facts, sizeof facts);
    CHECK(GetLastError() == 1234);
    CHECK(!strcmp(facts, "program.exe|1|5|high|1"), "%s", facts);

    // Threads at once.
    HANDLE threads[6];
    int64_t bad = 0;
    for (int i = 0; i < 6; i++) threads[i] = CreateThread(0, 0, in_parallel, &bad, 0, 0);
    WaitForMultipleObjects(6, threads, TRUE, INFINITE);
    CHECK(bad == 0, "%lld", (long long)bad);

    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 1000000; i++) Half(1);
    QueryPerformanceCounter(&b);
    printf("a call: %.0f ns\n", (double)(b.QuadPart - a.QuadPart) * 1e3 / f.QuadPart);
    printf("bridge: %d tests, %d failed\n", tests, failed);
    return failed != 0;
}
