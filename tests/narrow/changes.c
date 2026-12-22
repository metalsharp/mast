// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// ReadDirectoryChangesW, each way that a request can end, and the change notifications. What it prints is the same for 32-bit
// and 64-bit programs, see changes.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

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
#define ALL (FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE)
static DWORD buffer[4096], other[4096];
static WCHAR top[MAX_PATH];

static const WCHAR *in(const WCHAR *name) {
    static WCHAR path[2][MAX_PATH];
    static int which;
    which ^= 1;
    lstrcpyW(path[which], top);
    lstrcatW(path[which], L"\\");
    lstrcatW(path[which], name);
    return path[which];
}
static void put(const WCHAR *name, const char *text) {
    DWORD did;
    HANDLE f = CreateFileW(in(name), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(f, text, lstrlenA(text), &did, NULL);
    CloseHandle(f);
}
static HANDLE folder(DWORD flags) {
    return CreateFileW(top, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | flags, NULL);
}
// Whether the bytes have this change; whether each entry is in order is checked too.
static int has(const DWORD *at, DWORD size, DWORD action, const WCHAR *name) {
    int found = 0;
    DWORD i = 0;
    if (!size) return 0;
    for (;;) {
        const FILE_NOTIFY_INFORMATION *f = (const void *)((const char *)at + i);
        if (i & 3 || i + 12 + f->FileNameLength > size) { say("  an entry at %u of %u\r\n", i, size); return 0; }
        if (f->Action == action && f->FileNameLength == 2 * (DWORD)lstrlenW(name) && CompareStringOrdinal(f->FileName, f->FileNameLength / 2, name, -1, FALSE) == CSTR_EQUAL) found = 1;
        if (!f->NextEntryOffset) return found;
        i += f->NextEntryOffset;
    }
}
// Asks until the change was told or five seconds are over. Changes may come in one answer or in more.
static int hears(HANDLE d, HANDLE event, BOOL subtree, DWORD action, const WCHAR *name, OVERLAPPED *o, BOOL *asked) {
    DWORD end = GetTickCount() + 5000, n;
    for (;;) {
        if (!*asked) {
            memset(o, 0, sizeof *o);
            o->hEvent = event;
            if (!ReadDirectoryChangesW(d, buffer, sizeof buffer, subtree, ALL, NULL, o, NULL)) { say("  refused %u\r\n", GetLastError()); return 0; }
            *asked = TRUE;
        }
        int left = (int)(end - GetTickCount());
        if (left <= 0 || WaitForSingleObject(event, left)) return 0;
        *asked = FALSE;
        if (!GetOverlappedResult(d, o, &n, FALSE)) { say("  failed %u\r\n", GetLastError()); return 0; }
        if (has(buffer, n, action, name)) return 1;
    }
}
static DWORD routine_error = 99, routine_size;
static OVERLAPPED *routine_of;
static void CALLBACK routine(DWORD error, DWORD size, OVERLAPPED *o) { routine_error = error; routine_size = size; routine_of = o; }
static DWORD WINAPI later(void *given) { Sleep(300); put(given, "later"); return 0; }

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    OVERLAPPED o, p;
    BOOL asked = FALSE;
    DWORD n = 0;
    GetTempPathW(MAX_PATH, top);
    lstrcatW(top, L"mast-changes");
    CreateDirectoryW(top, NULL);
    put(L"old.txt", "old");
    HANDLE event = CreateEventW(NULL, TRUE, FALSE, NULL), d = folder(FILE_FLAG_OVERLAPPED);

    // With an event: pending at first, and then each kind of change.
    memset(&o, 0, sizeof o);
    o.hEvent = event;
    BOOL ok = ReadDirectoryChangesW(d, buffer, sizeof buffer, TRUE, ALL, NULL, &o, NULL);
    asked = TRUE;
    BOOL done = GetOverlappedResult(d, &o, &n, FALSE);
    say("asked %d, done %d %u, event %u\r\n", ok, done, GetLastError(), WaitForSingleObject(event, 0));
    put(L"new.txt", "one");
    say("added %d\r\n", hears(d, event, TRUE, FILE_ACTION_ADDED, L"new.txt", &o, &asked));
    Sleep(200);
    put(L"old.txt", "other text");
    say("modified %d\r\n", hears(d, event, TRUE, FILE_ACTION_MODIFIED, L"old.txt", &o, &asked));
    // Both names of a rename come one after the other, in one answer.
    MoveFileW(in(L"new.txt"), in(L"newer.txt"));
    int old = hears(d, event, TRUE, FILE_ACTION_RENAMED_OLD_NAME, L"new.txt", &o, &asked);
    GetOverlappedResult(d, &o, &n, FALSE);
    say("renamed %d %d\r\n", old, old && has(buffer, n, FILE_ACTION_RENAMED_NEW_NAME, L"newer.txt"));
    DeleteFileW(in(L"newer.txt"));
    say("removed %d\r\n", hears(d, event, TRUE, FILE_ACTION_REMOVED, L"newer.txt", &o, &asked));
    CreateDirectoryW(in(L"sub"), NULL);
    say("folder %d\r\n", hears(d, event, TRUE, FILE_ACTION_ADDED, L"sub", &o, &asked));
    put(L"sub\\deep \x00E4\x4E2D.txt", "deep");
    say("deep %d\r\n", hears(d, event, TRUE, FILE_ACTION_ADDED, L"sub\\deep \x00E4\x4E2D.txt", &o, &asked));
    // What happens between two requests is kept.
    if (asked) { CancelIo(d); asked = FALSE; }
    put(L"between.txt", "b");
    Sleep(700);
    say("between %d\r\n", hears(d, event, TRUE, FILE_ACTION_ADDED, L"between.txt", &o, &asked));

    // Cancelled, and closed with a request.
    if (!asked) { Sleep(700); do { memset(&o, 0, sizeof o); o.hEvent = event; ReadDirectoryChangesW(d, buffer, sizeof buffer, TRUE, ALL, NULL, &o, NULL); } while (WaitForSingleObject(event, 700) == 0); }
    ok = CancelIoEx(d, &o);
    done = GetOverlappedResult(d, &o, &n, TRUE);
    say("cancelled %d: %d %u\r\n", ok, done, GetLastError());
    ok = CancelIoEx(d, &o);
    say("again %d %u\r\n", ok, GetLastError());
    CloseHandle(d);

    // Without folders in it, and with a routine, whose OVERLAPPED may have anything as its event.
    d = folder(FILE_FLAG_OVERLAPPED);
    memset(&p, 0, sizeof p);
    p.hEvent = (HANDLE)(ULONG_PTR)0x1234567;
    ok = ReadDirectoryChangesW(d, other, sizeof other, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, NULL, &p, routine);
    put(L"sub\\unheard.txt", "x");
    DWORD early = SleepEx(600, TRUE);
    put(L"heard.txt", "x");
    DWORD wake = SleepEx(5000, TRUE);
    say("routine %d: %u %u, %u %d %d, %d %d\r\n", ok, early, wake == WAIT_IO_COMPLETION, routine_error, routine_of == &p, p.hEvent == (HANDLE)(ULONG_PTR)0x1234567,
        has(other, routine_size, FILE_ACTION_ADDED, L"heard.txt"), has(other, routine_size, FILE_ACTION_ADDED, L"sub\\unheard.txt"));
    CloseHandle(d);

    // A completion port.
    d = folder(FILE_FLAG_OVERLAPPED);
    HANDLE port = CreateIoCompletionPort(d, NULL, 77, 0);
    ULONG_PTR key = 0;
    OVERLAPPED *q = NULL;
    memset(&p, 0, sizeof p);
    ok = ReadDirectoryChangesW(d, other, sizeof other, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, NULL, &p, NULL);
    BOOL none = GetQueuedCompletionStatus(port, &n, &key, &q, 50);
    DeleteFileW(in(L"heard.txt"));
    done = GetQueuedCompletionStatus(port, &n, &key, &q, 5000);
    say("port %d: %d %d, %u %d %d\r\n", ok, none, done, (DWORD)key, q == &p, has(other, n, FILE_ACTION_REMOVED, L"heard.txt"));
    memset(&p, 0, sizeof p);
    ReadDirectoryChangesW(d, other, sizeof other, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, NULL, &p, NULL);
    CloseHandle(d);
    q = NULL;
    done = GetQueuedCompletionStatus(port, &n, &key, &q, 5000);
    say("closed: %d, %u %d\r\n", done, n, q == &p);

    // Without an OVERLAPPED the call waits; a buffer that is too small gets no bytes.
    d = folder(0);
    HANDLE t = CreateThread(NULL, 0, later, (void *)L"waited.txt", 0, NULL);
    ok = ReadDirectoryChangesW(d, other, sizeof other, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, &n, NULL, NULL);
    say("waited %d %d\r\n", ok, has(other, n, FILE_ACTION_ADDED, L"waited.txt"));
    WaitForSingleObject(t, 5000);
    t = CreateThread(NULL, 0, later, (void *)L"too long for it.txt", 0, NULL);
    n = 5;
    ok = ReadDirectoryChangesW(d, other, 16, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, &n, NULL, NULL);
    say("small %d %u\r\n", ok, n);
    WaitForSingleObject(t, 5000);
    SetLastError(0);
    ok = ReadDirectoryChangesW(d, (char *)other + 2, 64, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, &n, NULL, NULL);
    say("odd %d %u", ok, GetLastError());
    ok = ReadDirectoryChangesW(d, other, 64, FALSE, 0, &n, NULL, NULL);
    say(", no filter %d %u\r\n", ok, GetLastError());
    CloseHandle(d);

    // The notifications.
    HANDLE c = FindFirstChangeNotificationW(top, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    DWORD before = WaitForSingleObject(c, 300);
    put(L"noticed.txt", "x");
    DWORD after = WaitForSingleObject(c, 5000);
    ok = FindNextChangeNotification(c);
    DWORD next = WaitForSingleObject(c, 700);
    DeleteFileW(in(L"noticed.txt"));
    DWORD last = WaitForSingleObject(c, 5000);
    say("notified %u %u, %d %u %u, closed %d\r\n", before, after, ok, next, last, FindCloseChangeNotification(c));
    c = FindFirstChangeNotificationW(in(L"nowhere"), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    say("nowhere %d %u\r\n", c == INVALID_HANDLE_VALUE, GetLastError());

    static const WCHAR *const names[] = { L"old.txt", L"between.txt", L"waited.txt", L"too long for it.txt", L"sub\\unheard.txt", L"sub\\deep \x00E4\x4E2D.txt" };
    for (int i = 0; i < 6; i++) DeleteFileW(in(names[i]));
    RemoveDirectoryW(in(L"sub"));
    say("clean %d\r\n", RemoveDirectoryW(top));
    ExitProcess(0);
}
