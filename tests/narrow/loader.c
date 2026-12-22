// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The loader's lock, who hears of DLLs, a watch on a registry key, and the list of a process's handles. What it prints is the same
// for 32-bit and 64-bit programs, see loader.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } TEXT_OF;
typedef struct { ULONG Flags; const TEXT_OF *FullDllName, *BaseDllName; PVOID DllBase; ULONG SizeOfImage; } TOLD;
typedef VOID(CALLBACK *HEARER)(ULONG reason, const TOLD *data, PVOID context);
typedef LONG(NTAPI *REGISTER)(ULONG flags, HEARER function, PVOID context, PVOID *cookie);
typedef LONG(NTAPI *UNREGISTER)(PVOID cookie);
typedef LONG(NTAPI *LOCK)(ULONG flags, ULONG *state, ULONG_PTR *cookie);
typedef LONG(NTAPI *UNLOCK)(ULONG flags, ULONG_PTR cookie);
typedef LONG(NTAPI *QUERY)(HANDLE process, ULONG class, PVOID to, ULONG size, ULONG *got);

static int heard, started;
static HMODULE base;
static VOID CALLBACK hear(ULONG reason, const TOLD *data, PVOID context) {
    if (lstrcmpiW(data->BaseDllName->Buffer, L"winusb.dll")) return;
    heard++;
    base = data->DllBase;
    WCHAR *full = data->FullDllName->Buffer;
    say("told %d, [%S], full [%S], size %d, context %d\n", reason, data->BaseDllName->Buffer, full, data->SizeOfImage != 0, (int)(INT_PTR)context);
}
static DWORD WINAPI thread(void *unused) { started = 1; return 5; }
static LOCK lock;
static UNLOCK unlock;
static DWORD WINAPI other(void *unused) {
    // It was made before the lock was taken.
    WaitForSingleObject(unused, INFINITE);
    ULONG state = 9;
    ULONG_PTR cookie = 9;
    LONG r = lock(2, &state, &cookie);
    say("only tried: %x, state %d, cookie %d\n", r, state, cookie != 0);
    return 0;
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    REGISTER reg = (REGISTER)GetProcAddress(nt, "LdrRegisterDllNotification");
    UNREGISTER unreg = (UNREGISTER)GetProcAddress(nt, "LdrUnregisterDllNotification");
    lock = (LOCK)GetProcAddress(nt, "LdrLockLoaderLock");
    unlock = (UNLOCK)GetProcAddress(nt, "LdrUnlockLoaderLock");
    PVOID cookie = NULL;
    say("registered %x", reg(0, hear, (PVOID)7, &cookie));
    say(", cookie %d\n", cookie != NULL);
    HMODULE m = LoadLibraryA("winusb.dll");
    say("loaded %d, told %d, the same %d\n", m != NULL, heard, m == base);
    LONG taken = unreg(cookie);
    say("taken off %x, again %x\n", taken, unreg(cookie));

    HANDLE go = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE tries = CreateThread(NULL, 0, other, go, 0, NULL);
    Sleep(50);
    ULONG state = 0;
    ULONG_PTR key = 0;
    LONG r = lock(0, &state, &key);
    say("locked %x, state %d, cookie %d\n", r, state, key != 0);
    HANDLE t = CreateThread(NULL, 0, thread, NULL, 0, NULL);
    r = WaitForSingleObject(t, 100);
    say("a thread that begins waits: %x, started %d\n", r, started);
    SetEvent(go);
    // The other ends only when it gets the lock too.
    say("the other: %x\n", WaitForSingleObject(tries, 200));
    say("unlocked %x\n", unlock(0, key));
    r = WaitForSingleObject(t, 5000);
    say("now it runs: %x, started %d\n", r, started);
    say("the other: %x\n", WaitForSingleObject(tries, 5000));

    HKEY k;
    HANDLE changed = CreateEventA(NULL, FALSE, FALSE, NULL);
    r = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\MastLoaderTest", 0, NULL, 0, KEY_NOTIFY, NULL, &k, NULL);
    say("key %d", r);
    say(", watched %d\n", RegNotifyChangeKeyValue(k, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET | 0x10000000, changed, TRUE));
    say("before %x", WaitForSingleObject(changed, 0));
    RegSetKeyValueA(HKEY_CURRENT_USER, "Software\\MastLoaderTest", "value", REG_SZ, "x", 2);
    say(", after %x\n", WaitForSingleObject(changed, 1000));
    RegCloseKey(k);
    RegDeleteTreeA(HKEY_CURRENT_USER, "Software\\MastLoaderTest");
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", 0, KEY_NOTIFY, &k);
    say("Tcpip %d\n", r);

    ULONG handles[1000], got = 0;
    QUERY query = (QUERY)GetProcAddress(nt, "NtQueryInformationProcess");
    r = query(GetCurrentProcess(), 58, handles, sizeof handles, &got);
    int found = 0;
    for (ULONG i = 0; i < got / 4; i++) if (handles[i] == (ULONG)(ULONG_PTR)changed) found++;
    say("handles %x, found %d\n", r, found);
    ExitProcess(0);
}
