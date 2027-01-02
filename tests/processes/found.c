// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What testers' programs met, issue 7 of the repository: each check is something that a real program does. Built against msvcrt.dll.
#include <windows.h>
#include <winternl.h>
#include <sddl.h>
#include <setupapi.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static int failed, checks;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("  line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); } } while (0)
static FARPROC find(const char *dll, const char *name) { HMODULE m = LoadLibraryA(dll); return m ? GetProcAddress(m, name) : NULL; }

static void math(void) {
    int (*isnanf_)(float) = (void *)find("ucrtbase.dll", "_isnanf"), (*finitef_)(float) = (void *)find("ucrtbase.dll", "_finitef");
#ifdef _WIN64
    CHECK(isnanf_ && isnanf_(NAN) && !isnanf_(1.0f) && !isnanf_(INFINITY));
    CHECK(finitef_ && finitef_(1.0f) && !finitef_(INFINITY) && !finitef_(NAN));
    double (*tan_)(double) = (void *)find("ucrtbase.dll", "__libm_sse2_tan"), (*pow_)(double, double) = (void *)find("ucrtbase.dll", "__libm_sse2_pow");
    float (*powf_)(float, float) = (void *)find("ucrtbase.dll", "__libm_sse2_powf"), (*sinf_)(float) = (void *)find("ucrtbase.dll", "__libm_sse2_sinf");
    CHECK(tan_ && fabs(tan_(1.0) - 1.5574077246549023) < 1e-14); CHECK(pow_ && pow_(2.0, 10.0) == 1024.0);
    CHECK(powf_ && powf_(3.0f, 2.0f) == 9.0f); CHECK(sinf_ && fabsf(sinf_(1.0f) - 0.8414710f) < 1e-6f);
#endif
    (void)isnanf_; (void)finitef_;
}
static void libraries(void) {
    int (WINAPI *lookup)(int, const GUID *) = (void *)find("uiautomationcore.dll", "UiaLookupId");
    GUID mine = { 0x12345678, 1, 2, { 3, 4, 5, 6, 7, 8, 9, 10 } };
    CHECK(lookup && lookup(0, &mine) == 0);
    HRESULT (WINAPI *managed)(BOOL *, DWORD, WCHAR *) = (void *)find("MDMRegistration.dll", "IsDeviceRegisteredWithManagement");
    BOOL is = 7; WCHAR name[4] = L"abc";
    CHECK(managed && managed(&is, 4, name) == S_OK && !is && !name[0]);
    HRESULT (WINAPI *composition)(void *, const GUID *, void **) = (void *)find("dcomp.dll", "DCompositionCreateDevice"); void *none = NULL;
    // There is a device where the engine can show its pictures, see tests/graphics/compose.cpp, but not with this identifier.
    HRESULT made = composition ? composition(NULL, &mine, &none) : S_OK;
    CHECK((made == E_NOTIMPL || made == E_NOINTERFACE) && !none);
    CHECK(find("api-ms-win-downlevel-shell32-l1-1-0.dll", "CommandLineToArgvW") == find("shell32.dll", "CommandLineToArgvW"));
    CHECK(find("winusb.dll", "WinUsb_ReadIsochPipeAsap"));
    HMODULE m = LoadLibraryA("mmdevapi.dll");
    if (m) CHECK(GetProcAddress(m, (char *)17) && GetProcAddress(m, (char *)17) == GetProcAddress(m, "ActivateAudioInterfaceAsync"));
}
static void cancelled(void) {
    NTSTATUS (NTAPI *cancel)(HANDLE, IO_STATUS_BLOCK *, IO_STATUS_BLOCK *) = (void *)find("ntdll.dll", "NtCancelIoFileEx");
    HANDLE p = CreateNamedPipeW(L"\\\\.\\pipe\\mast-found", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 1, 512, 512, 0, NULL), e = CreateEventW(NULL, TRUE, FALSE, NULL);
    OVERLAPPED o = { .hEvent = e }, other = { 0 };
    IO_STATUS_BLOCK io;
    DWORD n;
    CHECK(cancel && !ConnectNamedPipe(p, &o) && GetLastError() == ERROR_IO_PENDING);
    if (!cancel) return;
    CHECK(cancel(p, (IO_STATUS_BLOCK *)&other, &io) == (NTSTATUS)0xC0000225);
    CHECK(cancel(p, (IO_STATUS_BLOCK *)&o, &io) == 0);
    CHECK(WaitForSingleObject(e, 2000) == 0 && !GetOverlappedResult(p, &o, &n, FALSE) && GetLastError() == ERROR_OPERATION_ABORTED);
    CloseHandle(p); CloseHandle(e);
}
static DWORD mask(const char *text) {
    PSECURITY_DESCRIPTOR d; BOOL there, by; ACL *acl; ACCESS_ALLOWED_ACE *ace; DWORD m = 0;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorA(text, 1, &d, NULL)) return 0;
    if (GetSecurityDescriptorDacl(d, &there, &acl, &by) && acl && GetAce(acl, 0, (void **)&ace)) m = ace->Mask;
    LocalFree(d);
    return m;
}
static void security(void) {
    CHECK(mask("D:(A;;GRGW0x00100000;;;WD)") == 0xC0100000); CHECK(mask("D:(A;;0x12019f;;;WD)") == 0x12019F);
    CHECK(mask("D:(A;;GA;;;WD)") == 0x10000000); CHECK(mask("D:(A;;GR0x;;;WD)") == 0); CHECK(mask("D:(A;;GRQQ;;;WD)") == 0);
}
static void devices(void) {
    HDEVINFO set = SetupDiGetClassDevsW(NULL, NULL, NULL, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    SP_DEVINFO_DATA d = { sizeof d };
    BOOL (WINAPI *keys)(HDEVINFO, SP_DEVINFO_DATA *, void *, DWORD, DWORD *, DWORD) = (void *)find("setupapi.dll", "SetupDiGetDevicePropertyKeys");
    CHECK(keys && find("setupapi.dll", "SetupDiGetDeviceInterfaceAlias"));
    if (!keys || !SetupDiEnumDeviceInfo(set, 0, &d)) return;
    DWORD n = 0; struct { GUID g; DWORD id; } k[64];
    CHECK(!keys(set, &d, NULL, 0, &n, 0) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && n > 3 && n < 64);
    CHECK(keys(set, &d, k, 64, &n, 0));
    SetupDiDestroyDeviceInfoList(set);
}
static void paths(void) {
    ULARGE_INTEGER left = { 0 };
    CHECK(GetFileAttributesW(L"\\\\?\\C:") != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(L"\\\\?\\C:") & FILE_ATTRIBUTE_DIRECTORY);
    CHECK(GetDiskFreeSpaceExW(L"\\\\?\\C:", &left, NULL, NULL) && left.QuadPart);
    CHECK(GetFileAttributesW(L"\\\\?\\Q:") == INVALID_FILE_ATTRIBUTES);
}
static void pages(void) {
    char *m = VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    m[0x3000] = (char)0xC3;
    ((void (*)(void))(m + 0x3000))();
    MEMORY_BASIC_INFORMATION q;
    CHECK(VirtualQuery(m, &q, sizeof q) && q.RegionSize == 0x10000 && q.Protect == PAGE_EXECUTE_READWRITE);
    DWORD old;
    CHECK(VirtualProtect(m + 0x8000, 0x1000, PAGE_READONLY, &old) && VirtualQuery(m, &q, sizeof q) && q.RegionSize == 0x8000);
}
static void bitmaps(void) {
    HDC d = GetDC(NULL);
    HBITMAP b = CreateCompatibleBitmap(d, 1, 1);
    struct { BITMAPINFOHEADER h; DWORD c[256]; } i = { { sizeof(BITMAPINFOHEADER) } };
    CHECK(GetDIBits(d, b, 0, 1, NULL, (BITMAPINFO *)&i, DIB_RGB_COLORS)); CHECK(i.h.biBitCount == 32 && i.h.biCompression == BI_BITFIELDS);
    CHECK(GetDIBits(d, b, 0, 1, NULL, (BITMAPINFO *)&i, DIB_RGB_COLORS)); CHECK(i.c[0] == 0xFF0000 && i.c[1] == 0xFF00 && i.c[2] == 0xFF);
    // One that asks for plain colours and has no room behind the header.
    struct { BITMAPINFOHEADER h; DWORD after; } p = { { sizeof(BITMAPINFOHEADER), 0, 0, 1, 32, BI_RGB }, 0x5A5A5A5A };
    CHECK(GetDIBits(d, b, 0, 1, NULL, (BITMAPINFO *)&p, DIB_RGB_COLORS)); CHECK(p.h.biCompression == BI_RGB && p.after == 0x5A5A5A5A);
}
static void files(void) {
    // MinGW's own fprintf enters a critical section behind the FILE.
    FILE *f = _wfopen(L"found.txt", L"w");
    CHECK(f != NULL);
    for (int i = 0; i < 1000; i++) fprintf(f, "%d %s %.2f\n", i, "line", i * 0.5);
    fclose(f);
    char line[64] = "";
    CHECK((f = fopen("found.txt", "r")) && fgets(line, sizeof line, f) && !strcmp(line, "0 line 0.00\n"));
    fclose(f); DeleteFileW(L"found.txt");
}
static DWORD WINAPI waits(void *e) { WaitForSingleObject(e, 20000); return 77; }
// The other process: a thread's, a folder's and a key's handle, by number, and one of each that it inherited.
static int other(int n, char **a) {
    HANDLE h[6];
    for (int i = 0; i < 6 && i + 2 < n; i++) h[i] = (HANDLE)(ULONG_PTR)strtoull(a[i + 2], NULL, 16);
    for (int i = 0; i < 6; i += 3) {
        CHECK(GetThreadId(h[i]) != 0); CHECK(WaitForSingleObject(h[i], 0) == WAIT_TIMEOUT);
        BY_HANDLE_FILE_INFORMATION b; WCHAR name[300];
        CHECK(GetFileInformationByHandle(h[i + 1], &b) && b.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
        CHECK(GetFinalPathNameByHandleW(h[i + 1], name, 300, 0) && wcsstr(name, L"Windows"));
        DWORD v = 0, size = sizeof v; CHECK(RegQueryValueExW(h[i + 2], L"Number", NULL, NULL, (BYTE *)&v, &size) == 0 && v == 42);
    }
    HANDLE go = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"mast-found-go"); CHECK(go && SetEvent(go));
    CHECK(WaitForSingleObject(h[0], 5000) == 0); DWORD code = 0; CHECK(GetExitCodeThread(h[0], &code) && code == 77);
    printf("other: %d checks, %d failed\n", checks, failed); fflush(stdout);
    return failed;
}
static void handles(const char *me) {
    HANDLE go = CreateEventW(NULL, TRUE, FALSE, L"mast-found-go"), h[3]; HKEY key; DWORD v = 42, code = 99;
    SECURITY_ATTRIBUTES inherits = { sizeof inherits, NULL, TRUE };
    h[0] = CreateThread(&inherits, 0, waits, go, 0, NULL);
    h[1] = CreateFileW(L"C:\\Windows", GENERIC_READ, 7, &inherits, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\MastFound", 0, NULL, 0, KEY_ALL_ACCESS, &inherits, &key, NULL) == 0);
    RegSetValueExW(key, L"Number", 0, REG_DWORD, (BYTE *)&v, 4); h[2] = key;
    for (int i = 0; i < 3; i++) SetHandleInformation(h[i], HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    // The first is only there to give handles to. The second inherits them, with the same numbers.
    char line[700]; STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION p;
    sprintf(line, "\"%s\" other %llx %llx %llx %llx %llx %llx", me, 0x7000ull, 0x7000ull, 0x7000ull, 0x7000ull, 0x7000ull, 0x7000ull);
    CHECK(CreateProcessA(NULL, line, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &s, &p));
    for (int i = 0; i < 3; i++) { HANDLE there = NULL; CHECK(DuplicateHandle(GetCurrentProcess(), h[i], p.hProcess, &there, 0, FALSE, DUPLICATE_SAME_ACCESS) && there); }
    TerminateProcess(p.hProcess, 0); CloseHandle(p.hThread); CloseHandle(p.hProcess);
    sprintf(line, "\"%s\" other %llx %llx %llx %llx %llx %llx", me, (ULONG64)(ULONG_PTR)h[0], (ULONG64)(ULONG_PTR)h[1], (ULONG64)(ULONG_PTR)h[2], (ULONG64)(ULONG_PTR)h[0], (ULONG64)(ULONG_PTR)h[1], (ULONG64)(ULONG_PTR)h[2]);
    CHECK(CreateProcessA(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &s, &p));
    CHECK(WaitForSingleObject(p.hProcess, 20000) == 0 && GetExitCodeProcess(p.hProcess, &code) && code == 0);
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\MastFound");
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "other")) return other(n, a);
    static const struct { const char *name; void (*run)(void); } all[] = { { "math", math }, { "libraries", libraries }, { "cancelled", cancelled }, { "security", security },
        { "devices", devices }, { "paths", paths }, { "pages", pages }, { "bitmaps", bitmaps }, { "files", files } };
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++) { printf("%s\n", all[i].name); fflush(stdout); all[i].run(); }
    printf("handles\n"); fflush(stdout); char me[300]; GetModuleFileNameA(NULL, me, 300); handles(me);
    printf("done, %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
