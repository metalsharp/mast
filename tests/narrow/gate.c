// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// System calls that a program makes itself: the numbers of the services from the places of the Zw names, and 64-bit code
// that makes the calls, which a 32-bit program enters by a far call to the selector 0x33.
#include <windows.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
// The arguments and results are at RDI. mov eax, [rdi]; mov r10, [rdi + 8]; mov rdx, [rdi + 16]; mov r8, [rdi + 24]; mov r9,
// [rdi + 32]; sub rsp, 30; mov rcx, [rdi + 40]; mov [rsp + 28], rcx; syscall; add rsp, 30; mov [rdi + 48], rax; mov rax,
// gs:[30]; mov [rdi + 56], rax; retf.
static unsigned char code[] = {
    0x8b, 0x07, 0x4c, 0x8b, 0x57, 0x08, 0x48, 0x8b, 0x57, 0x10, 0x4c, 0x8b, 0x47, 0x18, 0x4c, 0x8b, 0x4f, 0x20, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b,
    0x4f, 0x28, 0x48, 0x89, 0x4c, 0x24, 0x28, 0x0f, 0x05, 0x48, 0x83, 0xc4, 0x30, 0x48, 0x89, 0x47, 0x30, 0x65, 0x48, 0x8b, 0x04, 0x25, 0x30, 0x00,
    0x00, 0x00, 0x48, 0x89, 0x47, 0x38, 0xcb };
typedef struct { unsigned long long number, a[5], result, teb; } Call;
static unsigned char *place;
static void enter(Call *c) {
#ifdef _WIN64
    __asm__ volatile("call *%1" :: "D"(c), "a"(place) : "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc");
#else
    struct { DWORD at; WORD selector; } far_place = { (DWORD)place, 0x33 };
    __asm__ volatile("lcall *%1" :: "D"(c), "m"(far_place) : "eax", "ecx", "edx", "memory", "cc");
#endif
}
static DWORD base;
static BYTE *image;
static IMAGE_EXPORT_DIRECTORY *table;
static DWORD address(const char *name) { return (DWORD)((BYTE *)GetProcAddress((HMODULE)image, name) - image); }
static int rank(const char *name, int *all) {
    DWORD *names = (DWORD *)(image + table->AddressOfNames), *functions = (DWORD *)(image + table->AddressOfFunctions), at = address(name);
    WORD *numbers = (WORD *)(image + table->AddressOfNameOrdinals);
    int n = 0, below = 0;
    for (DWORD i = 0; i < table->NumberOfNames; i++) {
        const char *s = (const char *)(image + names[i]);
        if (s[0] != 'Z' || s[1] != 'w') continue;
        n++;
        if (functions[numbers[i]] < at) below++;
    }
    *all = n;
    return below;
}
void start(void) {
    int all = 0;
    image = (BYTE *)GetModuleHandleA("ntdll.dll");
    table = (IMAGE_EXPORT_DIRECTORY *)(image + ((IMAGE_NT_HEADERS *)(image + ((IMAGE_DOS_HEADER *)image)->e_lfanew))->OptionalHeader.DataDirectory[0].VirtualAddress);
    int close = rank("ZwClose", &all), query = rank("ZwQueryInformationProcess", &all), memory = rank("ZwAllocateVirtualMemory", &all);
    say("%d services; close %x, query %x, allocate %x\n", all, close, query, memory);
    place = VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    for (unsigned i = 0; i < sizeof code; i++) place[i] = code[i];
#ifdef _WIN64
    place[sizeof code - 1] = 0xC3;
#endif
    Call c = { close, { 0x12344 } };
    enter(&c);
    say("close nothing: %08x, a teb %d\n", (DWORD)c.result, c.teb != 0);
    // PROCESS_BASIC_INFORMATION has 48 bytes in the 64-bit layout, whoever asks.
    static unsigned long long basic[7];
    static DWORD got;
    basic[6] = 77;
    Call q = { query, { ~0ull, 0, (ULONG_PTR)basic, 48, (ULONG_PTR)&got } };
    enter(&q);
    say("query: %08x, %d bytes, this process %d, a peb %d, what follows %d\n", (DWORD)q.result, got, basic[4] == GetCurrentProcessId(), basic[1] != 0, (int)basic[6]);
    q.a[3] = 24;
    enter(&q);
    say("too little: %08x\n", (DWORD)q.result);
    q.a[3] = 48;
    q.a[4] = 1;
    basic[4] = 5;
    enter(&q);
    say("a bad address: %08x, nothing written %d", (DWORD)q.result, basic[4] == 5);
    typedef LONG (WINAPI *Query)(HANDLE, int, void *, ULONG, ULONG *);
    say(", and by name %08x\n", ((Query)GetProcAddress((HMODULE)image, "NtQueryInformationProcess"))(GetCurrentProcess(), 0, (void *)16, sizeof(void *) * 6, NULL));
    q.a[4] = 0;
    q.a[2]++;
    enter(&q);
    say("a crooked one: %08x\n", (DWORD)q.result);
    CreateFileA("\\\\.\\NoSuchDevice", 0, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD first = GetLastError();
    CreateFileA("\\\\.\\NoSuchDevice\\name", 0, 0, NULL, OPEN_EXISTING, 0, NULL);
    say("no device: %d, below it %d\n", first, GetLastError());
    HANDLE e = CreateEventA(NULL, TRUE, FALSE, NULL);
    Call d = { close, { (ULONG_PTR)e } };
    enter(&d);
    say("close an event: %08x, and it is gone %d\n", (DWORD)d.result, !SetEvent(e));
    HANDLE debug = NULL;
    static DWORD type[64];
    LONG made = ((LONG (WINAPI *)(HANDLE *, DWORD, void *, ULONG))GetProcAddress((HMODULE)image, "NtCreateDebugObject"))(&debug, 0x1F000F, NULL, 0);
    LONG asked = ((Query)GetProcAddress((HMODULE)image, "NtQueryObject"))(debug, 2, type, sizeof type, NULL);
    DWORD *after = type + 2 * sizeof(void *) / 4;
    char name[20] = "";
    WideCharToMultiByte(CP_ACP, 0, *(WCHAR **)(type + sizeof(void *) / 4), -1, name, 20, NULL, NULL);
    DWORD waited = WaitForSingleObject(debug, 0);
    say("a debug object: %08x, %08x, %s, %d of them with %d handles, wait %x, closed %d\n", made, asked, name, after[0], after[1], waited, CloseHandle(debug));
    HANDLE again = NULL;
    ((LONG (WINAPI *)(HANDLE *, DWORD, void *, ULONG))GetProcAddress((HMODULE)image, "NtCreateDebugObject"))(&again, 0x1F000F, NULL, 0);
    LONG over = ((Query)GetProcAddress((HMODULE)image, "NtQueryObject"))(again, 2, type, sizeof type, type + sizeof(void *) / 4);
    say("the length in the answer: %08x, %d\n", over, type[sizeof(void *) / 4] == (sizeof(void *) == 8 ? 128 : 120));
    base = 0;
    for (int i = 0; i < 20000; i++) { c.number = close; c.a[0] = 0x12344; enter(&c); base += (DWORD)c.result == 0xC0000008; }
    say("%d of 20000\n", base);
    ExitProcess(0);
}
