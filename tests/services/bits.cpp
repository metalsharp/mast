// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// BITS, with a server on this Mac that server.py is. `bits.exe PORT` tests a job from its start to its file;
// `bits.exe PORT leave` leaves a job half done, and `bits.exe PORT find` finds it in another process and has it finished.
#include "check.h"
#include <bits.h>
#include <bits1_5.h>
#include <bits2_0.h>
#include <bits2_5.h>
#include <bits3_0.h>

static std::wstring port, folder;
static std::wstring url(const wchar_t *name) { return L"http://127.0.0.1:" + port + L"/" + name; }
static BG_JOB_STATE wait_for(IBackgroundCopyJob *job, BG_JOB_STATE one, BG_JOB_STATE other, DWORD ms = 15000) {
    BG_JOB_STATE s = BG_JOB_STATE_QUEUED;
    for (DWORD t = 0; t < ms; t += 50) { if (FAILED(job->GetState(&s)) || s == one || s == other) break; Sleep(50); }
    return s;
}
static long long size_of(const std::wstring &path) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d) ? (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow : -1; }
// The server's files: byte i is (i * 7 + i / 256) of 8 bits.
static bool right(const std::wstring &path, DWORD size, DWORD from = 0) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    std::string d(size + 1, 0);
    DWORD n = 0;
    ReadFile(f, &d[0], size + 1, &n, nullptr);
    CloseHandle(f);
    bool good = n == size;
    for (DWORD i = 0; good && i < size; i++) good = (unsigned char)d[i] == (unsigned char)((i + from) * 7 + (i + from) / 256);
    return good;
}
struct Callback : IBackgroundCopyCallback {
    LONG count = 1;
    HANDLE end = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    LONG transferred = 0, errors = 0, changes = 0;
    HRESULT code = 0;
    GUID last = {};
    STDMETHODIMP QueryInterface(REFIID i, void **o) override { if (i == IID_IUnknown || i == __uuidof(IBackgroundCopyCallback)) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
    STDMETHODIMP JobTransferred(IBackgroundCopyJob *j) override { j->GetId(&last); InterlockedIncrement(&transferred); SetEvent(end); return S_OK; }
    STDMETHODIMP JobError(IBackgroundCopyJob *, IBackgroundCopyError *e) override { BG_ERROR_CONTEXT c; e->GetError(&c, &code); InterlockedIncrement(&errors); SetEvent(end); return S_OK; }
    STDMETHODIMP JobModification(IBackgroundCopyJob *, DWORD) override { InterlockedIncrement(&changes); return S_OK; }
};

static int leave(IBackgroundCopyManager *m) {
    GUID id;
    IBackgroundCopyJob *j = nullptr;
    if (!ok(m->CreateJob(L"left behind", BG_JOB_TYPE_DOWNLOAD, &id, &j), "CreateJob")) return done("leave");
    ok(j->AddFile(url(L"slow.bin").c_str(), (folder + L"left.bin").c_str()), "AddFile");
    ok(j->SetPriority(BG_JOB_PRIORITY_FOREGROUND), "SetPriority");
    ok(j->Resume(), "Resume");
    BG_JOB_PROGRESS p = {};
    for (int i = 0; i < 200 && p.BytesTransferred < 100000; i++) { Sleep(50); j->GetProgress(&p); }
    check(p.BytesTransferred >= 100000 && p.BytesTransferred < 600000 && p.BytesTotal == 600000, "a part is there");
    return done("leave");
}
static int find(IBackgroundCopyManager *m) {
    IEnumBackgroundCopyJobs *all = nullptr;
    ok(m->EnumJobs(0, &all), "EnumJobs");
    ULONG n = 0;
    ok(all->GetCount(&n), "GetCount");
    number(n, 1, "one job");
    IBackgroundCopyJob *j = nullptr;
    is(all->Next(1, &j, &n), S_OK, "Next");
    if (!j) return done("find");
    LPWSTR name = nullptr;
    ok(j->GetDisplayName(&name), "GetDisplayName");
    text(name, L"left behind", "the job's name");
    CoTaskMemFree(name);
    number(wait_for(j, BG_JOB_STATE_TRANSFERRED, BG_JOB_STATE_ERROR), BG_JOB_STATE_TRANSFERRED, "it goes on in this process");
    is(j->Complete(), S_OK, "Complete");
    check(right(folder + L"left.bin", 600000), "what both processes transferred");
    all->Release();
    ok(m->EnumJobs(0, &all), "EnumJobs again");
    all->GetCount(&n);
    number(n, 0, "no job is left");
    return done("find");
}

int wmain(int argc, wchar_t **argv) {
    wchar_t t[MAX_PATH];
    if (argc < 2) { printf("bits PORT [leave|find]\n"); return 2; }
    port = argv[1];
    GetTempPathW(MAX_PATH, t);
    folder = t;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IBackgroundCopyManager *m = nullptr;
    // As a program does it that knows BITS as a service.
    if (!ok(CoCreateInstance(__uuidof(BackgroundCopyManager), nullptr, CLSCTX_LOCAL_SERVER, __uuidof(IBackgroundCopyManager), (void **)&m), "CoCreateInstance")) return done("bits");
    if (argc > 2) return !wcscmp(argv[2], L"leave") ? leave(m) : find(m);
    { IBackgroundCopyManager *m5 = nullptr; ok(CoCreateInstance(__uuidof(BackgroundCopyManager3_0), nullptr, CLSCTX_ALL, __uuidof(IBackgroundCopyManager), (void **)&m5), "the class of 3.0"); if (m5) m5->Release(); }

    GUID id = {};
    IBackgroundCopyJob *j = nullptr;
    ok(m->CreateJob(L"one", BG_JOB_TYPE_DOWNLOAD, &id, &j), "CreateJob");
    BG_JOB_STATE state;
    j->GetState(&state);
    number(state, BG_JOB_STATE_SUSPENDED, "a new job's state");
    is(j->Resume(), BG_E_EMPTY, "Resume without files");
    is(j->AddFile(L"ftp://x/y", (folder + L"x").c_str()), E_INVALIDARG, "another protocol");
    is(j->AddFile(url(L"a").c_str(), L"x"), E_INVALIDARG, "a file without its folder");
    std::wstring a = folder + L"a.bin", b = folder + L"b.bin";
    std::wstring ra = url(L"a.bin"), rb = url(L"b.bin");
    BG_FILE_INFO files[2] = { { &ra[0], &a[0] }, { &rb[0], &b[0] } };
    ok(j->AddFileSet(2, files), "AddFileSet");
    ok(j->SetDescription(L"a test"), "SetDescription");
    ok(j->SetNotifyFlags(BG_NOTIFY_JOB_TRANSFERRED | BG_NOTIFY_JOB_ERROR | BG_NOTIFY_JOB_MODIFICATION), "SetNotifyFlags");
    Callback c;
    ok(j->SetNotifyInterface(&c), "SetNotifyInterface");
    IUnknown *back = nullptr;
    ok(j->GetNotifyInterface(&back), "GetNotifyInterface");
    check(back == static_cast<IUnknown *>(&c), "the same callback comes back");
    if (back) back->Release();
    BG_JOB_PROGRESS p = {};
    ok(j->GetProgress(&p), "GetProgress");
    check(p.BytesTotal == BG_SIZE_UNKNOWN && p.FilesTotal == 2 && !p.BytesTransferred, "nothing is known before the transfer");
    ok(j->Resume(), "Resume");
    number(WaitForSingleObject(c.end, 15000), 0, "a notification comes");
    number(c.transferred, 1, "JobTransferred");
    check(c.last == id, "it is of this job");
    j->GetState(&state);
    number(state, BG_JOB_STATE_TRANSFERRED, "the state");
    ok(j->GetProgress(&p), "GetProgress after");
    check(p.BytesTotal == 300000 + 5 && p.BytesTransferred == p.BytesTotal && p.FilesTransferred == 2, "all the bytes");
    number(size_of(a), -1, "the file isn't there before Complete");
    BG_JOB_TIMES times;
    ok(j->GetTimes(&times), "GetTimes");
    check(CompareFileTime(&times.TransferCompletionTime, &times.CreationTime) > 0, "the times");
    IEnumBackgroundCopyFiles *ef = nullptr;
    ok(j->EnumFiles(&ef), "EnumFiles");
    IBackgroundCopyFile *two[3] = {};
    ULONG got = 0;
    is(ef->Next(3, two, &got), S_FALSE, "Next of more than there are");
    number(got, 2, "two files");
    if (got == 2) {
        LPWSTR n = nullptr;
        two[1]->GetLocalName(&n);
        text(n, b.c_str(), "the second one's name");
        CoTaskMemFree(n);
        BG_FILE_PROGRESS fp = {};
        two[0]->GetProgress(&fp);
        check(fp.BytesTotal == 300000 && fp.BytesTransferred == 300000 && fp.Completed, "a file's progress");
        two[0]->Release(); two[1]->Release();
    }
    is(j->Complete(), S_OK, "Complete");
    check(right(a, 300000) && right(b, 5), "both files, byte for byte");
    j->GetState(&state);
    number(state, BG_JOB_STATE_ACKNOWLEDGED, "the state after Complete");
    is(j->Resume(), BG_E_INVALID_STATE, "Resume after Complete");
    IBackgroundCopyJob *gone = nullptr;
    is(m->GetJob(id, &gone), BG_E_NOT_FOUND, "GetJob after Complete");
    check(c.changes > 0, "JobModification came");
    j->Release();

    // Suspended in the middle, and resumed with a range.
    ok(m->CreateJob(L"two", BG_JOB_TYPE_DOWNLOAD, &id, &j), "CreateJob");
    std::wstring s = folder + L"s.bin";
    ok(j->AddFile(url(L"slow.bin").c_str(), s.c_str()), "AddFile");
    ok(j->SetPriority(BG_JOB_PRIORITY_FOREGROUND), "SetPriority");
    ok(j->Resume(), "Resume");
    for (int i = 0; i < 200; i++) { j->GetProgress(&p); if (p.BytesTransferred >= 100000 && p.BytesTransferred != BG_SIZE_UNKNOWN) break; Sleep(50); }
    ok(j->Suspend(), "Suspend");
    Sleep(500);
    j->GetProgress(&p);
    UINT64 then = p.BytesTransferred;
    Sleep(500);
    j->GetProgress(&p);
    check(then == p.BytesTransferred && then >= 100000 && then < 600000, "nothing moves while it is suspended");
    ok(j->Resume(), "Resume");
    number(wait_for(j, BG_JOB_STATE_TRANSFERRED, BG_JOB_STATE_ERROR), BG_JOB_STATE_TRANSFERRED, "it goes on");
    is(j->Complete(), S_OK, "Complete");
    check(right(s, 600000), "the whole file");
    j->Release();

    // Errors.
    ok(m->CreateJob(L"three", BG_JOB_TYPE_DOWNLOAD, &id, &j), "CreateJob");
    ok(j->AddFile(url(L"none.bin").c_str(), (folder + L"none.bin").c_str()), "AddFile");
    Callback e;
    ok(j->SetNotifyInterface(&e), "SetNotifyInterface");
    ok(j->Resume(), "Resume");
    number(WaitForSingleObject(e.end, 15000), 0, "a notification comes");
    check(e.errors == 1 && e.code == (HRESULT)0x80190194, "JobError with the server's 404");
    IBackgroundCopyError *error = nullptr;
    ok(j->GetError(&error), "GetError");
    if (error) {
        BG_ERROR_CONTEXT context;
        HRESULT code;
        error->GetError(&context, &code);
        check(context == BG_ERROR_CONTEXT_REMOTE_FILE && code == (HRESULT)0x80190194, "the error");
        LPWSTR d = nullptr;
        ok(error->GetErrorDescription(0x409, &d), "GetErrorDescription");
        check(d && wcslen(d) > 10, "its text");
        CoTaskMemFree(d);
        IBackgroundCopyFile *f = nullptr;
        ok(error->GetFile(&f), "the error's file");
        if (f) f->Release();
        error->Release();
    }
    // The name is put right, and the job goes on.
    IEnumBackgroundCopyFiles *fs = nullptr;
    j->EnumFiles(&fs);
    IBackgroundCopyFile *f1 = nullptr;
    fs->Next(1, &f1, nullptr);
    IBackgroundCopyFile2 *f2 = nullptr;
    ok(f1->QueryInterface(__uuidof(IBackgroundCopyFile2), (void **)&f2), "IBackgroundCopyFile2");
    if (f2) ok(f2->SetRemoteName(url(L"b.bin").c_str()), "SetRemoteName");
    ok(j->Resume(), "Resume");
    number(wait_for(j, BG_JOB_STATE_TRANSFERRED, BG_JOB_STATE_ERROR), BG_JOB_STATE_TRANSFERRED, "it is right now");
    ok(j->Cancel(), "Cancel");
    number(size_of(folder + L"none.bin"), -1, "no file after Cancel");
    j->GetState(&state);
    number(state, BG_JOB_STATE_CANCELLED, "the state after Cancel");
    j->Release();

    // Ranges, headers, and what later versions have.
    ok(m->CreateJob(L"four", BG_JOB_TYPE_DOWNLOAD, &id, &j), "CreateJob");
    IBackgroundCopyJob3 *j3 = nullptr;
    ok(j->QueryInterface(__uuidof(IBackgroundCopyJob3), (void **)&j3), "IBackgroundCopyJob3");
    if (j3) {
        BG_FILE_RANGE r[2] = { { 100, 50 }, { 250, 10 } };
        std::wstring p1 = folder + L"r.bin";
        ok(j3->AddFileWithRanges(url(L"a.bin").c_str(), p1.c_str(), 2, r), "AddFileWithRanges");
        IBackgroundCopyJobHttpOptions *h = nullptr;
        ok(j->QueryInterface(__uuidof(IBackgroundCopyJobHttpOptions), (void **)&h), "IBackgroundCopyJobHttpOptions");
        if (h) { ok(h->SetCustomHeaders(L"X-Mast: yes\r\n"), "SetCustomHeaders"); LPWSTR v = nullptr; ok(h->GetCustomHeaders(&v), "GetCustomHeaders"); text(v, L"X-Mast: yes\r\n", "the headers"); CoTaskMemFree(v); h->Release(); }
        BG_AUTH_CREDENTIALS cr = {};
        cr.Target = BG_AUTH_TARGET_SERVER;
        cr.Scheme = BG_AUTH_SCHEME_BASIC;
        cr.Credentials.Basic.UserName = const_cast<LPWSTR>(L"mast");
        cr.Credentials.Basic.Password = const_cast<LPWSTR>(L"open");
        ok(j3->AddFile(url(L"locked.bin").c_str(), (folder + L"l.bin").c_str()), "AddFile");
        ok(j3->SetCredentials(&cr), "SetCredentials");
        ok(j3->Resume(), "Resume");
        number(wait_for(j, BG_JOB_STATE_TRANSFERRED, BG_JOB_STATE_ERROR), BG_JOB_STATE_TRANSFERRED, "ranges, a header and a password");
        is(j3->Complete(), S_OK, "Complete");
        number(size_of(p1), 60, "the ranges' size");
        check(right(folder + L"l.bin", 5), "the file behind the password");
        j3->Release();
    }
    j->Release();
    is(m->CreateJob(L"up", BG_JOB_TYPE_UPLOAD, &id, &j), E_NOTIMPL, "uploads");
    LPWSTR d = nullptr;
    ok(m->GetErrorDescription(E_ACCESSDENIED, 0x409, &d), "GetErrorDescription");
    CoTaskMemFree(d);
    m->Release();
    return done("bits");
}
