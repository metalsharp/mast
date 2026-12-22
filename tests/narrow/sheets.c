// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Property sheets, task dialogs and the Find and Replace dialogs with what they tell the program, for both kinds of processes. Each comes up and is answered at once.
#define _WIN32_WINNT 0x0A00
#define _WIN32_IE 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <prsht.h>
#include <commdlg.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
#define SAY(...) say(__VA_ARGS__), say("\r\n")

static HINSTANCE instance;
static HWND parent;
static const WCHAR *safe(const WCHAR *t) { return !t ? L"(none)" : t; }

// Property sheets: pages of a template in memory, with what they hear, and the sheet's own function. The first page asks at
// once for the button OK.
static DWORD blank[8] = {WS_CHILD | DS_CONTROL, 0, 0, 0x00640000, 0x00000032};
static int pages_heard;
static UINT CALLBACK page_told(HWND h, UINT what, PROPSHEETPAGEW *p) { (void)h; SAY("  page told %d, data %d", what, (int)p->lParam); return 1; }
static INT_PTR CALLBACK page(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        PROPSHEETPAGEW *p = (PROPSHEETPAGEW *)l;
        SAY("  page begins: data %d title %ls", (int)p->lParam, safe(p->pszTitle));
        PostMessageW(GetParent(h), PSM_PRESSBUTTON, PSBTN_OK, 0);
        return TRUE;
    }
    if (m == WM_NOTIFY) {
        PSHNOTIFY *n = (PSHNOTIFY *)l;
        if ((int)n->hdr.code <= PSN_FIRST && (int)n->hdr.code > PSN_FIRST - 20) { SAY("  page hears %d, %d", (int)n->hdr.code, (int)n->lParam); pages_heard++; }
        SetWindowLongPtrW(h, DWLP_MSGRESULT, 0);
        return TRUE;
    }
    (void)w;
    return FALSE;
}
static int CALLBACK sheet_told(HWND h, UINT what, LPARAM l) {
    SAY("  sheet told %d, window %d, more %d", what, h != NULL, l != 0);
    return 0;
}
static void sheet(void) {
    SAY("== property sheet");
    PROPSHEETPAGEW p = {sizeof p, PSP_DLGINDIRECT | PSP_USETITLE | PSP_USECALLBACK, instance};
    p.pResource = (LPCDLGTEMPLATEW)blank; p.pszTitle = L"A page"; p.pfnDlgProc = page; p.lParam = 65; p.pfnCallback = page_told;
    HPROPSHEETPAGE one = CreatePropertySheetPageW(&p);
    SAY("page %d", one != NULL);
    PROPSHEETHEADERW s = {sizeof s, PSH_USECALLBACK | PSH_NOAPPLYNOW, parent, instance};
    s.pszCaption = L"Sheet"; s.nPages = 1; s.phpage = &one; s.pfnCallback = sheet_told;
    SAY("ended %d, heard %d", (int)PropertySheetW(&s), pages_heard > 0);
    // Two pages as structures one after the other, for a wizard that begins at the second one.
    PROPSHEETPAGEW two[2] = {p, p};
    two[1].pszTitle = L"Second"; two[1].lParam = 66;
    s.dwFlags = PSH_PROPSHEETPAGE | PSH_USEPSTARTPAGE | PSH_NOAPPLYNOW; s.nPages = 2; s.ppsp = two; s.pStartPage = L"Second";
    SAY("ended %d", (int)PropertySheetW(&s));
}


static HRESULT CALLBACK told(HWND h, UINT what, WPARAM w, LPARAM l, LONG_PTR data) {
    if (what == TDN_TIMER) return S_OK;
    SAY("  task told %d: %d, data %d", what, what == TDN_HYPERLINK_CLICKED ? lstrlenW((WCHAR *)l) : (int)w, (int)data);
    if (what == TDN_CREATED) {
        SendMessageW(h, TDM_SET_PROGRESS_BAR_POS, 40, 0);
        SendMessageW(h, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)L"Other content");
        SendMessageW(h, TDM_CLICK_RADIO_BUTTON, 302, 0);
        SendMessageW(h, TDM_CLICK_VERIFICATION, TRUE, 0);
        // The link as the control tells the dialog.
        NMLINK link = {{NULL, 0, NM_CLICK}};
        lstrcpyW(link.item.szUrl, L"x address");
        for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) { WCHAR cls[32]; GetClassNameW(c, cls, 32); if (!lstrcmpiW(cls, L"SysLink")) link.hdr.hwndFrom = c; }
        SAY("  link %d", link.hdr.hwndFrom != NULL);
        SendMessageW(h, WM_NOTIFY, 0, (LPARAM)&link);
        PostMessageW(h, TDM_CLICK_BUTTON, 202, 0);
    }
    return S_OK;
}
static void task(void) {
    SAY("== task dialog");
    // Only the DLL's version 6 has it for Windows; Mast's has it always.
    HRESULT (WINAPI *indirect)(const TASKDIALOGCONFIG *, int *, int *, BOOL *) = (void *)GetProcAddress(GetModuleHandleW(L"comctl32.dll"), "TaskDialogIndirect");
    TASKDIALOG_BUTTON buttons[2] = {{201, L"First"}, {202, L"Second"}}, radios[2] = {{301, L"This"}, {302, L"That"}};
    TASKDIALOGCONFIG c = {sizeof c, parent, instance, TDF_SHOW_PROGRESS_BAR | TDF_ENABLE_HYPERLINKS, TDCBF_CANCEL_BUTTON, L"Task"};
    c.pszMainInstruction = L"Main"; c.pszContent = L"See <a href=\"x\">this</a>"; c.cButtons = 2; c.pButtons = buttons; c.nDefaultButton = 201;
    c.cRadioButtons = 2; c.pRadioButtons = radios; c.nDefaultRadioButton = 301; c.pszVerificationText = L"Verify";
    c.pfCallback = told; c.lpCallbackData = 77;
    int button = 0, radio = 0;
    BOOL verified = FALSE;
    SAY("result %x", indirect ? (int)indirect(&c, &button, &radio, &verified) : -1);
    SAY("button %d, radio %d, verified %d", button, radio, verified);
}

// The Find and Replace dialogs keep the program's structure and tell the owner by a registered message.
static UINT find;
static LRESULT CALLBACK owner(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == find) {
        FINDREPLACEW *f = (FINDREPLACEW *)l;
        SAY("  owner told %x: %ls, %ls, data %d", (int)f->Flags, f->lpstrFindWhat, safe(f->lpstrReplaceWith), (int)f->lCustData);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void finding(void) {
    SAY("== find");
    WNDCLASSW c = {0};
    c.lpfnWndProc = owner; c.hInstance = instance; c.lpszClassName = L"Owner";
    RegisterClassW(&c);
    HWND h = CreateWindowExW(0, L"Owner", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, instance, NULL);
    find = RegisterWindowMessageW(FINDMSGSTRINGW);
    WCHAR what[40] = L"what", with[40] = L"with";
    FINDREPLACEW f = {sizeof f, h, instance, FR_DOWN | FR_MATCHCASE, what, with, 40, 40, 88};
    HWND d = FindTextW(&f);
    SAY("dialog %d, error %x", d != NULL, (int)CommDlgExtendedError());
    SetDlgItemTextW(d, 0x480, L"else");
    SendMessageW(d, WM_COMMAND, IDOK, 0);
    SendMessageW(d, WM_COMMAND, IDCANCEL, 0);
    f.Flags = FR_WHOLEWORD;
    d = ReplaceTextW(&f);
    SAY("dialog %d, %x", d != NULL, (int)CommDlgExtendedError());
    SetDlgItemTextW(d, 0x481, L"other");
    SendMessageW(d, WM_COMMAND, 0x401, 0);
    SendMessageW(d, WM_COMMAND, IDCANCEL, 0);
    DestroyWindow(h);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    instance = GetModuleHandleW(NULL);
    INITCOMMONCONTROLSEX all = {sizeof all, 0xFFFF};
    InitCommonControlsEx(&all);
    sheet();
    task();
    finding();
    ExitProcess(0);
}
