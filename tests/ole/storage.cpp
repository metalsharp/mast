// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/storage.cpp: compound files on disk and in memory: streams, storages, transactions and enumeration.
#include "check.h"

static const DWORD EX = STGM_READWRITE | STGM_SHARE_EXCLUSIVE;
static void files() {
    IStorage *g = NULL, *u = NULL; IStream *s = NULL; ULONG n; char b[8] = {}; std::vector<char> big(100000, 'x'), back(100001);
    IS(StgCreateDocfile(L"one.dat", EX | STGM_CREATE, 0, &g), S_OK); if (!g) return;
    IS(g->SetClass(IID_IStream), S_OK);
    IS(g->CreateStream(L"Small", EX, 0, 0, &s), S_OK); IS(s->Write("small", 5, &n), S_OK); s->Release();
    IS(g->CreateStream(L"Big", EX, 0, 0, &s), S_OK); IS(s->Write(big.data(), 100000, &n), S_OK); s->Release();
    IS(g->CreateStream(L"Big", EX, 0, 0, &s), STG_E_FILEALREADYEXISTS); IS(g->CreateStream(L"a/b", EX, 0, 0, &s), STG_E_INVALIDNAME);
    IS(g->CreateStorage(L"Sub", EX, 0, 0, &u), S_OK); IS(u->CreateStream(L"Inner", EX, 0, 0, &s), S_OK); s->Write("in", 2, NULL); s->Release(); u->Release();
    IS(g->Commit(STGC_DEFAULT), S_OK); IS(g->Release(), 0);
    IS(StgIsStorageFile(L"one.dat"), S_OK); IS(StgOpenStorage(L"none.dat", NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &g), STG_E_FILENOTFOUND);
    IS(StgOpenStorage(L"one.dat", NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &g), S_OK); if (!g) return;
    STATSTG t; IS(g->Stat(&t, STATFLAG_NONAME), S_OK); IS(t.type, STGTY_STORAGE); CHECK(t.clsid == IID_IStream);
    IS(g->OpenStream(L"Small", NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &s), S_OK); IS(s->Read(b, 8, &n), S_OK); IS(n, 5); CHECK(!memcmp(b, "small", 5)); IS(s->Write("x", 1, &n), STG_E_ACCESSDENIED); s->Release();
    IS(g->OpenStream(L"big", NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &s), S_OK); IS(s->Read(back.data(), 100001, &n), S_OK); IS(n, 100000); CHECK(!memcmp(back.data(), big.data(), 100000)); s->Release();
    IEnumSTATSTG *e = NULL; int c = 0; IS(g->EnumElements(0, NULL, 0, &e), S_OK); while (e && e->Next(1, &t, NULL) == S_OK) { c++; CoTaskMemFree(t.pwcsName); } IS(c, 3); if (e) e->Release();
    g->Release();
    HANDLE h = CreateFileW(L"plain.dat", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD w; WriteFile(h, "plain text", 10, &w, NULL); CloseHandle(h);
    IS(StgIsStorageFile(L"plain.dat"), S_FALSE); IS(StgOpenStorage(L"plain.dat", NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &g), STG_E_FILEALREADYEXISTS);
}
static void memory() {
    ILockBytes *l = NULL; IStorage *g = NULL, *u = NULL; IStream *s = NULL; STATSTG t;
    IS(CreateILockBytesOnHGlobal(NULL, TRUE, &l), S_OK); IS(StgCreateDocfileOnILockBytes(l, EX | STGM_CREATE | STGM_TRANSACTED, 0, &g), S_OK); if (!g) return;
    IS(g->CreateStream(L"Kept", EX, 0, 0, &s), S_OK); s->Release(); IS(g->Commit(0), S_OK);
    IS(g->CreateStream(L"Lost", EX, 0, 0, &s), S_OK); IS(g->Revert(), S_OK); IS(s->Write("x", 1, NULL), STG_E_REVERTED); s->Release();
    IS(g->OpenStream(L"Lost", NULL, EX, 0, &s), STG_E_FILENOTFOUND); IS(g->OpenStream(L"Kept", NULL, EX, 0, &s), S_OK); s->Release();
    IS(g->RenameElement(L"Kept", L"Renamed"), S_OK); IS(g->OpenStream(L"Renamed", NULL, EX, 0, &s), S_OK); IS(g->DestroyElement(L"Renamed"), S_OK); IS(s->Read(&t, 1, NULL), STG_E_REVERTED); s->Release();
    g->Release(); IS(StgIsStorageILockBytes(l), S_OK); IS(StgOpenStorageOnILockBytes(l, NULL, EX, NULL, 0, &g), S_OK);
    if (g) { IS(g->OpenStream(L"Kept", NULL, EX, 0, &s), S_OK); s->Release(); IS(g->OpenStorage(L"Kept", NULL, EX, NULL, 0, &u), STG_E_FILENOTFOUND); g->Release(); }
    IS(l->Release(), 0);
}
static const Test tests[] = { { "files", files }, { "memory", memory } };
MAIN(tests)
