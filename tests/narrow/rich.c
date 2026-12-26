// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The rich edit controls with their messages, notifications, streams and COM objects, for both kinds of processes. No window is ever
// shown. A program of 32 bits and one of 64 print the same.
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <richedit.h>
#include <richole.h>
#include <tom.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static const GUID doc_iid = { 0x8CC497C0, 0xA1DF, 0x11CE, { 0x80, 0x98, 0x00, 0xAA, 0x00, 0x47, 0xBE, 0x5D } };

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
// Text with its control characters shown.
static void show(const char *label, const WCHAR *t) {
    say("%s: ", label);
    for (; *t; t++) if (*t < 32 || *t > 126) say("<%x>", *t); else say("%c", *t);
    say("\r\n");
}
static void show_bytes(const char *label, const char *t) {
    say("%s: ", label);
    for (; *t; t++) if (*t < 32 || *t > 126) say("<%x>", (unsigned char)*t); else say("%c", *t);
    say("\r\n");
}

static HINSTANCE instance;
static HWND parent, control;
static int told, refuse;
static WCHAR room[4096];
static char bytes[16384];

static int sent(UINT m, WPARAM w, LPARAM l) { return (int)SendMessageW(control, m, w, l); }
#define SEND(m, w, l) sent(m, (WPARAM)(w), (LPARAM)(l))

static LRESULT CALLBACK parent_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && (HWND)l == control && told) SAY("  command %x id %d", HIWORD(w), LOWORD(w));
    if (m == WM_NOTIFY && told) {
        NMHDR *n = (NMHDR *)l;
        switch (n->code) {
        case EN_SELCHANGE: { SELCHANGE *c = (SELCHANGE *)n; SAY("  selection %d %d type %x", (int)c->chrg.cpMin, (int)c->chrg.cpMax, c->seltyp); break; }
        case EN_LINK: { ENLINK *c = (ENLINK *)n; SAY("  link %x at %d %d, point %d", c->msg, (int)c->chrg.cpMin, (int)c->chrg.cpMax, c->lParam != 0); return 1; }
        case EN_PROTECTED: { ENPROTECTED *c = (ENPROTECTED *)n; SAY("  protected %x %d %d", c->msg, (int)c->chrg.cpMin, (int)c->chrg.cpMax); return refuse; }
        case EN_REQUESTRESIZE: { REQRESIZE *c = (REQRESIZE *)n; SAY("  resize %d %d", (int)(c->rc.right - c->rc.left), c->rc.bottom > c->rc.top); break; }
        case EN_MSGFILTER: {
            MSGFILTER *c = (MSGFILTER *)n;
            SAY("  filter %x %x", c->msg, (int)c->wParam);
            if (c->msg == WM_CHAR && c->wParam == 'x') return 1;
            if (c->msg == WM_CHAR && c->wParam == 'y') c->wParam = 'Y';
            break; }
        default: SAY("  notify %x id %d", n->code, (int)n->idFrom);
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void make(const char *name, const WCHAR *cls, const WCHAR *text, DWORD style, int cx, int cy) {
    control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, cx, cy, parent, (HMENU)77, instance, NULL);
    SAY("== %s %s", name, control ? "made" : "NOT made");
}
static void end(void) { DestroyWindow(control); control = NULL; }
static void text_of(const char *label) { room[0] = 0; int n = GetWindowTextW(control, room, 4096); say("%d/%d ", n, GetWindowTextLengthW(control)); show(label, room); }
static void range_of(const char *label) { CHARRANGE r; SEND(EM_EXGETSEL, 0, &r); SAY("%s: %d %d", label, (int)r.cpMin, (int)r.cpMax); }
static void mark(int a, int b) { CHARRANGE r = { a, b }; SEND(EM_EXSETSEL, 0, &r); }

// Streams: a text a few bytes at a time, and into `bytes`.
struct source { const char *at; int left, step, fail; };
static DWORD CALLBACK reads(DWORD_PTR cookie, BYTE *to, LONG n, LONG *did) {
    struct source *s = (struct source *)cookie;
    if (s->fail) return 1234;
    if (n > s->step) n = s->step;
    if (n > s->left) n = s->left;
    memcpy(to, s->at, n);
    s->at += n;
    s->left -= n;
    *did = n;
    return 0;
}
static int written;
static DWORD CALLBACK writes(DWORD_PTR cookie, BYTE *from, LONG n, LONG *did) {
    if (cookie != 5) return 1;
    memcpy(bytes + written, from, n);
    written += n;
    *did = n;
    return 0;
}
static void in(int how, const char *text, int n, int fail) {
    struct source s = { text, n, 7, fail };
    EDITSTREAM e = { (DWORD_PTR)&s, 99, reads };
    int got = SEND(EM_STREAMIN, how, &e);
    SAY("in %x: %d error %d", how, got > 0, (int)e.dwError);
}
static void get(int how) {
    EDITSTREAM e = { 5, 99, writes };
    memset(bytes, 0, sizeof bytes);
    written = 0;
    int n = SEND(EM_STREAMOUT, how, &e);
    SAY("out %x: %d error %d", how, n == written, (int)e.dwError);
}
#define RTF(t) in(SF_RTF, t, sizeof t - 1, 0)

static void format(const char *label, int which) {
    CHARFORMAT2W f;
    memset(&f, 0, sizeof f);
    f.cbSize = sizeof f;
    DWORD mask = SEND(EM_GETCHARFORMAT, which, &f);
    say("%s: mask %x effects %x size %d color %x back %x weight %d ", label, (int)(mask & (CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_SIZE | CFM_COLOR | CFM_FACE)),
        (int)(f.dwEffects & 0x7FFFFFFF), (int)f.yHeight, (int)f.crTextColor, (int)f.crBackColor, f.wWeight);
    show("face", f.szFaceName);
}
static void paragraph(const char *label) {
    PARAFORMAT2 p;
    memset(&p, 0, sizeof p);
    p.cbSize = sizeof p;
    DWORD mask = SEND(EM_GETPARAFORMAT, 0, &p);
    SAY("%s: mask %d align %d start %d offset %d right %d before %d after %d rule %d %d list %d style %x tabs %d %d", label, (mask & PFM_ALIGNMENT) != 0, p.wAlignment,
        (int)p.dxStartIndent, (int)p.dxOffset, (int)p.dxRightIndent, (int)p.dySpaceBefore, (int)p.dySpaceAfter, p.bLineSpacingRule, (int)p.dyLineSpacing,
        p.wNumbering, p.wNumberingStyle, p.cTabCount, p.cTabCount ? (int)p.rgxTabs[0] : 0);
}
static void type(const char *t) { for (; *t; t++) sent(WM_CHAR, *t, 1); }

static void classes(void) {
    make("RICHEDIT", L"RICHEDIT", L"one\r\ntwo", ES_MULTILINE, 300, 100);
    text_of("text");
    mark(5, 8);
    int n = SEND(EM_GETSELTEXT, 0, bytes);
    say("%d ", n);
    show_bytes("selected", bytes);
    CHARFORMATA a;
    memset(&a, 0, sizeof a);
    a.cbSize = sizeof a;
    a.dwMask = CFM_BOLD | CFM_FACE;
    a.dwEffects = CFE_BOLD;
    memcpy(a.szFaceName, "Arial", 6);
    SAY("set %d", SEND(EM_SETCHARFORMAT, SCF_SELECTION, &a));
    format("format", SCF_SELECTION);
    end();
    make("RichEdit20A", L"RichEdit20A", L"caf\x00e9", ES_MULTILINE, 300, 100);
    mark(0, -1);
    n = SEND(EM_GETSELTEXT, 0, bytes);
    say("%d ", n);
    show_bytes("selected", bytes);
    TEXTRANGEA r = { { 2, 4 }, bytes };
    n = SEND(EM_GETTEXTRANGE, 0, &r);
    say("%d ", n);
    show_bytes("range", bytes);
    end();
    make("RICHEDIT50W", L"RICHEDIT50W", L"fifty", ES_MULTILINE, 300, 100);
    text_of("text");
    end();
    make("single line", L"RichEdit20W", L"first\r\nsecond", 0, 300, 20);
    text_of("text");
    SAY("lines %d", SEND(EM_GETLINECOUNT, 0, 0));
    end();
}

static void texts(void) {
    make("RichEdit20W", L"RichEdit20W", L"first line\r\nsecond\nthird", ES_MULTILINE, 300, 100);
    text_of("text");
    GETTEXTLENGTHEX l = { GTL_DEFAULT, 1200 };
    int plain = SEND(EM_GETTEXTLENGTHEX, &l, 0);
    l.flags = GTL_USECRLF | GTL_NUMBYTES;
    SAY("length %d, bytes with CRLF %d", plain, SEND(EM_GETTEXTLENGTHEX, &l, 0));
    GETTEXTEX g = { sizeof room, GT_DEFAULT, 1200, NULL, NULL };
    say("%d ", SEND(EM_GETTEXTEX, &g, room));
    show("get", room);
    SEND(EM_SETSEL, 0, 5);
    say("%d ", SEND(EM_GETSELTEXT, 0, room));
    show("selected", room);
    SAY("lines %d: %d %d %d, of 13: %d, length %d", SEND(EM_GETLINECOUNT, 0, 0), SEND(EM_LINEINDEX, 0, 0), SEND(EM_LINEINDEX, 1, 0), SEND(EM_LINEINDEX, 2, 0),
        SEND(EM_EXLINEFROMCHAR, 0, 13), SEND(EM_LINELENGTH, 13, 0));
    *(WORD *)room = 100;
    int n = SEND(EM_GETLINE, 1, room);
    room[n] = 0;
    say("%d ", n);
    show("line", room);
    SETTEXTEX s = { ST_DEFAULT, 1200 };
    SAY("set %d", SEND(EM_SETTEXTEX, &s, L"alpha beta gamma beta"));
    text_of("text");
    s.flags = ST_SELECTION | ST_KEEPUNDO;
    s.codepage = CP_UTF8;
    mark(0, 5);
    SAY("set %d", SEND(EM_SETTEXTEX, &s, "\xCE\xB1"));
    text_of("text");
    g.codepage = 1252;
    BOOL used = 0;
    g.lpUsedDefChar = &used;
    say("%d ", SEND(EM_GETTEXTEX, &g, bytes));
    show_bytes("get", bytes);
    SAY("replaced %d", used);
    s.codepage = CP_ACP;
    s.flags = ST_DEFAULT;
    SAY("rtf %d", SEND(EM_SETTEXTEX, &s, "{\\rtf1 so {\\b bold} it is\\par}"));
    text_of("text");
    FINDTEXTEXW f = { { 0, -1 }, L"BOLD", { 7, 7 } };
    SAY("find %d", SEND(EM_FINDTEXTEXW, FR_DOWN, &f));
    SAY("found %d %d", (int)f.chrgText.cpMin, (int)f.chrgText.cpMax);
    SAY("case %d", SEND(EM_FINDTEXTEXW, FR_DOWN | FR_MATCHCASE, &f));
    f.chrg.cpMin = 13, f.chrg.cpMax = 0;
    SAY("back %d", SEND(EM_FINDTEXTEXW, 0, &f));
    f.lpstrText = L"bol";
    SAY("word %d", SEND(EM_FINDTEXTEXW, FR_WHOLEWORD, &f));
    SAY("words %d %d", SEND(EM_FINDWORDBREAK, WB_LEFT, 5), SEND(EM_FINDWORDBREAK, WB_RIGHT, 4));
    SetWindowTextW(control, L"{\\rtf1 from {\\i text}}");
    text_of("text");
    end();
}

static void typing(void) {
    make("typing", L"RichEdit20W", L"", ES_MULTILINE | ES_WANTRETURN, 300, 100);
    SEND(EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_KEYEVENTS | ENM_PROTECTED);
    SAY("mask %x", SEND(EM_GETEVENTMASK, 0, 0));
    told = 1;
    type("axy");
    told = 0;
    text_of("text");
    type("\rb");
    text_of("text");
    SAY("undo %d name %d", SEND(EM_CANUNDO, 0, 0), SEND(EM_GETUNDONAME, 0, 0));
    int first = SEND(EM_UNDO, 0, 0);
    text_of("undone");
    SAY("%d redo %d", first, SEND(EM_CANREDO, 0, 0));
    SEND(EM_REDO, 0, 0);
    text_of("redone");
    type("\b\b");
    text_of("back");
    SEND(EM_EXLIMITTEXT, 0, 4);
    told = 1;
    SEND(EM_SETEVENTMASK, 0, 0);
    type("123");
    told = 0;
    text_of("limited");
    SEND(EM_SETEVENTMASK, 0, ENM_PROTECTED);
    CHARFORMAT2W f;
    memset(&f, 0, sizeof f);
    f.cbSize = sizeof f;
    f.dwMask = f.dwEffects = CFM_PROTECTED;
    mark(0, 1);
    SEND(EM_SETCHARFORMAT, SCF_SELECTION, &f);
    told = refuse = 1;
    type("q");
    refuse = 0;
    type("q");
    told = 0;
    text_of("protected");
    SEND(EM_SETREADONLY, 1, 0);
    type("z");
    text_of("read only");
    SEND(EM_SETREADONLY, 0, 0);
    SetWindowTextW(control, L"one two three");
    SEND(WM_KEYDOWN, VK_RIGHT, 0);
    range_of("right");
    SEND(WM_KEYDOWN, VK_END, 0);
    range_of("end");
    SEND(WM_KEYDOWN, VK_LEFT, 0);
    SEND(WM_KEYDOWN, VK_DELETE, 0);
    text_of("deleted");
    SEND(WM_KEYDOWN, VK_HOME, 0);
    range_of("home");
    POINTL p;
    SEND(EM_POSFROMCHAR, &p, 5);
    SAY("char %d", SEND(EM_CHARFROMPOS, 0, &p) == 5);
    SEND(WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(p.x + 1, p.y + 2));
    SEND(WM_LBUTTONUP, 0, MAKELPARAM(p.x + 1, p.y + 2));
    range_of("double click");
    end();
}

static void formats(void) {
    make("formats", L"RichEdit20W", L"red and blue\r\nsecond", ES_MULTILINE, 300, 100);
    CHARFORMAT2W f;
    memset(&f, 0, sizeof f);
    f.cbSize = sizeof f;
    f.dwMask = CFM_COLOR | CFM_BOLD | CFM_SIZE | CFM_FACE | CFM_BACKCOLOR;
    f.dwEffects = CFE_BOLD;
    f.crTextColor = RGB(255, 0, 0);
    f.crBackColor = RGB(255, 255, 0);
    f.yHeight = 400;
    memcpy(f.szFaceName, L"Arial", 12);
    mark(0, 3);
    SAY("set %d", SEND(EM_SETCHARFORMAT, SCF_SELECTION, &f));
    format("red", SCF_SELECTION);
    mark(0, 6);
    format("both", SCF_SELECTION);
    mark(5, 5);
    memset(&f, 0, sizeof f);
    f.cbSize = sizeof(CHARFORMATW);
    f.dwMask = f.dwEffects = CFM_ITALIC;
    SAY("word %d", SEND(EM_SETCHARFORMAT, SCF_SELECTION | SCF_WORD, &f));
    mark(4, 7);
    CHARFORMAT2W g;
    memset(&g, 0, sizeof g);
    g.cbSize = sizeof g;
    SEND(EM_GETCHARFORMAT, SCF_SELECTION, &g);
    SAY("italic %d", (g.dwEffects & CFE_ITALIC) != 0);
    f.cbSize = 3;
    SAY("wrong size %d", SEND(EM_SETCHARFORMAT, SCF_SELECTION, &f));
    PARAFORMAT2 p;
    memset(&p, 0, sizeof p);
    p.cbSize = sizeof p;
    p.dwMask = PFM_ALIGNMENT | PFM_STARTINDENT | PFM_SPACEAFTER | PFM_NUMBERING | PFM_NUMBERINGSTYLE | PFM_TABSTOPS;
    p.wAlignment = PFA_CENTER;
    p.dxStartIndent = 360;
    p.dySpaceAfter = 120;
    p.wNumbering = 2;
    p.wNumberingStyle = PFNS_PERIOD;
    p.cTabCount = 1;
    p.rgxTabs[0] = 1000;
    SAY("set %d", SEND(EM_SETPARAFORMAT, 0, &p));
    paragraph("first");
    mark(15, 15);
    paragraph("second");
    mark(0, -1);
    paragraph("both");
    SAY("undo %d", SEND(EM_UNDO, 0, 0));
    mark(0, 0);
    paragraph("undone");
    int n = 0, d = 0;
    SAY("zoom %d", SEND(EM_SETZOOM, 3, 2));
    SEND(EM_GETZOOM, &n, &d);
    SAY("zoom %d/%d, too much %d", n, d, SEND(EM_SETZOOM, 100, 1));
    SAY("back %x %x", SEND(EM_SETBKGNDCOLOR, 0, 0x123456), SEND(EM_SETBKGNDCOLOR, 1, 0));
    SAY("options %x", SEND(EM_SETOPTIONS, ECOOP_OR, ECO_READONLY | ECO_NOHIDESEL));
    SAY("style %x", (int)GetWindowLongW(control, GWL_STYLE) & 0x900);
    SAY("mode %x, not now %d", SEND(EM_GETTEXTMODE, 0, 0), SEND(EM_SETTEXTMODE, TM_PLAINTEXT, 0) != 0);
    end();
}

static void rtf(void) {
    make("rtf", L"RichEdit20W", L"", ES_MULTILINE, 300, 100);
    RTF("{\\rtf1\\ansi\\ansicpg1252\\deff0{\\fonttbl{\\f0\\fswiss\\fprq2\\fcharset0 Arial;}{\\f1\\fnil\\fcharset2 Symbol;}{\\f2\\froman\\fcharset204{\\*\\falt x}Times New Roman;}}"
        "{\\colortbl ;\\red255\\green0\\blue0;\\red0\\green0\\blue255;}{\\stylesheet{\\s0 Normal;}{\\s1 heading;}}{\\info{\\title Nothing}}{\\*\\generator Some 1.0;}"
        "\\viewkind4\\uc1\\pard\\qc\\b\\fs32 Title\\b0\\par\n"
        "\\pard\\li720\\fi-360\\ri100\\sb60\\sa120\\sl360\\slmult1\\tx1440\\tx2880\\fs20\\cf1 Red \\cf2\\ul blue\\ulnone\\cf0  \\highlight1 back\\highlight0  caf\\'e9 \\u960? \\{x\\} \\ldblquote q\\rdblquote\\line next\\par\n"
        "\\pard{\\pntext\\f1\\'B7\\tab}{\\*\\pn\\pnlvlblt\\pnf1\\pnindent0{\\pntxtb\\'B7}}\\fi-200\\li200 dot\\par\n"
        "\\pard\\f2 \\'cc\\'e8\\'f0\\f0\\par\n"
        "\\trowd\\cellx2000\\cellx4000\\pard\\intbl a\\cell b\\cell\\row\n"
        "\\pard{\\pict\\wmetafile8 0102}{\\field{\\*\\fldinst HYPERLINK \"x\"}{\\fldrslt link}}{\\*\\unknown {\\b gone}} {\\strike s}\\super 2\\nosupersub{\\v hid}\\par}");
    text_of("text");
    mark(0, 5);
    format("title", SCF_SELECTION);
    paragraph("title");
    mark(6, 9);
    format("red", SCF_SELECTION);
    paragraph("second");
    mark(10, 14);
    format("blue", SCF_SELECTION);
    FINDTEXTW t = { { 0, -1 }, L"dot" };
    int i = SEND(EM_FINDTEXTW, FR_DOWN, &t);
    mark(i, i);
    paragraph("list");
    get(SF_RTF);
    const char *p = bytes;
    while (*p && *p != '\n') p++;
    show_bytes("head", bytes);
    // What it wrote reads as the same.
    HWND first = control;
    static WCHAR before[1024];
    GetWindowTextW(first, before, 1024);
    static char copy[16384];
    memcpy(copy, bytes, written);
    int size = written;
    make("again", L"RICHEDIT50W", L"", ES_MULTILINE, 300, 100);
    in(SF_RTF, copy, size, 0);
    GetWindowTextW(control, room, 4096);
    SAY("same text %d", lstrcmpW(room, before) == 0);
    get(SF_RTF);
    BOOL same = written == size;
    for (i = 0; same && i < size; i++) same = bytes[i] == copy[i];
    SAY("same rtf %d", same);
    end();
    control = first;
    mark(0, 5);
    get(SF_RTF | SFF_SELECTION);
    show_bytes("part", bytes);
    get(SF_TEXT | SFF_SELECTION);
    show_bytes("part", bytes);
    in(SF_RTF, "no rtf at all", 13, 0);
    in(SF_TEXT, "x", 1, 1);
    in(SF_TEXT, "plain\r\ntext\x80", 12, 0);
    text_of("text");
    in(SF_TEXT | SF_UNICODE, (const char *)L"wide", 8, 0);
    text_of("text");
    in(SF_TEXT | SF_USECODEPAGE | CP_UTF8 << 16, "\xE2\x82\xAC", 3, 0);
    text_of("text");
    mark(0, 0);
    in(SF_RTF | SFF_SELECTION, "{\\rtf1\\b in\\b0}", 15, 0);
    text_of("text");
    get(SF_TEXT | SF_UNICODE);
    SAY("bytes %d", written);
    // Damaged ones do no harm.
    RTF("{\\rtf1 a{{{\\b b}\\u-10179?\\u-8704?");
    text_of("open");
    RTF("{\\rtf1 }}}}} \\");
    text_of("closed");
    RTF("{\\rtf1\\fs99999999\\li-99999999\\bin99999999 abc}");
    text_of("numbers");
    RTF("{\\rtf1 x\\up99999\\dn-7\\u99999 ?\\'zz\\'4}");
    SAY("alive %d", GetWindowTextLengthW(control) > 0);
    end();
}

static void views(void) {
    make("views", L"RichEdit20W", L"", ES_MULTILINE | WS_VSCROLL | ES_AUTOVSCROLL, 200, 100);
    SAY("bar %d", (GetWindowLongW(control, GWL_STYLE) & WS_VSCROLL) != 0);
    for (int i = 0; i < 40; i++) { SEND(EM_SETSEL, -2, -1); mark(0x7FFFFFFF, 0x7FFFFFFF); SEND(EM_REPLACESEL, 0, L"line of text\r"); }
    SAY("lines %d bar %d", SEND(EM_GETLINECOUNT, 0, 0), (GetWindowLongW(control, GWL_STYLE) & WS_VSCROLL) != 0);
    POINT p = { 0, 0 };
    SEND(EM_SETSCROLLPOS, 0, &p);
    SAY("first %d", SEND(EM_GETFIRSTVISIBLELINE, 0, 0));
    SEND(EM_LINESCROLL, 0, 10);
    SAY("first %d", SEND(EM_GETFIRSTVISIBLELINE, 0, 0));
    SEND(WM_VSCROLL, SB_TOP, 0);
    SAY("first %d", SEND(EM_GETFIRSTVISIBLELINE, 0, 0));
    SEND(WM_MOUSEWHEEL, MAKEWPARAM(0, -240), 0);
    SAY("first %d", SEND(EM_GETFIRSTVISIBLELINE, 0, 0));
    SEND(WM_VSCROLL, SB_BOTTOM, 0);
    SEND(EM_GETSCROLLPOS, 0, &p);
    SCROLLINFO s = { sizeof s, SIF_ALL };
    GetScrollInfo(control, SB_VERT, &s);
    SAY("bottom %d %d", p.y > 0, s.nPos == p.y && s.nPos + (int)s.nPage >= s.nMax);
    SEND(EM_SETSEL, 0, 0);
    SEND(EM_SCROLLCARET, 0, 0);
    SAY("first %d", SEND(EM_GETFIRSTVISIBLELINE, 0, 0));
    SetWindowTextW(control, L"a long line of many words that has to go on in more than one line of the control because it is narrow");
    int wrapped = SEND(EM_GETLINECOUNT, 0, 0);
    SEND(EM_SETTARGETDEVICE, 0, 1);
    int flat = SEND(EM_GETLINECOUNT, 0, 0);
    SEND(EM_SETTARGETDEVICE, 0, 0);
    SAY("wrapped %d %d flat %d again %d bar %d", wrapped, SEND(EM_GETLINECOUNT, 0, 0), flat, SEND(EM_GETLINECOUNT, 0, 0) == wrapped, (GetWindowLongW(control, GWL_STYLE) & WS_VSCROLL) != 0);
    SEND(EM_SETEVENTMASK, 0, ENM_LINK | ENM_REQUESTRESIZE);
    SEND(EM_AUTOURLDETECT, 1, 0);
    told = 1;
    SetWindowTextW(control, L"see http://example.com/a, or\rwww.example.com");
    POINTL at;
    SEND(EM_POSFROMCHAR, &at, 8);
    SEND(WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x + 2, at.y + 3));
    SEND(WM_LBUTTONUP, 0, MAKELPARAM(at.x + 2, at.y + 3));
    told = 0;
    RECT r = { 0, 0, 3000, 1440 };
    HDC dc = CreateCompatibleDC(NULL);
    FORMATRANGE f = { dc, dc, r, r, { 0, -1 } };
    SAY("print all %d", SEND(EM_FORMATRANGE, 0, &f) >= 40);
    f.rc.bottom = 100;
    f.chrg.cpMin = 0;
    SAY("print one %d", SEND(EM_FORMATRANGE, 0, &f) < 40);
    SEND(EM_FORMATRANGE, 0, 0);
    DeleteDC(dc);
    end();
}

static void clipboard(void) {
    make("clipboard", L"RichEdit20W", L"{\\rtf1 some {\\b bold} text}", ES_MULTILINE, 300, 100);
    mark(5, 9);
    SEND(WM_COPY, 0, 0);
    UINT format = RegisterClipboardFormatA(CF_RTF);
    SAY("formats %d %d", IsClipboardFormatAvailable(format), IsClipboardFormatAvailable(CF_UNICODETEXT));
    SAY("can %d %d %d", SEND(EM_CANPASTE, 0, 0), SEND(EM_CANPASTE, format, 0), SEND(EM_CANPASTE, CF_BITMAP, 0));
    mark(0, 0);
    SEND(WM_PASTE, 0, 0);
    text_of("pasted");
    mark(0, 4);
    CHARFORMAT2W f;
    memset(&f, 0, sizeof f);
    f.cbSize = sizeof f;
    SEND(EM_GETCHARFORMAT, SCF_SELECTION, &f);
    SAY("bold %d", (f.dwEffects & CFE_BOLD) != 0);
    SEND(EM_PASTESPECIAL, CF_UNICODETEXT, 0);
    text_of("as text");
    mark(4, 9);
    SEND(WM_CUT, 0, 0);
    text_of("cut");
    SEND(WM_UNDO, 0, 0);
    text_of("undone");
    end();
}

static void objects(void) {
    make("objects", L"RICHEDIT50W", L"one two\rthree", ES_MULTILINE, 300, 100);
    IRichEditOle *ole = NULL;
    SAY("get %d", SEND(EM_GETOLEINTERFACE, 0, &ole));
    ITextDocument *doc = NULL;
    int found = ole->lpVtbl->QueryInterface(ole, &doc_iid, (void **)&doc);
    SAY("document %x, objects %d", found, (int)ole->lpVtbl->GetObjectCount(ole));
    ITextRange *r = NULL;
    SAY("range %x", (int)ITextDocument_Range(doc, 4, 7, &r));
    BSTR b = NULL;
    ITextRange_GetText(r, &b);
    show("range", b);
    SysFreeString(b);
    long n = 0;
    ITextRange_MoveEnd(r, tomWord, 1, &n);
    long a = 0, z = 0;
    ITextRange_GetStart(r, &a);
    ITextRange_GetEnd(r, &z);
    SAY("moved %d: %d %d", (int)n, (int)a, (int)z);
    b = SysAllocString(L"2 ");
    SAY("put %x", (int)ITextRange_SetText(r, b));
    SysFreeString(b);
    text_of("text");
    b = SysAllocString(L"three");
    ITextRange_SetRange(r, 0, 0);
    found = ITextRange_FindText(r, b, 100, 0, &n);
    SAY("find %x %d", found, (int)n);
    SysFreeString(b);
    ITextRange_Select(r);
    ITextSelection *s = NULL;
    ITextDocument_GetSelection(doc, &s);
    ITextSelection_GetText(s, &b);
    show("selection", b);
    SysFreeString(b);
    ITextSelection_HomeKey(s, tomStory, tomFalse, &n);
    b = SysAllocString(L"typed ");
    SAY("type %x", (int)ITextSelection_TypeText(s, b));
    SysFreeString(b);
    text_of("text");
    // The range went on with its text.
    ITextRange_GetStart(r, &a);
    SAY("range at %d", (int)a);
    ITextFont *font = (ITextFont *)1;
    int got = ITextRange_GetFont(r, &font);
    SAY("font %x %d", got, font == NULL);
    float tab = 0;
    ITextDocument_GetDefaultTabStop(doc, &tab);
    ITextDocument_SetDefaultTabStop(doc, 18.0f);
    SAY("tab %d", (int)tab);
    ITextDocument_GetDefaultTabStop(doc, &tab);
    SAY("tab %d", (int)tab);
    ITextDocument_Undo(doc, 1, &n);
    text_of("undone");
    // An object without a picture, and its place.
    IOleClientSite *site = NULL;
    SAY("site %x", (int)ole->lpVtbl->GetClientSite(ole, &site));
    REOBJECT o;
    memset(&o, 0, sizeof o);
    o.cbStruct = sizeof o;
    o.cp = 3;
    o.polesite = site;
    o.sizel.cx = o.sizel.cy = 1000;
    o.dvaspect = DVASPECT_CONTENT;
    o.dwUser = 42;
    got = ole->lpVtbl->InsertObject(ole, &o);
    SAY("insert %x, now %d", got, (int)ole->lpVtbl->GetObjectCount(ole));
    SEND(EM_SETSEL, 0, 0);
    SEND(EM_REPLACESEL, 0, L"ab");
    memset(&o, 0, sizeof o);
    o.cbStruct = sizeof o;
    got = ole->lpVtbl->GetObject(ole, 0, &o, REO_GETOBJ_POLESITE);
    SAY("object %x at %d, %d %d, %d, %d", got, (int)o.cp, (int)o.sizel.cx, (int)o.dvaspect, (int)o.dwUser, o.polesite == site);
    if (o.polesite) IOleClientSite_Release(o.polesite);
    mark(5, 6);
    SAY("type %x", SEND(EM_SELECTIONTYPE, 0, 0));
    SEND(WM_CLEAR, 0, 0);
    SAY("objects %d", (int)ole->lpVtbl->GetObjectCount(ole));
    SAY("site %d", (int)IOleClientSite_Release(site));
    end();
    // The control is gone, and its objects say so.
    SAY("after %d %d", ITextRange_GetStart(r, &a) < 0, ITextDocument_GetSaved(doc, &n) < 0);
    ITextSelection_Release(s);
    ITextRange_Release(r);
    ITextDocument_Release(doc);
    SAY("left %d", (int)ole->lpVtbl->Release(ole));
}

// The formatting rectangle by how much its sides move and by coordinates, and in a window that gets smaller.
static void rectangles(void) {
    HWND h = CreateWindowExW(0, L"RichEdit20W", L"", WS_POPUP | ES_MULTILINE, 0, 0, 300, 200, NULL, NULL, instance, NULL);
    RECT r, c, moved = { 5, 6, -7, -8 }, inside = { 10, 10, 290, 190 };
    SendMessageW(h, EM_SETRECT, 0, (LPARAM)&inside);
    SendMessageW(h, EM_GETRECT, 0, (LPARAM)&r);
    SAY("rectangle %d %d %d %d", (int)r.left, (int)r.top, (int)r.right, (int)r.bottom);
    SendMessageW(h, EM_SETRECT, 1, (LPARAM)&moved);
    SendMessageW(h, EM_GETRECT, 0, (LPARAM)&r);
    SAY("moved %d %d %d %d", (int)r.left, (int)r.top, (int)r.right, (int)r.bottom);
    // As NVIDIA's installer does it: coordinates, and 1.
    SendMessageW(h, EM_SETRECT, 1, (LPARAM)&inside);
    SetWindowPos(h, NULL, 0, 0, 250, 150, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(h, EM_GETRECT, 0, (LPARAM)&r);
    GetClientRect(h, &c);
    SAY("smaller %d %d %d %d", (int)r.left, (int)r.top, (int)(c.right - r.right), (int)(c.bottom - r.bottom));
    DestroyWindow(h);
}

void __attribute__((force_align_arg_pointer)) start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    instance = GetModuleHandleW(NULL);
    SAY("before %d", CreateWindowExW(0, L"RichEdit20W", L"", WS_POPUP, 0, 0, 9, 9, NULL, NULL, instance, NULL) != NULL);
    SAY("libraries %d %d", LoadLibraryA("riched32.dll") != NULL, LoadLibraryA("Msftedit.dll") != NULL);
    WNDCLASSW c = { 0, parent_proc, 0, 0, instance, NULL, NULL, NULL, NULL, L"RichParent" };
    RegisterClassW(&c);
    parent = CreateWindowExW(0, L"RichParent", L"", WS_POPUP, 0, 0, 400, 300, NULL, NULL, instance, NULL);
    // The numbers of the structures and messages that the control goes by.
    SAY("numbers %x %x %x %x %x %x %x", EM_FINDTEXTEXW, EM_GETSCROLLPOS, EM_SETZOOM, EM_SETTEXTEX, EM_AUTOURLDETECT, EM_SETTYPOGRAPHYOPTIONS, EM_SETFONTSIZE);
    classes();
    texts();
    typing();
    formats();
    rtf();
    views();
    clipboard();
    objects();
    rectangles();
    ExitProcess(0);
}
