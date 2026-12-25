// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Large fonts, as a browser loads them: through a loader of the program's own, from a file that it mapped, more than once.
// What DirectWrite reads has to be right and to stay in the file: only a small part of its size may become memory.
#include "test.hpp"
#include <dwrite_3.h>
#include <psapi.h>

struct Mapped {
    HANDLE file = INVALID_HANDLE_VALUE, map = nullptr;
    const BYTE *at = nullptr;
    UINT64 size = 0;
    explicit Mapped(const wchar_t *path) {
        file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER n;
        if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &n)) return;
        size = (UINT64)n.QuadPart;
        map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        at = map ? (const BYTE *)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0) : nullptr;
    }
    ~Mapped() { if (at) UnmapViewOfFile(at); if (map) CloseHandle(map); if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};
static int open_streams, open_fragments;
struct Stream : Own<IDWriteFontFileStream> {
    Mapped m;
    explicit Stream(const wchar_t *path) : m(path) { open_streams++; }
    ~Stream() { open_streams--; }
    HRESULT STDMETHODCALLTYPE ReadFileFragment(const void **start, UINT64 from, UINT64 n, void **context) override {
        *context = nullptr;
        if (!m.at || from > m.size || n > m.size - from) { *start = nullptr; return E_FAIL; }
        *start = m.at + from;
        open_fragments++;
        return S_OK;
    }
    void STDMETHODCALLTYPE ReleaseFileFragment(void *) override { open_fragments--; }
    HRESULT STDMETHODCALLTYPE GetFileSize(UINT64 *n) override { *n = m.size; return m.at ? S_OK : E_FAIL; }
    HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64 *t) override { *t = 0; return E_NOTIMPL; }
};
struct Loader : Own<IDWriteFontFileLoader> {
    HRESULT STDMETHODCALLTYPE CreateStreamFromKey(const void *key, UINT32 size, IDWriteFontFileStream **out) override {
        *out = size > 2 ? new Stream((const wchar_t *)key) : nullptr;
        return *out ? S_OK : E_FAIL;
    }
};
static UINT32 be32(const BYTE *p) { return (UINT32)p[0] << 24 | (UINT32)p[1] << 16 | (UINT32)p[2] << 8 | p[3]; }
static UINT32 be16(const BYTE *p) { return (UINT32)p[0] << 8 | p[1]; }
static double used() {
    PROCESS_MEMORY_COUNTERS_EX c = {};
    c.cb = sizeof c;
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&c, sizeof c);
    return c.PrivateUsage / 1048576.0;
}

static void one(IDWriteFactory *f, const wchar_t *path) {
    Mapped m(path);
    if (!m.at) { printf("  no %ls\n", path); return; }
    double before = used();
    Loader *loader = new Loader;
    OK(f->RegisterFontFileLoader(loader));
    UINT32 tables = 0, count = 0;
    // Twice, as two processes' worth of requests for the same font come from a browser.
    for (int again = 0; again < 2; again++) {
        IDWriteFontFile *file = nullptr;
        OK(f->CreateCustomFontFileReference(path, (UINT32)(2 * wcslen(path) + 2), loader, &file));
        BOOL good = FALSE; DWRITE_FONT_FILE_TYPE type; DWRITE_FONT_FACE_TYPE kind; count = 0;
        OK(file->Analyze(&good, &type, &kind, &count));
        CHECK(good && count == (be32(m.at) == 0x74746366 ? be32(m.at + 8) : 1));
        std::vector<IDWriteFontFace *> faces;
        for (UINT32 i = 0; good && i < count; i++) {
            IDWriteFontFace *face = nullptr;
            OK(f->CreateFontFace(kind, 1, &file, i, DWRITE_FONT_SIMULATIONS_NONE, &face));
            faces.push_back(face);
            CHECK(face->GetIndex() == i);
            const BYTE *head = m.at + (count > 1 ? be32(m.at + 12 + 4 * i) : 0);
            for (UINT32 k = 0; k < be16(head + 4); k++) {
                const BYTE *r = head + 12 + 16 * k;
                const void *at = nullptr; void *context = nullptr; UINT32 size = 0; BOOL there = FALSE;
                OK(face->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG(r[0], r[1], r[2], r[3]), &at, &size, &context, &there));
                bool same = there && size == be32(r + 12) && !memcmp(at, m.at + be32(r + 8), size);
                checks++; tables++;
                if (!same) { printf("%.4s of %u: ", (const char *)r, i); fail("a table differs", __LINE__, (long)size); }
                // Functions of Windows take it as well.
                if (same && size > 0x20000) { wchar_t a[8]; CHECK(MultiByteToWideChar(1252, 0, (const char *)at + size - 8, 8, a, 8) == 8); }
                face->ReleaseFontTable(context);
            }
        }
        double now = used() - before, most = m.size / 1048576.0 / 8 + 24;
        printf("  %ls: %.0f MB in the file, %u fonts, %.1f MB of memory\n", wcsrchr(path, L'\\') + 1, m.size / 1048576.0, count, now);
        checks++;
        if (now > most) fail("too much of the file became memory", __LINE__, (long)now);
        for (auto *&face : faces) GONE(face);
        drop(file);
    }
    OK(f->UnregisterFontFileLoader(loader));
    loader->Release();
    CHECK(tables > 0 && !open_fragments && !open_streams);
}
int main() {
    CoInitialize(nullptr);
    IDWriteFactory *f = nullptr;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&f))) { printf("no factory\n"); return 1; }
    for (const wchar_t *name : { L"seguiemj.ttf", L"msyh.ttc", L"simsun.ttc", L"arial.ttf", L"Songti.ttc", L"AppleSDGothicNeo.ttc", L"Helvetica.ttc" }) one(f, (std::wstring(L"C:\\Windows\\Fonts\\") + name).c_str());
    printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
