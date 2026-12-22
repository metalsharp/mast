// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/rich.c: a rich edit control's picture: RTF with fonts, colours, alignment, lists, a table and links, then scrolled by the
// wheel and the keys, and in another zoom. It looks at pixels where each should show, and keeps the pictures as rich-N.bmp beside itself.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <richedit.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

enum { WIDE = 460, HIGH = 420 };
static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)

static wchar_t dir[MAX_PATH];
static HWND control;
static DWORD *bits;
static HDC paper;

static void snap(int number) {
    memset(bits, 255, 4 * WIDE * HIGH);
    PrintWindow(control, paper, PW_CLIENTONLY);
    GdiFlush();
    wchar_t path[MAX_PATH + 20];
    swprintf(path, MAX_PATH + 20, L"%lsrich-%d.bmp", dir, number);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    BITMAPFILEHEADER h = { 0x4D42, 54 + 4 * WIDE * HIGH, 0, 0, 54 };
    BITMAPINFOHEADER b = { sizeof b, WIDE, -HIGH, 1, 32 };
    DWORD did;
    WriteFile(f, &h, 14, &did, NULL);
    WriteFile(f, &b, 40, &did, NULL);
    WriteFile(f, bits, 4 * WIDE * HIGH, &did, NULL);
    CloseHandle(f);
}
// What a rectangle of the picture has: how many pixels near a colour, and from where to where across.
struct found { int count, left, right; };
static struct found look(int l, int t, int r, int b, COLORREF c) {
    struct found f = { 0, WIDE, -1 };
    for (int y = t < 0 ? 0 : t; y < b && y < HIGH; y++) for (int x = l < 0 ? 0 : l; x < r && x < WIDE; x++) {
        DWORD p = bits[y * WIDE + x];
        int dr = abs((int)(p >> 16 & 255) - GetRValue(c)), dg = abs((int)(p >> 8 & 255) - GetGValue(c)), db = abs((int)(p & 255) - GetBValue(c));
        if (dr > 60 || dg > 60 || db > 60) continue;
        f.count++;
        if (x < f.left) f.left = x;
        if (x > f.right) f.right = x;
    }
    return f;
}
static int place(const wchar_t *text) {
    FINDTEXTW f = { { 0, -1 }, text };
    return (int)SendMessageW(control, EM_FINDTEXTW, FR_DOWN | FR_MATCHCASE, (LPARAM)&f);
}
static POINT at(int i) { POINTL p; SendMessageW(control, EM_POSFROMCHAR, (WPARAM)&p, i); return (POINT){ p.x, p.y }; }

static DWORD CALLBACK reads(DWORD_PTR cookie, BYTE *to, LONG n, LONG *did) {
    const char **s = (const char **)cookie;
    LONG left = (LONG)strlen(*s);
    if (n > left) n = left;
    memcpy(to, *s, n);
    *s += n;
    *did = n;
    return 0;
}

static const char sample[] =
    "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\fswiss Arial;}{\\f1\\froman Times New Roman;}{\\f2\\fnil\\fcharset2 Symbol;}}{\\colortbl ;\\red255\\green0\\blue0;\\red0\\green0\\blue255;\\red255\\green255\\blue0;}"
    "\\pard\\qc\\b\\fs36 Licence\\b0\\fs20\\par"
    "\\pard\\sa120 Plain, {\\b bold}, {\\i italic}, {\\ul underlined}, {\\strike struck}, {\\cf1 red}, {\\cf2 blue}, {\\highlight3 marked}, {\\f1\\fs28 larger Times}, x{\\super 2} and H{\\sub 2}O in a line that goes on in the next one.\\par"
    "\\pard\\qr to the right\\par"
    "\\pard{\\pntext\\f2\\'B7\\tab}{\\*\\pn\\pnlvlblt\\pnf2\\pnindent0{\\pntxtb\\'B7}}\\fi-240\\li480 First point, which is long enough to go on in a second line, below its text and not below the dot\\par"
    "{\\pntext\\f2\\'B7\\tab}Second point\\par"
    "\\pard{\\pntext 1.\\tab}{\\*\\pn\\pnlvlbody\\pnf0\\pnindent0\\pnstart1\\pndec{\\pntxta.}}\\fi-240\\li480 one\\par{\\pntext 2.\\tab}two\\par"
    "\\trowd\\cellx1800\\cellx3600\\cellx5400\\pard\\intbl Name\\cell Size\\cell Date\\cell\\row"
    "\\trowd\\cellx1800\\cellx3600\\cellx5400\\pard\\intbl a.txt\\cell 12\\cell May\\cell\\row"
    "\\pard\\sb200 See http://www.example.com/licence for more.\\par";

int wmain(void) {
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    wcsrchr(dir, L'\\')[1] = 0;
    CHECK(LoadLibraryW(L"riched20.dll") != NULL, "riched20.dll");
    HWND parent = CreateWindowExW(0, L"#32770", L"Rich text", WS_POPUP | WS_CAPTION, 40, 40, WIDE + 20, HIGH + 40, NULL, NULL, NULL, NULL);
    control = CreateWindowExW(0, RICHEDIT_CLASSW, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 0, 0, WIDE, HIGH, parent, NULL, NULL, NULL);
    CHECK(control != NULL, "the control");
    ShowWindow(parent, SW_SHOWNOACTIVATE);
    BITMAPINFO bi = { { sizeof bi.bmiHeader, WIDE, -HIGH, 1, 32 } };
    paper = CreateCompatibleDC(NULL);
    SelectObject(paper, CreateDIBSection(paper, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0));
    SendMessageW(control, EM_AUTOURLDETECT, TRUE, 0);
    const char *from = sample;
    EDITSTREAM e = { (DWORD_PTR)&from, 0, reads };
    SendMessageW(control, EM_STREAMIN, SF_RTF, (LPARAM)&e);
    CHECK(e.dwError == 0, "the stream: %lu", e.dwError);
    SendMessageW(control, EM_SETSEL, (WPARAM)-1, 0);
    snap(1);

    struct found f = look(0, 0, WIDE, at(place(L"larger")).y, 0);
    CHECK(f.count > 100 && abs(f.left + f.right - WIDE) < 12, "the title is in the middle: %d to %d", f.left, f.right);
    POINT p = at(place(L"red")), q = at(place(L", blue"));
    f = look(p.x, p.y, q.x, p.y + 16, RGB(255, 0, 0));
    CHECK(f.count > 10, "red: %d", f.count);
    p = at(place(L"blue")), q = at(place(L", marked"));
    f = look(p.x, p.y, q.x, p.y + 16, RGB(0, 0, 255));
    CHECK(f.count > 10, "blue: %d", f.count);
    p = at(place(L"marked")), q = at(place(L", larger"));
    f = look(p.x, p.y, q.x, p.y + 12, RGB(255, 255, 0));
    CHECK(f.count > 100, "marked: %d", f.count);
    p = at(place(L"to the right"));
    f = look(0, p.y, WIDE, p.y + 14, 0);
    CHECK(f.right > WIDE - 12 && f.left > WIDE / 2, "at the right: %d to %d", f.left, f.right);
    p = at(place(L"First")), q = at(place(L"Second"));
    f = look(0, p.y, p.x - 1, p.y + 14, 0);
    CHECK(f.count > 4 && f.left >= 16, "a dot before the first point: %d from %d", f.count, f.left);
    f = look(0, p.y + 16, WIDE, q.y, 0);
    CHECK(abs(f.left - p.x) < 4, "its second line below the text: %d, not %d", f.left, (int)p.x);
    CHECK(at(place(L"Size")).x == at(place(L"12")).x && at(place(L"Date")).x == at(place(L"May")).x, "columns");
    CHECK(at(place(L"Size")).x - at(place(L"Name")).x >= 115, "as wide as the table says: %d", (int)(at(place(L"Size")).x - at(place(L"Name")).x));
    int i = place(L"2 and H");
    CHECK(at(i).y < at(place(L"2O")).y, "above and below the line");
    CHARFORMAT2W c = { .cbSize = sizeof c };
    i = place(L"http");
    SendMessageW(control, EM_SETSEL, i, i + 5);
    SendMessageW(control, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&c);
    CHECK(c.dwEffects & CFE_LINK, "a link");

    // Larger, so that it scrolls.
    CHECK(SendMessageW(control, EM_SETZOOM, 2, 1), "zoom");
    CHECK(GetWindowLongW(control, GWL_STYLE) & WS_VSCROLL, "a bar");
    SendMessageW(control, EM_SETSEL, 0, 7);
    SendMessageW(control, EM_HIDESELECTION, 0, 0);
    SetFocus(control);
    snap(2);
    POINT o, n;
    SendMessageW(control, EM_GETSCROLLPOS, 0, (LPARAM)&o);
    SendMessageW(control, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    SendMessageW(control, EM_GETSCROLLPOS, 0, (LPARAM)&n);
    CHECK(n.y > o.y, "the wheel: %d to %d", (int)o.y, (int)n.y);
    SendMessageW(control, WM_KEYDOWN, VK_NEXT, 0);
    SendMessageW(control, EM_GETSCROLLPOS, 0, (LPARAM)&o);
    CHECK(o.y > n.y, "Page Down: %d to %d", (int)n.y, (int)o.y);
    SendMessageW(control, WM_VSCROLL, SB_BOTTOM, 0);
    snap(3);
    f = look(0, HIGH - 60, WIDE - 30, HIGH, RGB(0, 102, 204));
    CHECK(f.count > 20, "the link at the end: %d", f.count);
    DestroyWindow(parent);
    printf("rich: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
