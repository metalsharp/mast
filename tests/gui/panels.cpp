// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The file dialogs with kinds of files, controls and functions of the program's, and copies that tell how far they are.
// tests/gui/run.sh answers the panels.
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <stdio.h>
#include <string>

static int checks, failures;
#define CHECK(x, ...) do { checks++; if (!(x)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (error %lu)\n", GetLastError()); } } while (0)

struct Events : IFileDialogEvents, IFileDialogControlEvents {
    LONG count = 1;
    std::string log;
    int refusals = 0;
    HRESULT close = S_OK;
    void add(const char *f, ...) { char t[100]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); log += t; log += ' '; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **to) override {
        if (IsEqualIID(i, __uuidof(IUnknown)) || IsEqualIID(i, __uuidof(IFileDialogEvents))) *to = static_cast<IFileDialogEvents *>(this);
        else if (IsEqualIID(i, __uuidof(IFileDialogControlEvents))) *to = static_cast<IFileDialogControlEvents *>(this);
        else { *to = NULL; return E_NOINTERFACE; }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override { return --count; }
    HRESULT STDMETHODCALLTYPE OnFileOk(IFileDialog *d) override {
        LPWSTR name = NULL;
        IShellItem *item = NULL;
        CHECK(d->GetFileName(&name) == S_OK && name && *name, "the name in OnFileOk");
        CHECK(d->GetResult(&item) == S_OK && item, "the result in OnFileOk");
        if (item) item->Release();
        add("ok:%ls", name ? name : L"");
        CoTaskMemFree(name);
        if (close != S_OK) { d->Close(close); return S_FALSE; }
        return refusals-- > 0 ? S_FALSE : S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnFolderChanging(IFileDialog *, IShellItem *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnFolderChange(IFileDialog *) override { add("folder"); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnSelectionChange(IFileDialog *) override { add("selection"); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnShareViolation(IFileDialog *, IShellItem *, FDE_SHAREVIOLATION_RESPONSE *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnTypeChange(IFileDialog *d) override { UINT i = 0; d->GetFileTypeIndex(&i); add("type%u", i); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnOverwrite(IFileDialog *, IShellItem *, FDE_OVERWRITE_RESPONSE *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnItemSelected(IFileDialogCustomize *, DWORD id, DWORD item) override { add("item%lu=%lu", id, item); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnButtonClicked(IFileDialogCustomize *c, DWORD id) override { add("button%lu", id); c->SetEditBoxText(3, L"by the button"); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnCheckButtonToggled(IFileDialogCustomize *, DWORD id, BOOL on) override { add("check%lu=%d", id, on); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnControlActivating(IFileDialogCustomize *, DWORD) override { return S_OK; }
};

static void dialogs() {
    CoInitialize(NULL);
    const COMDLG_FILTERSPEC kinds[] = { { L"Texts (*.txt;*.log)", L"*.txt;*.log" }, { L"Pictures", L"*.png" }, { L"Everything", L"*.*" } };
    Events events;
    DWORD cookie = 0;
    IFileSaveDialog *d = NULL;
    CHECK(CoCreateInstance(CLSID_FileSaveDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)) == S_OK && d, "the save dialog");
    if (!d) return;
    d->SetFileTypes(3, kinds);
    d->SetFileName(L"picture");
    d->SetOkButtonLabel(L"&Export");
    d->SetFileNameLabel(L"Call it");
    CHECK(d->Advise(&events, &cookie) == S_OK && cookie && events.count == 2, "Advise");
    IFileDialogCustomize *c = NULL;
    CHECK(d->QueryInterface(IID_PPV_ARGS(&c)) == S_OK && c, "IFileDialogCustomize");
    c->AddCheckButton(1, L"Keep the &layers", FALSE);
    c->AddComboBox(2);
    c->AddControlItem(2, 10, L"Small");
    c->AddControlItem(2, 11, L"Large");
    c->SetSelectedControlItem(2, 10);
    c->AddEditBox(3, L"a comment");
    c->AddRadioButtonList(4);
    c->AddControlItem(4, 20, L"Now");
    c->AddControlItem(4, 21, L"Later");
    c->SetSelectedControlItem(4, 20);
    c->AddPushButton(5, L"More...");
    c->AddText(6, L"Hidden");
    c->SetControlState(6, CDCS_ENABLED);
    // The first answer presses the button, the second chooses another kind and sets the controls but is refused, the third goes through.
    events.refusals = 1;
    CHECK(d->Show(NULL) == S_OK, "Show");
    CHECK(events.log == "folder type1 button5 check1=1 item2=11 item4=21 type2 selection ok:first.png selection ok:second.png ", "what the program heard: %s", events.log.c_str());
    BOOL on = FALSE;
    DWORD item = 0, later = 0;
    LPWSTR text = NULL;
    UINT index = 0;
    CHECK(c->GetCheckButtonState(1, &on) == S_OK && on, "the check box");
    CHECK(c->GetSelectedControlItem(2, &item) == S_OK && item == 11 && c->GetSelectedControlItem(4, &later) == S_OK && later == 21, "the items, %lu %lu", item, later);
    CHECK(c->GetEditBoxText(3, &text) == S_OK && !wcscmp(text, L"typed"), "the edit box, %ls", text);
    CoTaskMemFree(text);
    CHECK(d->GetFileTypeIndex(&index) == S_OK && index == 2, "the kind chosen, %u", index);
    IShellItem *folder = NULL;
    CHECK(d->GetFolder(&folder) == S_OK && folder, "the folder");
    if (folder) { folder->Release(); }
    // Closed by the program, with an answer of its own.
    events.close = 0x80041234;
    events.log.clear();
    CHECK(d->Show(NULL) == (HRESULT)0x80041234, "Close");
    CHECK(d->Unadvise(cookie) == S_OK && events.count == 1, "Unadvise, %ld", events.count);
    c->Release();
    CHECK(d->Release() == 0, "the last Release");

    // The older ones tell which filter was chosen.
    WCHAR name[MAX_PATH] = L"old";
    OPENFILENAMEW o = { sizeof o };
    o.lpstrFilter = L"Texts\0*.txt\0Pictures\0*.png\0Everything\0*.*\0";
    o.nFilterIndex = 1;
    o.lpstrFile = name;
    o.nMaxFile = MAX_PATH;
    o.lpstrDefExt = L"txt";
    CHECK(GetSaveFileNameW(&o) && o.nFilterIndex == 3, "GetSaveFileName, %lu", o.nFilterIndex);
    CoUninitialize();
}

static int called, last_reason, ends_at = -1, answer_then;
static LONGLONG last_done;
static DWORD CALLBACK progress(LARGE_INTEGER size, LARGE_INTEGER done, LARGE_INTEGER stream, LARGE_INTEGER stream_done, DWORD number, DWORD reason, HANDLE from, HANDLE to, LPVOID data) {
    CHECK(size.QuadPart == 5000000 && stream.QuadPart == 5000000 && done.QuadPart == stream_done.QuadPart && number == 1 && data == (LPVOID)77, "the sizes");
    CHECK(called ? reason == CALLBACK_CHUNK_FINISHED && done.QuadPart > last_done : reason == CALLBACK_STREAM_SWITCH && done.QuadPart == 0, "part %d", called);
    CHECK(GetFileSize(from, NULL) == 5000000 && GetFileSize(to, NULL) == done.QuadPart, "the files' handles");
    last_done = done.QuadPart;
    last_reason = (int)reason;
    return called++ == ends_at ? (DWORD)answer_then : PROGRESS_CONTINUE;
}
static int starts, finishes, streams;
static COPYFILE2_MESSAGE_ACTION CALLBACK progress2(const COPYFILE2_MESSAGE *m, PVOID data) {
    CHECK(data == (PVOID)78, "the context");
    if (m->Type == COPYFILE2_CALLBACK_CHUNK_STARTED) { CHECK(m->Info.ChunkStarted.uliChunkNumber.QuadPart == (ULONGLONG)starts && m->Info.ChunkStarted.uliTotalFileSize.QuadPart == 5000000, "a chunk starts"); starts++; }
    if (m->Type == COPYFILE2_CALLBACK_CHUNK_FINISHED) { finishes++; last_done = (LONGLONG)m->Info.ChunkFinished.uliTotalBytesTransferred.QuadPart; CHECK(GetFileSize(m->Info.ChunkFinished.hDestinationFile, NULL) == last_done, "a chunk ends"); }
    if (m->Type == COPYFILE2_CALLBACK_STREAM_STARTED || m->Type == COPYFILE2_CALLBACK_STREAM_FINISHED) { streams++; CHECK(m->Info.StreamStarted.uliStreamSize.QuadPart == 5000000, "a stream"); }
    return COPYFILE2_PROGRESS_CONTINUE;
}
static DWORD size_of(const char *name) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExA(name, GetFileExInfoStandard, &d) ? d.nFileSizeLow : INVALID_FILE_SIZE; }
static void reset(int end, int answer) { called = 0; last_done = 0; ends_at = end; answer_then = answer; }
static void copies() {
    char folder[MAX_PATH];
    GetTempPathA(MAX_PATH, folder);
    std::string from = std::string(folder) + "from.bin", to = std::string(folder) + "to.bin";
    HANDLE h = CreateFileA(from.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    std::string bytes(5000000, 0);
    for (size_t i = 0; i < bytes.size(); i++) bytes[i] = (char)(i * 7 + i / 251);
    DWORD n = 0;
    WriteFile(h, bytes.data(), (DWORD)bytes.size(), &n, NULL);
    CloseHandle(h);
    DeleteFileA(to.c_str());
    reset(-1, 0);
    CHECK(CopyFileExA(from.c_str(), to.c_str(), progress, (LPVOID)77, NULL, 0) && called > 2 && last_done == 5000000, "CopyFileEx, %d calls", called);
    h = CreateFileA(to.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    std::string back(bytes.size(), 0);
    CHECK(ReadFile(h, &back[0], (DWORD)back.size(), &n, NULL) && n == bytes.size() && back == bytes, "the copy's bytes");
    CloseHandle(h);
    reset(1, PROGRESS_CANCEL);
    CHECK(!CopyFileExA(from.c_str(), to.c_str(), progress, (LPVOID)77, NULL, 0) && GetLastError() == ERROR_REQUEST_ABORTED && called == 2 && size_of(to.c_str()) == INVALID_FILE_SIZE, "cancelled, %d", called);
    reset(1, PROGRESS_STOP);
    CHECK(!CopyFileExA(from.c_str(), to.c_str(), progress, (LPVOID)77, NULL, 0) && GetLastError() == ERROR_REQUEST_ABORTED && size_of(to.c_str()) == last_done, "stopped, %lu", size_of(to.c_str()));
    reset(0, PROGRESS_QUIET);
    CHECK(CopyFileExA(from.c_str(), to.c_str(), progress, (LPVOID)77, NULL, 0) && called == 1 && size_of(to.c_str()) == 5000000, "quiet");
    SetLastError(0);
    CHECK(!CopyFileExA(from.c_str(), to.c_str(), progress, (LPVOID)77, NULL, COPY_FILE_FAIL_IF_EXISTS) && GetLastError() == ERROR_FILE_EXISTS, "one that is there");
    // CopyFile2 isn't in every import library.
    typedef HRESULT (WINAPI *Copy2)(PCWSTR, PCWSTR, COPYFILE2_EXTENDED_PARAMETERS *);
    Copy2 copy2 = (Copy2)(void *)GetProcAddress(GetModuleHandleA("kernel32"), "CopyFile2");
    COPYFILE2_EXTENDED_PARAMETERS p = { sizeof p, 0, NULL, progress2, (PVOID)78 };
    std::wstring a(from.begin(), from.end()), b(to.begin(), to.end());
    CHECK(copy2 && copy2(a.c_str(), b.c_str(), &p) == S_OK && starts == finishes && starts > 1 && streams == 2 && last_done == 5000000, "CopyFile2, %d %d %d", starts, finishes, streams);
    CHECK(MoveFileWithProgressA(from.c_str(), to.c_str(), progress, NULL, MOVEFILE_REPLACE_EXISTING) && size_of(from.c_str()) == INVALID_FILE_SIZE && size_of(to.c_str()) == 5000000, "MoveFileWithProgress");
    DeleteFileA(to.c_str());
}
int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    copies();
    dialogs();
    printf("panels: %d checks, %d failed\n", checks, failures);
    return failures;
}
