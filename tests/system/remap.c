// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A loaded module is a view of its image: UnmapViewOfFile takes it away, and a section of the program's own goes in its place, with
// other code at the same addresses. Programs that guard their own code do that to themselves.
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifdef REMAP_DLL
__declspec(dllexport) __attribute__((noinline)) int answer(void) { __asm__ volatile(""); return 0x1234567; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void *p) { return TRUE; }
#else
#define CHECK(x) do { if (!(x)) { printf("line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); return 1; } } while (0)
int main(void) {
    HMODULE m = LoadLibraryA("remap.dll");
    CHECK(m != NULL);
    int (*answer)(void) = (void *)GetProcAddress(m, "answer");
    CHECK(answer != NULL);
    for (int i = 0; i < 1000; i++) CHECK(answer() == 0x1234567);
    SIZE_T size = ((IMAGE_NT_HEADERS *)((char *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew))->OptionalHeader.SizeOfImage;
    HANDLE section = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_EXECUTE_READWRITE, 0, (DWORD)size, NULL);
    CHECK(section != NULL);
    char *copy = MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0);
    CHECK(copy != NULL);
    memcpy(copy, m, size);
    char *code = copy + ((char *)answer - (char *)m);
    int at = 0, other = 0x7654321;
    while (at < 32 && memcmp(code + at, "\x67\x45\x23\x01", 4)) at++;
    CHECK(at < 32);
    memcpy(code + at, &other, 4);
    CHECK(UnmapViewOfFile(copy));

    MEMORY_BASIC_INFORMATION i;
    CHECK(VirtualQuery(m, &i, sizeof i) && i.Type == MEM_IMAGE && i.State == MEM_COMMIT);
    CHECK(UnmapViewOfFile(m));
    CHECK(VirtualQuery(m, &i, sizeof i) && i.State == MEM_FREE);
    CHECK(!UnmapViewOfFile(m) && GetLastError() == ERROR_INVALID_ADDRESS);
    CHECK(MapViewOfFileEx(section, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0, m) == (void *)m);
    CHECK(VirtualQuery(m, &i, sizeof i) && i.Type == MEM_MAPPED && i.Protect == PAGE_EXECUTE_READ);
    for (int n = 0; n < 1000; n++) CHECK(answer() == 0x7654321);
    CHECK(GetModuleHandleA("remap.dll") == m && (void *)GetProcAddress(m, "answer") == (void *)answer);
    // Its rights are the section's, whatever VirtualProtect is asked for beyond them.
    DWORD was;
    CHECK(!VirtualProtect((void *)answer, 16, PAGE_EXECUTE_READWRITE, &was) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(VirtualProtect((void *)answer, 16, PAGE_READONLY, &was) && was == PAGE_EXECUTE_READ);
    puts("a module's place taken by a section: ok");
    fflush(stdout);
    // The DLL's own data can't be written now, so its end doesn't run.
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
#endif
