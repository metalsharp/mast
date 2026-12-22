// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Files and folders.

#include "../test.h"

static HANDLE f, g;
static u32 n;
static char b[600];
#define ROOT "C:\\conformance\\"
static HANDLE make(const char *name, const char *text) {
    HANDLE h = CreateFileA(name, GENERIC_READ_ | GENERIC_WRITE_, SHARE_READ | SHARE_WRITE | SHARE_DELETE, 0, CREATE_ALWAYS, NORMAL, 0);
    WriteFile(h, text, text_length(text), &n, 0);
    return h;
}
static void file(const char *name, const char *text) { CloseHandle(make(name, text)); }

static void opening(void) {
    FOR(CreateDirectoryA); CASE("new"); LAST(CreateDirectoryA("C:\\conformance", 0), 1, ANY); CASE("there already"); LAST(CreateDirectoryA("C:\\conformance", 0), 0, ERROR_ALREADY_EXISTS);
    CASE("in a folder that isn't there"); LAST(CreateDirectoryA("C:\\conformance\\no\\deep", 0), 0, ERROR_PATH_NOT_FOUND);
    FOR(CreateFileA);
    CASE("OPEN_EXISTING, no file"); LAST(CreateFileA(ROOT "no", GENERIC_READ_, 0, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_FILE_NOT_FOUND);
    CASE("OPEN_EXISTING, no folder"); LAST(CreateFileA(ROOT "no\\no", GENERIC_READ_, 0, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_PATH_NOT_FOUND);
    CASE("TRUNCATE_EXISTING, no file"); LAST(CreateFileA(ROOT "no", GENERIC_WRITE_, 0, 0, TRUNCATE_EXISTING, 0, 0), INVALID, ERROR_FILE_NOT_FOUND);
    CASE("CREATE_NEW"); SetLastError(0xBAD); f = CreateFileA(ROOT "a", GENERIC_WRITE_, 0, 0, CREATE_NEW, 0, 0); n = GetLastError(); TRUE_("opened", f != INVALID); IS("last error", n, 0);
    CASE("a file that is open without sharing"); LAST(CreateFileA(ROOT "a", GENERIC_READ_, SHARE_READ | SHARE_WRITE, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_SHARING_VIOLATION); CloseHandle(f);
    CASE("CREATE_NEW, there already"); LAST(CreateFileA(ROOT "a", GENERIC_WRITE_, 0, 0, CREATE_NEW, 0, 0), INVALID, ERROR_FILE_EXISTS);
    file(ROOT "a", "text");
    CASE("CREATE_ALWAYS, there already"); SetLastError(0xBAD); f = CreateFileA(ROOT "a", GENERIC_READ_ | GENERIC_WRITE_, 0, 0, CREATE_ALWAYS, 0, 0); IS("last error", GetLastError(), ERROR_ALREADY_EXISTS); IS("size", GetFileSize(f, 0), 0); CloseHandle(f);
    CASE("OPEN_ALWAYS, there already"); SetLastError(0xBAD); f = CreateFileA(ROOT "a", GENERIC_READ_, 0, 0, OPEN_ALWAYS, 0, 0); IS("last error", GetLastError(), ERROR_ALREADY_EXISTS); CloseHandle(f);
    CASE("OPEN_ALWAYS, new"); SetLastError(0xBAD); f = CreateFileA(ROOT "new", GENERIC_READ_, 0, 0, OPEN_ALWAYS, 0, 0); IS("last error", GetLastError(), 0); CloseHandle(f);
    CASE("a folder without FILE_FLAG_BACKUP_SEMANTICS"); LAST(CreateFileA("C:\\conformance", GENERIC_READ_, 7, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_ACCESS_DENIED);
    CASE("a folder with it"); f = CreateFileA("C:\\conformance", GENERIC_READ_, 7, 0, OPEN_EXISTING, BACKUP_SEMANTICS, 0); TRUE_("opened", f != INVALID); CloseHandle(f);
    CASE("an access mode that isn't shared back"); f = CreateFileA(ROOT "a", GENERIC_WRITE_, SHARE_READ, 0, OPEN_EXISTING, 0, 0); LAST(CreateFileA(ROOT "a", GENERIC_READ_, SHARE_READ, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_SHARING_VIOLATION); CloseHandle(f);
    CASE("a creation disposition that doesn't exist"); LAST(CreateFileA(ROOT "a", GENERIC_READ_, 0, 0, 9, 0, 0), INVALID, ERROR_INVALID_PARAMETER);
    CASE("FILE_FLAG_DELETE_ON_CLOSE"); f = CreateFileA(ROOT "gone", GENERIC_WRITE_, 0, 0, CREATE_NEW, DELETE_ON_CLOSE, 0); CloseHandle(f); IS("attributes after it", GetFileAttributesA(ROOT "gone"), INVALID_SIZE);
    SEE("windows/win32/fileio/naming-a-file"); CASE("reserved characters"); LAST(CreateFileA(ROOT "a<b", GENERIC_WRITE_, 0, 0, CREATE_NEW, 0, 0), INVALID, ERROR_INVALID_NAME);
    CASE("case doesn't count"); f = CreateFileA("c:/CONFORMANCE/A", GENERIC_READ_, 0, 0, OPEN_EXISTING, 0, 0); TRUE_("opened", f != INVALID); CloseHandle(f);
    CASE("\\\\?\\"); f = CreateFileA("\\\\?\\C:\\conformance\\a", GENERIC_READ_, 0, 0, OPEN_EXISTING, 0, 0); TRUE_("opened", f != INVALID); CloseHandle(f);
    CASE("NUL is a device in every folder"); f = CreateFileA("NUL", GENERIC_WRITE_, 0, 0, OPEN_EXISTING, 0, 0); TRUE_("opened", f != INVALID); IS("a write", WriteFile(f, "x", 1, &n, 0), 1); CloseHandle(f);
}

static void contents(void) {
    u64 at; OVERLAPPED o = {};
    f = make(ROOT "data", "0123456789");
    FOR(SetFilePointerEx); CASE("FILE_BEGIN"); LAST(SetFilePointerEx(f, 4, &at, 0), 1, ANY); IS("position", at, 4); CASE("FILE_CURRENT"); SetFilePointerEx(f, -2, &at, 1); IS("position", at, 2); CASE("FILE_END"); SetFilePointerEx(f, -1, &at, 2); IS("position", at, 9);
    CASE("before the start"); LAST(SetFilePointerEx(f, -20, &at, 0), 0, ERROR_NEGATIVE_SEEK); CASE("past the end"); SetFilePointerEx(f, 100, &at, 0); IS("position", at, 100); IS("the size stays", GetFileSize(f, 0), 10);
    FOR(SetFilePointer); CASE("a small move"); LAST(SetFilePointer(f, 3, 0, 0), 3, ANY); CASE("before the start"); LAST(SetFilePointer(f, -20, 0, 1), INVALID_SIZE, ERROR_NEGATIVE_SEEK);
    FOR(ReadFile); CASE("some bytes"); LAST(ReadFile(f, b, 4, &n, 0), 1, ANY); IS("count", n, 4); TRUE_("bytes", same_bytes(b, "3456", 4)); CASE("to the end"); ReadFile(f, b, 100, &n, 0); IS("count", n, 3); CASE("at the end"); LAST(ReadFile(f, b, 100, &n, 0), 1, ANY); IS("count", n, 0);
    CASE("an OVERLAPPED gives the place"); o.offset = 8; LAST(ReadFile(f, b, 100, &n, &o), 1, ANY); IS("count", n, 2); IS("the position moves", SetFilePointer(f, 0, 0, 1), 10); CASE("an OVERLAPPED past the end"); o.offset = 50; LAST(ReadFile(f, b, 1, &n, &o), 0, ERROR_HANDLE_EOF);
    CASE("a handle that isn't one"); LAST(ReadFile((HANDLE)0x1234, b, 1, &n, 0), 0, ERROR_INVALID_HANDLE); CASE("a buffer that isn't there"); SetFilePointer(f, 0, 0, 0); LAST(ReadFile(f, (void *)16, 1, &n, 0), 0, ERROR_NOACCESS);
    FOR(WriteFile); CASE("no right to write"); g = CreateFileA(ROOT "data", GENERIC_READ_, 7, 0, OPEN_EXISTING, 0, 0); LAST(WriteFile(g, "x", 1, &n, 0), 0, ERROR_ACCESS_DENIED); CloseHandle(g);
    CASE("at the end"); SetFilePointer(f, 0, 0, 2); LAST(WriteFile(f, "abc", 3, &n, 0), 1, ANY); IS("count", n, 3); IS("size", GetFileSize(f, 0), 13); CASE("0 bytes"); LAST(WriteFile(f, "", 0, &n, 0), 1, ANY);
    CASE("FILE_APPEND_DATA alone"); g = CreateFileA(ROOT "data", 4, 7, 0, OPEN_EXISTING, 0, 0); WriteFile(g, "Z", 1, &n, 0); CloseHandle(g); IS("size", GetFileSize(f, 0), 14);
    FOR(SetEndOfFile); CASE("shorter"); SetFilePointer(f, 5, 0, 0); LAST(SetEndOfFile(f), 1, ANY); IS("size", GetFileSize(f, 0), 5); CASE("longer"); SetFilePointer(f, 8, 0, 0); SetEndOfFile(f); IS("size", GetFileSize(f, 0), 8);
    FOR(GetFileSizeEx); CASE("a file"); LAST(GetFileSizeEx(f, &at), 1, ANY); IS("size", at, 8); CASE("no file"); LAST(GetFileSizeEx((HANDLE)0x1234, &at), 0, ERROR_INVALID_HANDLE); FOR(GetFileType); CASE("a file"); LAST(GetFileType(f), 1, 0); FOR(FlushFileBuffers); CASE("a file"); LAST(FlushFileBuffers(f), 1, ANY);
    FILETIME t = {0x80000000, 0x01D50000}, u; FOR(SetFileTime); CASE("the time of the last write"); LAST(SetFileTime(f, 0, 0, &t), 1, ANY); FOR(GetFileTime); CASE("after SetFileTime"); GetFileTime(f, 0, 0, &u); IS("low", u.low, t.low); IS("high", u.high, t.high);
    FILE_INFORMATION i; FOR(GetFileInformationByHandle); CASE("a file"); LAST(GetFileInformationByHandle(f, &i), 1, ANY); IS("size", i.size_low, 8); IS("links", i.links, 1); IS("a folder", i.attributes & DIRECTORY, 0); IS("time", i.written.high, t.high);
    CloseHandle(f); FOR(CloseHandle); CASE("a second time"); LAST(CloseHandle(f), 0, ERROR_INVALID_HANDLE); CASE("INVALID_HANDLE_VALUE is the process itself"); LAST(CloseHandle(GetCurrentProcess()), 1, ANY);
}

static void names(void) {
    FOR(GetFileAttributesA); CASE("a folder"); IS("folder", GetFileAttributesA("C:\\conformance") & DIRECTORY, DIRECTORY); CASE("no file"); LAST(GetFileAttributesA(ROOT "no"), INVALID_SIZE, ERROR_FILE_NOT_FOUND); CASE("no folder"); LAST(GetFileAttributesA(ROOT "no\\no"), INVALID_SIZE, ERROR_PATH_NOT_FOUND);
    file(ROOT "ro", "x"); FOR(SetFileAttributesA); CASE("read only"); LAST(SetFileAttributesA(ROOT "ro", READONLY), 1, ANY); IS("attribute", GetFileAttributesA(ROOT "ro") & READONLY, READONLY); CASE("no file"); LAST(SetFileAttributesA(ROOT "no", NORMAL), 0, ERROR_FILE_NOT_FOUND);
    FOR(CreateFileA); CASE("writing to a read-only file"); LAST(CreateFileA(ROOT "ro", GENERIC_WRITE_, 0, 0, OPEN_EXISTING, 0, 0), INVALID, ERROR_ACCESS_DENIED);
    FOR(DeleteFileA); CASE("a read-only file"); LAST(DeleteFileA(ROOT "ro"), 0, ERROR_ACCESS_DENIED); SetFileAttributesA(ROOT "ro", NORMAL); CASE("a file"); LAST(DeleteFileA(ROOT "ro"), 1, ANY); CASE("no file"); LAST(DeleteFileA(ROOT "ro"), 0, ERROR_FILE_NOT_FOUND); CASE("a folder"); LAST(DeleteFileA("C:\\conformance"), 0, ERROR_ACCESS_DENIED);
    CASE("a file that is open without FILE_SHARE_DELETE"); file(ROOT "held", "x"); f = CreateFileA(ROOT "held", GENERIC_READ_, SHARE_READ, 0, OPEN_EXISTING, 0, 0); LAST(DeleteFileA(ROOT "held"), 0, ERROR_SHARING_VIOLATION); CloseHandle(f);

    // WIN32_FIND_STREAM_DATA: the size, then the name in 296 units.
    { struct { long long size; wchar name[296]; } d; FOR(FindFirstStreamW); CASE("a file has its data"); HANDLE s = FindFirstStreamW(L"C:\\conformance\\data", 0, &d, 0); TRUE_("a handle", s != INVALID && s != 0); IS("size", d.size, 8);
      IS("the name's start", d.name[0] == ':' && d.name[1] == ':' && d.name[2] == '$' && d.name[6] == 'A' && d.name[7] == 0, 1); FOR(FindNextStreamW); CASE("after the only one"); LAST(FindNextStreamW(s, &d), 0, ERROR_HANDLE_EOF); FOR(FindClose); CASE("a stream search"); LAST(FindClose(s), 1, ANY);
      FOR(FindFirstStreamW); CASE("a folder has none"); LAST(FindFirstStreamW(L"C:\\conformance", 0, &d, 0), INVALID, ERROR_HANDLE_EOF); CASE("no file"); LAST(FindFirstStreamW(L"C:\\conformance\\no", 0, &d, 0), INVALID, ERROR_FILE_NOT_FOUND); CASE("a level that isn't there"); LAST(FindFirstStreamW(L"C:\\conformance\\data", 1, &d, 0), INVALID, ERROR_INVALID_PARAMETER);
      u32 high = 7; FOR(GetCompressedFileSizeW); CASE("a file"); LAST(GetCompressedFileSizeW(L"C:\\conformance\\data", &high), 8, ANY); IS("the high half", high, 0); }

    FOR(CopyFileA); CASE("a copy"); LAST(CopyFileA(ROOT "data", ROOT "copy", 1), 1, ANY); f = CreateFileA(ROOT "copy", GENERIC_READ_, 0, 0, OPEN_EXISTING, 0, 0); IS("size", GetFileSize(f, 0), 8); CloseHandle(f); CASE("over a file that mustn't be"); LAST(CopyFileA(ROOT "data", ROOT "copy", 1), 0, ERROR_FILE_EXISTS); CASE("over a file"); LAST(CopyFileA(ROOT "a", ROOT "copy", 0), 1, ANY); CASE("no file"); LAST(CopyFileA(ROOT "no", ROOT "copy", 0), 0, ERROR_FILE_NOT_FOUND);
    FOR(MoveFileA); CASE("a new name"); LAST(MoveFileA(ROOT "copy", ROOT "moved"), 1, ANY); IS("the old name", GetFileAttributesA(ROOT "copy"), INVALID_SIZE); CASE("a name that is taken"); LAST(MoveFileA(ROOT "moved", ROOT "data"), 0, ERROR_ALREADY_EXISTS); CASE("no file"); LAST(MoveFileA(ROOT "no", ROOT "x"), 0, ERROR_FILE_NOT_FOUND);
    CASE("only the case"); MoveFileA(ROOT "moved", ROOT "Moved"); FIND_DATAA d; g = FindFirstFileA(ROOT "moved", &d); TEXT("name", d.name, "Moved"); FindClose(g);
    FOR(MoveFileExA); CASE("MOVEFILE_REPLACE_EXISTING"); LAST(MoveFileExA(ROOT "moved", ROOT "data", 1), 1, ANY);
    CreateDirectoryA(ROOT "dir", 0); file(ROOT "dir\\one.txt", "1"); file(ROOT "dir\\two.TXT", "22"); file(ROOT "dir\\three.dat", "333");
    FOR(MoveFileA); CASE("a folder with what is in it"); LAST(MoveFileA(ROOT "dir", ROOT "folder"), 1, ANY); IS("a file in it", GetFileAttributesA(ROOT "folder\\one.txt") != INVALID_SIZE, 1);
    FOR(RemoveDirectoryA); CASE("not empty"); LAST(RemoveDirectoryA(ROOT "folder"), 0, ERROR_DIR_NOT_EMPTY); CASE("a file"); LAST(RemoveDirectoryA(ROOT "data"), 0, ERROR_DIRECTORY); CASE("none"); LAST(RemoveDirectoryA(ROOT "no"), 0, ERROR_FILE_NOT_FOUND);

    FOR(FindFirstFileA); int count = 0, size = 0; CASE("*.txt"); f = FindFirstFileA(ROOT "folder\\*.txt", &d); do { count++; size += d.size_low; } while (FindNextFileA(f, &d)); IS("last error at the end", GetLastError(), ERROR_NO_MORE_FILES); IS("count", count, 2); IS("sizes", size, 3); FOR(FindClose); CASE("a search"); LAST(FindClose(f), 1, ANY);
    FOR(FindFirstFileA); CASE("* has . and .."); f = FindFirstFileA(ROOT "folder\\*", &d); TEXT("first", d.name, "."); FindNextFileA(f, &d); TEXT("second", d.name, ".."); count = 2; while (FindNextFileA(f, &d)) count++; IS("count", count, 5); FindClose(f);
    CASE("nothing fits"); LAST(FindFirstFileA(ROOT "folder\\*.zip", &d), INVALID, ERROR_FILE_NOT_FOUND); CASE("no folder"); LAST(FindFirstFileA(ROOT "no\\*", &d), INVALID, ERROR_PATH_NOT_FOUND); CASE("? is one character or none"); f = FindFirstFileA(ROOT "folder\\???.t??", &d); count = 1; while (FindNextFileA(f, &d)) count++; IS("count", count, 2); FindClose(f);
}

static void paths(void) {
    char *part = 0;
    FOR(GetFullPathNameA); CASE("dots"); IS("result", GetFullPathNameA("C:\\a\\.\\b\\..\\c.txt", 600, b, &part), 10); TEXT("path", b, "C:\\a\\c.txt"); TEXT("file part", part, "c.txt"); CASE("too small gives the size with the zero"); IS("result", GetFullPathNameA("C:\\abc", 3, b, 0), 7); CASE("a folder has no file part"); part = b; GetFullPathNameA("C:\\a\\", 600, b, &part); IS("file part", part, 0);
    CASE(".. doesn't leave the root"); GetFullPathNameA("C:\\..\\..\\x", 600, b, 0); TEXT("path", b, "C:\\x"); CASE("slashes"); GetFullPathNameA("C:/a/b", 600, b, 0); TEXT("path", b, "C:\\a\\b"); CASE("spaces and dots at the end"); GetFullPathNameA("C:\\a. . ", 600, b, 0); TEXT("path", b, "C:\\a"); CASE("a share"); GetFullPathNameA("\\\\server\\share\\a\\..\\..\\b", 600, b, 0); TEXT("path", b, "\\\\server\\share\\b");
    FOR(SetCurrentDirectoryA); CASE("a folder"); LAST(SetCurrentDirectoryA(ROOT "folder"), 1, ANY); FOR(GetCurrentDirectoryA); CASE("after it"); IS("result", GetCurrentDirectoryA(600, b), 21); TEXT("path", b, ROOT "folder"); CASE("too small"); IS("result", GetCurrentDirectoryA(4, b), 22);
    FOR(GetFullPathNameA); CASE("from the current folder"); GetFullPathNameA("..\\x", 600, b, 0); TEXT("path", b, ROOT "x"); CASE("from its drive"); GetFullPathNameA("\\x", 600, b, 0); TEXT("path", b, "C:\\x"); CASE("a drive without a root"); GetFullPathNameA("C:x", 600, b, 0); TEXT("path", b, ROOT "folder\\x");
    FOR(SetCurrentDirectoryA); CASE("no folder"); LAST(SetCurrentDirectoryA(ROOT "no"), 0, ERROR_FILE_NOT_FOUND); CASE("a file"); LAST(SetCurrentDirectoryA(ROOT "data"), 0, ERROR_DIRECTORY);
    FOR(CreateFileA); CASE("a path from the current folder"); f = CreateFileA("one.txt", GENERIC_READ_, 7, 0, OPEN_EXISTING, 0, 0); TRUE_("opened", f != INVALID); CloseHandle(f);
    FOR(SearchPathA); CASE("in the current folder"); IS("found", SearchPathA(0, "one", ".txt", 600, b, &part) != 0, 1); TEXT("file part", part, "one.txt"); CASE("in the system folder"); IS("found", SearchPathA(0, "kernel32.dll", 0, 600, b, &part) != 0, 1); CASE("nowhere"); LAST(SearchPathA(0, "nothing.xyz", 0, 600, b, 0), 0, ERROR_FILE_NOT_FOUND);
    FOR(GetTempPathA); CASE("ends with a backslash"); n = GetTempPathA(600, b); IS("length", n, text_length(b)); IS("last", b[n - 1], '\\'); char t[300];
    FOR(GetTempFileNameA); CASE("a number of its own"); n = GetTempFileNameA(b, "abcdef", 0, t); TRUE_("result", n); TRUE_("the prefix has three letters", same_bytes(t + text_length(b), "abc", 3)); IS("the file is there", GetFileAttributesA(t) != INVALID_SIZE, 1); DeleteFileA(t); CASE("a number from outside"); IS("result", GetTempFileNameA("C:\\x", "abc", 0x12, t), 0x12); TEXT("name", t, "C:\\x\\abc12.tmp");
    FOR(GetDriveTypeA); CASE("C:"); IS("result", GetDriveTypeA("C:\\"), 3); CASE("no drive"); IS("result", GetDriveTypeA("Q:\\"), 1); FOR(GetLogicalDrives); CASE("has C:"); IS("bit", GetLogicalDrives() & 4, 4);
    u64 mine, all, free; FOR(GetDiskFreeSpaceExA); CASE("C:"); LAST(GetDiskFreeSpaceExA("C:\\", &mine, &all, &free), 1, ANY); TRUE_("in order", mine <= all && free <= all && all != 0);
    SetCurrentDirectoryA("C:\\");
}

void test(void) { opening(); contents(); names(); paths(); }
