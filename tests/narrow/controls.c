// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Every control of comctl32 with its messages and its notifications, for both kinds of processes. No window is ever shown: what the
// controls paint, they paint into a bitmap. A program of 32 bits and one of 64 print the same.
#define _WIN32_WINNT 0x0A00
#define _WIN32_IE 0x0A00
#include <windows.h>
#include <commctrl.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

// Microsoft's number: mingw-w64 has DTN_FORMATW's here.
#undef MCN_GETDAYSTATE
#define MCN_GETDAYSTATE ((UINT)-747)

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
static HWND parent, control;
static HDC paper;
static int quiet, veto;
static WCHAR room[128];
static const WCHAR *safe(const WCHAR *t) { return !t ? L"(none)" : t == LPSTR_TEXTCALLBACKW ? L"(callback)" : t; }

static int sent(UINT m, WPARAM w, LPARAM l) { return (int)SendMessageW(control, m, w, l); }
#define SEND(m, w, l) sent(m, (WPARAM)(w), (LPARAM)(l))
#define LSEND(m, w, l) SendMessageW(control, m, (WPARAM)(w), (LPARAM)(l))
#define RECT_OF(r) (int)(r).left, (int)(r).top, (int)(r).right, (int)(r).bottom

static void make(const WCHAR *cls, const WCHAR *text, DWORD style, int cx, int cy) {
    control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, cx, cy, parent, (HMENU)77, instance, NULL);
    SAY("== %ls %s", cls, control ? "made" : "NOT made");
}
static void end(void) { DestroyWindow(control); control = NULL; }
static void press(int x, int y) {
    PostMessageW(control, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    SendMessageW(control, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    MSG m;
    while (PeekMessageW(&m, control, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) DispatchMessageW(&m);
}
static void paint(void) { SendMessageW(control, WM_PRINTCLIENT, (WPARAM)paper, PRF_CLIENT); }
static BOOL is(const WCHAR *cls, const WCHAR *what) { return lstrcmpiW(cls, what) == 0; }

static int drawn;
static LRESULT notify(NMHDR *n) {
    WCHAR cls[64] = L"";
    GetClassNameW(n->hwndFrom, cls, 64);
    if (n->code == NM_CUSTOMDRAW) {
        NMCUSTOMDRAW *d = (NMCUSTOMDRAW *)n;
        drawn++;
        if (d->dwDrawStage == CDDS_PREPAINT) { SAY("  draw %ls dc %d", cls, d->hdc != NULL); return CDRF_NOTIFYITEMDRAW; }
        if (d->dwDrawStage != CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
        if (is(cls, WC_LISTVIEWW)) {
            NMLVCUSTOMDRAW *v = (NMLVCUSTOMDRAW *)n;
            SAY("  draw item %d data %d state %x sub %d colors %x %x", (int)d->dwItemSpec, (int)d->lItemlParam, d->uItemState, v->iSubItem, (int)v->clrText, (int)v->clrTextBk);
            v->clrText = 0xFF;
            return CDRF_NEWFONT;
        }
        if (is(cls, WC_TREEVIEWW)) {
            NMTVCUSTOMDRAW *v = (NMTVCUSTOMDRAW *)n;
            SAY("  draw item %d data %d state %x level %d colors %x %x", d->dwItemSpec != 0, (int)d->lItemlParam, d->uItemState, v->iLevel, (int)v->clrText, (int)v->clrTextBk);
            return CDRF_NEWFONT;
        }
        if (is(cls, TOOLBARCLASSNAMEW)) {
            NMTBCUSTOMDRAW *v = (NMTBCUSTOMDRAW *)n;
            SAY("  draw item %d data %d state %x color %x text %d %d %d %d", (int)d->dwItemSpec, (int)d->lItemlParam, d->uItemState, (int)v->clrText, RECT_OF(v->rcText));
            return CDRF_DODEFAULT;
        }
        SAY("  draw item %d data %d state %x at %d %d %d %d", (int)d->dwItemSpec, (int)d->lItemlParam, d->uItemState, RECT_OF(d->rc));
        return CDRF_DODEFAULT;
    }
    if (quiet) return 0;
    int code = (int)n->code;
    if (is(cls, WC_LISTVIEWW)) switch (code) {
    case LVN_ITEMCHANGING: case LVN_ITEMCHANGED: case LVN_INSERTITEM: case LVN_DELETEITEM: case LVN_DELETEALLITEMS: case LVN_COLUMNCLICK: case LVN_BEGINDRAG: {
        NMLISTVIEW *v = (NMLISTVIEW *)n;
        SAY("  list %d: item %d sub %d new %x old %x changed %x at %d %d data %d", code, v->iItem, v->iSubItem, v->uNewState, v->uOldState, v->uChanged, (int)v->ptAction.x, (int)v->ptAction.y, (int)v->lParam);
        return code == LVN_ITEMCHANGING ? veto : 0;
    }
    case LVN_GETDISPINFOW: {
        NMLVDISPINFOW *v = (NMLVDISPINFOW *)n;
        SAY("  list asks: item %d sub %d mask %x data %d room %d", v->item.iItem, v->item.iSubItem, v->item.mask, (int)v->item.lParam, v->item.cchTextMax);
        if (v->item.mask & LVIF_TEXT) {
            // Its own text, or the program's: both ways are used.
            if (v->item.iItem & 1) wsprintfW(v->item.pszText, L"given %d.%d", v->item.iItem, v->item.iSubItem);
            else { wsprintfW(room, L"kept %d.%d", v->item.iItem, v->item.iSubItem); v->item.pszText = room; }
        }
        if (v->item.mask & LVIF_IMAGE) v->item.iImage = 3;
        return 0;
    }
    case LVN_GETDISPINFOA: {
        NMLVDISPINFOA *v = (NMLVDISPINFOA *)n;
        SAY("  list asks in ANSI: item %d mask %x", v->item.iItem, v->item.mask);
        if (v->item.mask & LVIF_TEXT) lstrcpyA(v->item.pszText, "narrow");
        return 0;
    }
    case LVN_BEGINLABELEDITW: case LVN_ENDLABELEDITW: {
        NMLVDISPINFOW *v = (NMLVDISPINFOW *)n;
        SAY("  list edits %d: item %d text %ls data %d", code, v->item.iItem, safe(v->item.pszText), (int)v->item.lParam);
        return code == LVN_ENDLABELEDITW;
    }
    case LVN_ODFINDITEMW: {
        NMLVFINDITEMW *v = (NMLVFINDITEMW *)n;
        SAY("  list finds from %d: flags %x text %ls", v->iStart, v->lvfi.flags, safe(v->lvfi.psz));
        return 4;
    }
    case LVN_ODCACHEHINT: { NMLVCACHEHINT *v = (NMLVCACHEHINT *)n; SAY("  list hints %d to %d", v->iFrom, v->iTo); return 0; }
    case LVN_ODSTATECHANGED: { NMLVODSTATECHANGE *v = (NMLVODSTATECHANGE *)n; SAY("  list states %d to %d, %x %x", v->iFrom, v->iTo, v->uNewState, v->uOldState); return 0; }
    case LVN_KEYDOWN: { NMLVKEYDOWN *v = (NMLVKEYDOWN *)n; SAY("  list key %x flags %x", v->wVKey, v->flags); return 0; }
    case NM_CLICK: case NM_DBLCLK: case LVN_ITEMACTIVATE: {
        NMITEMACTIVATE *v = (NMITEMACTIVATE *)n;
        SAY("  list %d: item %d sub %d at %d %d keys %x", code, v->iItem, v->iSubItem, (int)v->ptAction.x, (int)v->ptAction.y, v->uKeyFlags);
        return 0;
    }
    case LVN_GETINFOTIPW: { NMLVGETINFOTIPW *v = (NMLVGETINFOTIPW *)n; SAY("  list tip: item %d room %d", v->iItem, v->cchTextMax); return 0; }
    case LVN_BEGINSCROLL: case LVN_ENDSCROLL: { NMLVSCROLL *v = (NMLVSCROLL *)n; SAY("  list scrolls %d: %d %d", code, v->dx, v->dy); return 0; }
    }
    if (is(cls, WC_HEADERW)) switch (code) {
    case HDN_ITEMCHANGINGW: case HDN_ITEMCHANGEDW: case HDN_ITEMCLICKW: case HDN_BEGINTRACKW: case HDN_TRACKW: case HDN_ENDTRACKW: case HDN_BEGINDRAG: case HDN_ENDDRAG: case HDN_ITEMDBLCLICKW: case HDN_DIVIDERDBLCLICKW: {
        NMHEADERW *v = (NMHEADERW *)n;
        SAY("  header %d: item %d button %d mask %x width %d", code, v->iItem, v->iButton, v->pitem ? v->pitem->mask : 0, v->pitem && v->pitem->mask & HDI_WIDTH ? v->pitem->cxy : -1);
        return 0;
    }
    case HDN_GETDISPINFOW: {
        NMHDDISPINFOW *v = (NMHDDISPINFOW *)n;
        SAY("  header asks: item %d mask %x data %d", v->iItem, v->mask, (int)v->lParam);
        if (v->mask & HDI_TEXT) lstrcpyW(room, L"asked"), v->pszText = room;
        return 0;
    }
    }
    if (is(cls, WC_TREEVIEWW)) switch (code) {
    case TVN_SELCHANGINGW: case TVN_SELCHANGEDW: case TVN_ITEMEXPANDINGW: case TVN_ITEMEXPANDEDW: case TVN_DELETEITEMW: case TVN_BEGINDRAGW: {
        NMTREEVIEWW *v = (NMTREEVIEWW *)n;
        SAY("  tree %d: action %x old %d %d new %d %d state %x at %d %d", code, v->action, v->itemOld.hItem != NULL, (int)v->itemOld.lParam, v->itemNew.hItem != NULL, (int)v->itemNew.lParam, v->itemNew.state, (int)v->ptDrag.x, (int)v->ptDrag.y);
        return code == TVN_SELCHANGINGW || code == TVN_ITEMEXPANDINGW ? veto : 0;
    }
    case TVN_GETDISPINFOW: {
        NMTVDISPINFOW *v = (NMTVDISPINFOW *)n;
        SAY("  tree asks: item %d data %d mask %x", v->item.hItem != NULL, (int)v->item.lParam, v->item.mask);
        if (v->item.mask & TVIF_TEXT) { wsprintfW(room, L"asked %d", (int)v->item.lParam); v->item.pszText = room; }
        if (v->item.mask & TVIF_CHILDREN) v->item.cChildren = 1;
        return 0;
    }
    case TVN_BEGINLABELEDITW: case TVN_ENDLABELEDITW: {
        NMTVDISPINFOW *v = (NMTVDISPINFOW *)n;
        SAY("  tree edits %d: data %d text %ls", code, (int)v->item.lParam, safe(v->item.pszText));
        return code == TVN_ENDLABELEDITW;
    }
    case TVN_KEYDOWN: { NMTVKEYDOWN *v = (NMTVKEYDOWN *)n; SAY("  tree key %x", v->wVKey); return 0; }
    case TVN_ITEMCHANGINGW: case TVN_ITEMCHANGEDW: { NMTVITEMCHANGE *v = (NMTVITEMCHANGE *)n; SAY("  tree item %d: changed %x new %x old %x data %d", code, v->uChanged, v->uStateNew, v->uStateOld, (int)v->lParam); return 0; }
    }
    if (is(cls, WC_TABCONTROLW) && code == TCN_KEYDOWN) { NMTCKEYDOWN *v = (NMTCKEYDOWN *)n; SAY("  tab key %x", v->wVKey); return 0; }
    if (is(cls, TOOLBARCLASSNAMEW)) switch (code) {
    case TBN_GETBUTTONINFOW: case TBN_BEGINDRAG: case TBN_ENDDRAG: case TBN_DELETINGBUTTON: case TBN_DROPDOWN: case TBN_QUERYINSERT: case TBN_QUERYDELETE: {
        NMTOOLBARW *v = (NMTOOLBARW *)n;
        SAY("  bar %d: item %d button %d %d data %d text %d", code, v->iItem, v->tbButton.idCommand, v->tbButton.fsStyle, (int)v->tbButton.dwData, v->cchText);
        return 0;
    }
    case TBN_GETDISPINFOW: { NMTBDISPINFOW *v = (NMTBDISPINFOW *)n; SAY("  bar asks: %d data %d mask %x", v->idCommand, (int)v->lParam, (int)v->dwMask); v->iImage = 2; return 0; }
    case TBN_HOTITEMCHANGE: { NMTBHOTITEM *v = (NMTBHOTITEM *)n; SAY("  bar hot: %d to %d flags %x", v->idOld, v->idNew, (int)v->dwFlags); return 0; }
    case TBN_GETINFOTIPW: { NMTBGETINFOTIPW *v = (NMTBGETINFOTIPW *)n; SAY("  bar tip: %d data %d room %d", v->iItem, (int)v->lParam, v->cchTextMax); lstrcpyW(v->pszText, L"of the bar"); return 0; }
    case NM_CLICK: case NM_LDOWN: { NMMOUSE *v = (NMMOUSE *)n; SAY("  bar %d: item %d data %d at %d %d", code, (int)v->dwItemSpec, (int)v->dwItemData, (int)v->pt.x, (int)v->pt.y); return 0; }
    }
    if (is(cls, STATUSCLASSNAMEW) && (code == NM_CLICK || code == NM_DBLCLK)) { NMMOUSE *v = (NMMOUSE *)n; SAY("  status %d: part %d at %d %d", code, (int)v->dwItemSpec, (int)v->pt.x, (int)v->pt.y); return 0; }
    if (is(cls, REBARCLASSNAMEW)) switch (code) {
    case RBN_CHILDSIZE: { NMREBARCHILDSIZE *v = (NMREBARCHILDSIZE *)n; SAY("  rebar child: band %d id %d at %d %d %d %d in %d %d %d %d", v->uBand, v->wID, RECT_OF(v->rcChild), RECT_OF(v->rcBand)); return 0; }
    case RBN_AUTOSIZE: { NMRBAUTOSIZE *v = (NMRBAUTOSIZE *)n; SAY("  rebar sizes: %d to %d %d %d %d", v->fChanged, RECT_OF(v->rcActual)); return 0; }
    case RBN_DELETINGBAND: case RBN_DELETEDBAND: case RBN_BEGINDRAG: case RBN_ENDDRAG: case RBN_GETOBJECT: { NMREBAR *v = (NMREBAR *)n; SAY("  rebar %d: mask %x band %d style %x id %d data %d", code, (int)v->dwMask, v->uBand, v->fStyle, v->wID, (int)v->lParam); return 0; }
    }
    if (is(cls, TOOLTIPS_CLASSW) && code == TTN_GETDISPINFOW) {
        NMTTDISPINFOW *v = (NMTTDISPINFOW *)n;
        SAY("  tip asks: id %d flags %x data %d", (int)n->idFrom, v->uFlags, (int)v->lParam);
        lstrcpyW(room, L"asked tip");
        v->lpszText = room;
        return 0;
    }
    if (is(cls, UPDOWN_CLASSW) && code == UDN_DELTAPOS) { NMUPDOWN *v = (NMUPDOWN *)n; SAY("  up-down at %d by %d", v->iPos, v->iDelta); return veto; }
    if (is(cls, DATETIMEPICK_CLASSW)) switch (code) {
    case DTN_DATETIMECHANGE: { NMDATETIMECHANGE *v = (NMDATETIMECHANGE *)n; SAY("  date %d: %d-%d-%d", (int)v->dwFlags, v->st.wYear, v->st.wMonth, v->st.wDay); return 0; }
    case DTN_FORMATQUERYW: { NMDATETIMEFORMATQUERYW *v = (NMDATETIMEFORMATQUERYW *)n; SAY("  date asks the size of %ls", v->pszFormat); v->szMax.cx = 40; v->szMax.cy = 12; return 0; }
    case DTN_FORMATW: { NMDATETIMEFORMATW *v = (NMDATETIMEFORMATW *)n; SAY("  date asks for %ls of %d", v->pszFormat, v->st.wYear); lstrcpyW(room, L"week"); v->pszDisplay = room; return 0; }
    }
    if (is(cls, MONTHCAL_CLASSW)) switch (code) {
    case MCN_SELCHANGE: case MCN_SELECT: { NMSELCHANGE *v = (NMSELCHANGE *)n; SAY("  month %d: %d-%d-%d to %d-%d-%d", code, v->stSelStart.wYear, v->stSelStart.wMonth, v->stSelStart.wDay, v->stSelEnd.wYear, v->stSelEnd.wMonth, v->stSelEnd.wDay); return 0; }
    case MCN_GETDAYSTATE: { NMDAYSTATE *v = (NMDAYSTATE *)n; SYSTEMTIME t; GetLocalTime(&t); int off = (v->stStart.wYear - t.wYear) * 12 + v->stStart.wMonth - t.wMonth; if (off >= -1 && off <= 1) SAY("  month asks %d from %d months from now", v->cDayState, off); else SAY("  month asks %d from %d-%d", v->cDayState, v->stStart.wYear, v->stStart.wMonth); for (int i = 0; i < v->cDayState; i++) v->prgDayState[i] = 0x10; return 0; }
    }
    if (is(cls, WC_COMBOBOXEXW)) switch (code) {
    case CBEN_GETDISPINFOW: { NMCOMBOBOXEXW *v = (NMCOMBOBOXEXW *)n; SAY("  combo asks: item %d mask %x data %d", (int)v->ceItem.iItem, v->ceItem.mask, (int)v->ceItem.lParam); if (v->ceItem.mask & CBEIF_TEXT) lstrcpyW(room, L"asked"), v->ceItem.pszText = room; return 0; }
    case CBEN_INSERTITEM: case CBEN_DELETEITEM: { NMCOMBOBOXEXW *v = (NMCOMBOBOXEXW *)n; SAY("  combo %d: item %d data %d", code, (int)v->ceItem.iItem, (int)v->ceItem.lParam); return 0; }
    case CBEN_ENDEDITW: { NMCBEENDEDITW *v = (NMCBEENDEDITW *)n; SAY("  combo ends: %d %d %ls %d", v->fChanged, v->iNewSelection, v->szText, v->iWhy); return 0; }
    }
    if (is(cls, WC_IPADDRESSW) && code == IPN_FIELDCHANGED) { NMIPADDRESS *v = (NMIPADDRESS *)n; SAY("  address field %d: %d", v->iField, v->iValue); return 0; }
    if (is(cls, WC_PAGESCROLLERW)) switch (code) {
    case PGN_CALCSIZE: { NMPGCALCSIZE *v = (NMPGCALCSIZE *)n; SAY("  pager asks the size %d", (int)v->dwFlag); if (v->dwFlag == PGF_CALCHEIGHT) v->iHeight = 300; else v->iWidth = 300; return 0; }
    case PGN_SCROLL: { NMPGSCROLL *v = (NMPGSCROLL *)n; SAY("  pager scrolls %d: at %d %d by %d in %d %d %d %d", v->iDir, v->iXpos, v->iYpos, v->iScroll, RECT_OF(v->rcParent)); v->iScroll = 25; return 0; }
    }
    if (is(cls, WC_LINK) && (code == NM_CLICK || code == NM_RETURN)) { NMLINK *v = (NMLINK *)n; SAY("  link %d: %d id %ls url %ls", code, v->item.iLink, v->item.szID, v->item.szUrl); return 0; }
    SAY("  %ls says %d", cls, code);
    return 0;
}
static LRESULT CALLBACK procedure(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_NOTIFY: if (l) return notify((NMHDR *)l); break;
    case WM_COMMAND: if (!quiet) SAY("  command %d of %d", HIWORD(w), LOWORD(w)); return 0;
    case WM_HSCROLL: case WM_VSCROLL: if (!quiet) SAY("  scroll %d at %d", LOWORD(w), HIWORD(w)); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static int CALLBACK by_data(LPARAM a, LPARAM b, LPARAM how) { return how == 9 ? (int)(b - a) : (int)(a - b); }
static int CALLBACK by_place(LPARAM a, LPARAM b, LPARAM how) { return how == 8 ? (int)(b - a) : (int)(a - b); }
static HIMAGELIST pictures(int n) {
    HIMAGELIST list = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, n, 4);
    for (int i = 0; i < n; i++) { HBITMAP b = CreateCompatibleBitmap(paper, 16, 16); ImageList_Add(list, b, NULL); DeleteObject(b); }
    return list;
}

static void images(void) {
    SAY("== image lists");
    HIMAGELIST l = pictures(4);
    int cx, cy;
    IMAGEINFO info = {0};
    BOOL ok = ImageList_GetIconSize(l, &cx, &cy);
    SAY("%d images, %d %d x %d", ImageList_GetImageCount(l), ok, cx, cy);
    ok = ImageList_GetImageInfo(l, 1, &info);
    BITMAP b = {0};
    int size = GetObjectW(info.hbmImage, sizeof b, &b);
    SAY("info %d bitmap %d mask %d at %d %d %d %d, size %d of the bitmap: %d %d", ok, info.hbmImage != NULL, info.hbmMask != NULL, RECT_OF(info.rcImage), size == sizeof b, (int)b.bmWidth, b.bmBitsPixel);
    IMAGELISTDRAWPARAMS d = {sizeof d, l, 2, paper, 3, 4, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT, SRCCOPY};
    SAY("draw %d, by structure %d", ImageList_Draw(l, 0, paper, 0, 0, ILD_NORMAL), ImageList_DrawIndirect(&d));
    HICON i = ImageList_GetIcon(l, 1, ILD_NORMAL);
    ICONINFO ii = {0};
    ok = GetIconInfo(i, &ii);
    SAY("icon %d, info %d %d %d %d", i != NULL, ok, (int)ii.fIcon, ii.hbmColor != NULL, ii.hbmMask != NULL);
    SAY("icon added at %d", ImageList_ReplaceIcon(l, -1, i));
    HIMAGELIST twin = ImageList_Duplicate(l);
    int had = ImageList_GetImageCount(twin);
    ok = ImageList_Remove(l, 0);
    SAY("twin %d, taken out %d, left %d, destroyed %d", had, ok, ImageList_GetImageCount(l), ImageList_Destroy(twin));
    ImageList_Destroy(l);
}

static void list(void) {
    make(WC_LISTVIEWW, L"", LVS_REPORT | LVS_EDITLABELS | LVS_SHOWSELALWAYS, 300, 160);
    LVCOLUMNW c = {LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM, LVCFMT_LEFT, 120, L"First"};
    int a = SEND(LVM_INSERTCOLUMNW, 0, &c);
    LVCOLUMNA ca = {LVCF_TEXT | LVCF_WIDTH | LVCF_FMT, LVCFMT_RIGHT, 60, "Second"};
    SAY("columns %d %d", a, SEND(LVM_INSERTCOLUMNA, 1, &ca));
    WCHAR text[64];
    char thin[64];
    LVCOLUMNW got = {LVCF_TEXT | LVCF_WIDTH | LVCF_FMT, 0, 0, text, 64};
    a = SEND(LVM_GETCOLUMNW, 1, &got);
    SAY("column %d %ls %d %x", a, got.pszText, got.cx, got.fmt);
    HIMAGELIST small = pictures(4);
    SAY("image list before %d, now it %d", SEND(LVM_SETIMAGELIST, LVSIL_SMALL, small), (HIMAGELIST)LSEND(LVM_GETIMAGELIST, LVSIL_SMALL, 0) == small);
    for (int i = 0; i < 5; i++) {
        LVITEMW item = {LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE, i, 0, 0, 0, i == 1 || i == 2 ? LPSTR_TEXTCALLBACKW : L"plain", 0, i == 1 ? I_IMAGECALLBACK : i % 4, 100 + i};
        a = SEND(LVM_INSERTITEMW, 0, &item);
        LVITEMW sub = {LVIF_TEXT, i, 1, 0, 0, i == 3 ? LPSTR_TEXTCALLBACKW : L"sub"};
        SAY("item %d, sub %d", a, SEND(LVM_SETITEMW, 0, &sub));
    }
    LVITEMA ia = {LVIF_TEXT | LVIF_PARAM, 5, 0, 0, 0, (char *)"ansi", 0, 0, -7};
    SAY("ansi item %d", SEND(LVM_INSERTITEMA, 0, &ia));
    for (int i = 0; i < 6; i++) {
        LVITEMW item = {LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE | LVIF_STATE, i, 0, 0, ~0u, text, 64};
        a = SEND(LVM_GETITEMW, 0, &item);
        SAY("get %d: %d %ls data %d image %d state %x", i, a, item.pszText, (int)item.lParam, item.iImage, item.state);
    }
    LVITEMA ga = {0, 0, 0, 0, 0, thin, 64};
    a = SEND(LVM_GETITEMTEXTA, 0, &ga);
    SAY("ansi text %d %s", a, ga.pszText);
    LVFINDINFOW f = {LVFI_STRING | LVFI_PARTIAL, L"ans"};
    a = SEND(LVM_FINDITEMW, -1, &f);
    LVFINDINFOW fp = {LVFI_PARAM, NULL, 103};
    SAY("find %d, by data %d", a, SEND(LVM_FINDITEMW, -1, &fp));
    LVITEMW state = {0, 0, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED};
    SAY("select %d", SEND(LVM_SETITEMSTATE, 2, &state));
    veto = 1;
    SAY("select against the program %d, state %x", SEND(LVM_SETITEMSTATE, 3, &state), SEND(LVM_GETITEMSTATE, 3, LVIS_SELECTED));
    veto = 0;
    SAY("next selected %d, count %d", SEND(LVM_GETNEXTITEM, -1, LVNI_SELECTED), SEND(LVM_GETSELECTEDCOUNT, 0, 0));
    RECT r = {LVIR_BOUNDS};
    a = SEND(LVM_GETITEMRECT, 1, &r);
    SAY("place %d: %d %d %d %d", a, RECT_OF(r));
    int row = r.bottom - r.top, top = r.top;
    RECT s = {LVIR_BOUNDS, 1};
    a = SEND(LVM_GETSUBITEMRECT, 1, &s);
    SAY("sub place %d: %d %d %d %d", a, RECT_OF(s));
    LVHITTESTINFO hit = {{130, top + row / 2}};
    a = SEND(LVM_SUBITEMHITTEST, 0, &hit);
    SAY("hit %d: %d %d %x", a, hit.iItem, hit.iSubItem, hit.flags);
    press(20, top + row / 2);
    SendMessageW(control, WM_KEYDOWN, VK_DOWN, 0);
    paint();
    HWND edit = (HWND)LSEND(LVM_EDITLABELW, 1, 0);
    if (edit) { SetWindowTextW(edit, L"typed"); SAY("edit %d", (HWND)LSEND(LVM_GETEDITCONTROL, 0, 0) == edit); SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0); }
    a = SEND(LVM_SORTITEMS, 9, by_data);
    for (int i = 0; i < 6; i++) { LVITEMW item = {LVIF_PARAM, i}; SEND(LVM_GETITEMW, 0, &item); say(" %d", (int)item.lParam); }
    SAY(" sorted %d", a);
    a = SEND(LVM_SORTITEMSEX, 8, by_place);
    for (int i = 0; i < 6; i++) { LVITEMW item = {LVIF_PARAM, i}; SEND(LVM_GETITEMW, 0, &item); say(" %d", (int)item.lParam); }
    SAY(" turned %d", a);
    int order[2] = {1, 0}, now[2] = {9, 9};
    a = SEND(LVM_SETCOLUMNORDERARRAY, 2, order);
    SEND(LVM_GETCOLUMNORDERARRAY, 2, now);
    SAY("order %d: %d %d", a, now[0], now[1]);
    LVGROUP g = {sizeof g, LVGF_HEADER | LVGF_GROUPID | LVGF_ALIGN, L"A group"};
    g.iGroupId = 12; g.uAlign = LVGA_HEADER_LEFT;
    a = SEND(LVM_INSERTGROUP, -1, &g);
    LVGROUP gg = {sizeof gg, LVGF_HEADER | LVGF_GROUPID, text, 64};
    int b = SEND(LVM_GETGROUPINFO, 12, &gg);
    SAY("group %d %d %ls %d", a, b, gg.pszHeader, gg.iGroupId);
    LVTILEVIEWINFO tiles = {sizeof tiles, LVTVIM_TILESIZE | LVTVIM_COLUMNS, LVTVIF_FIXEDSIZE, {150, 40}, 2}, tg = {sizeof tg, LVTVIM_TILESIZE | LVTVIM_COLUMNS};
    a = SEND(LVM_SETTILEVIEWINFO, 0, &tiles);
    b = SEND(LVM_GETTILEVIEWINFO, 0, &tg);
    SAY("tiles %d %d: %d %d %d", a, b, (int)tg.sizeTile.cx, (int)tg.sizeTile.cy, tg.cLines);
    LVINSERTMARK mark = {sizeof mark, LVIM_AFTER, 2}, mg = {sizeof mg};
    a = SEND(LVM_SETINSERTMARK, 0, &mark);
    b = SEND(LVM_GETINSERTMARK, 0, &mg);
    SAY("mark %d %d: %x %d", a, b, (int)mg.dwFlags, mg.iItem);
    SAY("widths %d %d %d", SEND(LVM_GETSTRINGWIDTHW, 0, L"wide text"), SEND(LVM_GETSTRINGWIDTHA, 0, "wide text"), SEND(LVM_GETCOLUMNWIDTH, 0, 0));
    SAY("delete %d, all %d", SEND(LVM_DELETEITEM, 0, 0), SEND(LVM_DELETEALLITEMS, 0, 0));
    end();
    ImageList_Destroy(small);
    // The program holds the items itself.
    make(WC_LISTVIEWW, L"", LVS_REPORT | LVS_OWNERDATA, 300, 120);
    c.cx = 200;
    SEND(LVM_INSERTCOLUMNW, 0, &c);
    SAY("count %d", SEND(LVM_SETITEMCOUNT, 1000, 0));
    LVITEMW v = {LVIF_TEXT, 3, 0, 0, 0, text, 64};
    a = SEND(LVM_GETITEMW, 0, &v);
    SAY("virtual %d %ls", a, v.pszText);
    SAY("find %d", SEND(LVM_FINDITEMW, -1, &f));
    paint();
    SAY("range %d", SEND(LVM_SETITEMSTATE, -1, &state));
    end();
    // A program that asked for ANSI notifications.
    make(WC_LISTVIEWW, L"", LVS_LIST, 200, 100);
    LVITEMW one = {LVIF_TEXT, 0, 0, 0, 0, LPSTR_TEXTCALLBACKW};
    SEND(LVM_INSERTITEMW, 0, &one);
    SAY("format %d", SEND(LVM_SETUNICODEFORMAT, FALSE, 0));
    v.iItem = 0;
    a = SEND(LVM_GETITEMTEXTW, 0, &v);
    SAY("text %d %ls", a, v.pszText);
    end();
}

static void header(void) {
    make(WC_HEADERW, L"", HDS_HORZ | HDS_BUTTONS | HDS_DRAGDROP, 300, 24);
    HDITEMW i = {HDI_TEXT | HDI_WIDTH | HDI_FORMAT | HDI_LPARAM, 80, L"One", NULL, 0, HDF_LEFT | HDF_STRING, 41};
    int a = SEND(HDM_INSERTITEMW, 0, &i);
    i.pszText = LPSTR_TEXTCALLBACKW; i.lParam = 42;
    int b = SEND(HDM_INSERTITEMW, 1, &i);
    HDITEMA ia = {HDI_TEXT | HDI_WIDTH | HDI_FORMAT, 50, (char *)"Ansi", NULL, 0, HDF_RIGHT | HDF_STRING};
    SAY("items %d %d %d, count %d", a, b, SEND(HDM_INSERTITEMA, 2, &ia), SEND(HDM_GETITEMCOUNT, 0, 0));
    for (int n = 0; n < 3; n++) {
        WCHAR text[64] = L"";
        HDITEMW g = {HDI_TEXT | HDI_WIDTH | HDI_FORMAT | HDI_LPARAM | HDI_ORDER, 0, text, NULL, 64};
        a = SEND(HDM_GETITEMW, n, &g);
        SAY("get %d: %ls %d %x data %d order %d", a, safe(g.pszText), g.cxy, g.fmt, (int)g.lParam, g.iOrder);
    }
    RECT r = {0, 0, 300, 100};
    WINDOWPOS p = {0};
    HDLAYOUT layout = {&r, &p};
    a = SEND(HDM_LAYOUT, 0, &layout);
    SAY("layout %d: rest %d %d %d %d, place %d %d %d %d", a, RECT_OF(r), p.x, p.y, p.cx, p.cy);
    a = SEND(HDM_GETITEMRECT, 1, &r);
    SAY("rect %d: %d %d %d %d", a, RECT_OF(r));
    HDHITTESTINFO hit = {{100, 5}};
    a = SEND(HDM_HITTEST, 0, &hit);
    SAY("hit %d: %d %x", a, hit.iItem, hit.flags);
    int order[3] = {2, 0, 1}, now[3] = {0};
    a = SEND(HDM_SETORDERARRAY, 3, order);
    SEND(HDM_GETORDERARRAY, 3, now);
    SAY("order %d: %d %d %d", a, now[0], now[1], now[2]);
    press(100, 5);
    paint();
    HDITEMW w = {HDI_WIDTH, 95};
    SAY("set %d, delete %d", SEND(HDM_SETITEMW, 0, &w), SEND(HDM_DELETEITEM, 0, 0));
    end();
}

static void tree(void) {
    make(WC_TREEVIEWW, L"", TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_EDITLABELS | TVS_SHOWSELALWAYS, 200, 200);
    TVINSERTSTRUCTW in = {TVI_ROOT, TVI_LAST};
    in.item.mask = TVIF_TEXT | TVIF_PARAM; in.item.pszText = L"root"; in.item.lParam = 1;
    HTREEITEM root = (HTREEITEM)LSEND(TVM_INSERTITEMW, 0, &in), c[4];
    for (int i = 0; i < 3; i++) {
        in.hParent = root; in.item.lParam = 20 - i;
        in.item.pszText = i == 1 ? LPSTR_TEXTCALLBACKW : (WCHAR *)L"child";
        c[i] = (HTREEITEM)LSEND(TVM_INSERTITEMW, 0, &in);
    }
    TVINSERTSTRUCTA ia = {root, TVI_FIRST};
    ia.item.mask = TVIF_TEXT | TVIF_PARAM; ia.item.pszText = (char *)"ansi"; ia.item.lParam = -4;
    c[3] = (HTREEITEM)LSEND(TVM_INSERTITEMA, 0, &ia);
    SAY("made %d %d, count %d", root != NULL, c[3] != NULL, SEND(TVM_GETCOUNT, 0, 0));
    SAY("next: root %d child %d next %d parent %d", (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_ROOT, 0) == root, (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_CHILD, root) == c[3], (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_NEXT, c[3]) == c[0], (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_PARENT, c[1]) == root);
    for (int i = 0; i < 4; i++) {
        WCHAR text[64] = L"";
        TVITEMEXW g = {TVIF_HANDLE | TVIF_TEXT | TVIF_PARAM | TVIF_STATE | TVIF_CHILDREN | TVIF_INTEGRAL, c[i], 0, ~0u, text, 64};
        int a = SEND(TVM_GETITEMW, 0, &g);
        SAY("get %d: %ls data %d state %x children %d high %d", a, safe(g.pszText), (int)g.lParam, g.state, g.cChildren, g.iIntegral);
    }
    SAY("expand %d, again %d", SEND(TVM_EXPAND, TVE_EXPAND, root), SEND(TVM_EXPAND, TVE_EXPAND, root));
    SAY("select %d, caret %d", SEND(TVM_SELECTITEM, TVGN_CARET, c[1]), (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_CARET, 0) == c[1]);
    veto = 1;
    SAY("select against the program %d", SEND(TVM_SELECTITEM, TVGN_CARET, c[0]));
    veto = 0;
    RECT r;
    *(HTREEITEM *)&r = c[1];
    int a = SEND(TVM_GETITEMRECT, TRUE, &r);
    SAY("rect %d: %d %d %d %d", a, RECT_OF(r));
    TVHITTESTINFO hit = {{r.left + 3, r.top + 3}};
    LSEND(TVM_HITTEST, 0, &hit);
    SAY("hit %d %x", hit.hItem == c[1], hit.flags);
    press(r.left + 3, r.top + 3);
    SendMessageW(control, WM_KEYDOWN, VK_DOWN, 0);
    paint();
    HWND edit = (HWND)LSEND(TVM_EDITLABELW, 0, c[0]);
    if (edit) SetWindowTextW(edit, L"typed");
    SAY("edit %d %d", edit != NULL, SEND(TVM_ENDEDITLABELNOW, FALSE, 0));
    TVSORTCB sort = {root, by_data, 9};
    a = SEND(TVM_SORTCHILDRENCB, 0, &sort);
    for (HTREEITEM h = (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_CHILD, root); h; h = (HTREEITEM)LSEND(TVM_GETNEXTITEM, TVGN_NEXT, h)) { TVITEMW g = {TVIF_PARAM, h}; SEND(TVM_GETITEMW, 0, &g); say(" %d", (int)g.lParam); }
    SAY(" sorted %d", a);
    SAY("state %x, collapse %d, delete %d, all %d", SEND(TVM_GETITEMSTATE, root, TVIS_EXPANDED), SEND(TVM_EXPAND, TVE_COLLAPSE, root), SEND(TVM_DELETEITEM, 0, c[2]), SEND(TVM_DELETEITEM, 0, TVI_ROOT));
    end();
}

static void tab(void) {
    make(WC_TABCONTROLW, L"", 0, 300, 100);
    TCITEMW i = {TCIF_TEXT | TCIF_PARAM, 0, 0, L"One", 0, -1, 61};
    int a = SEND(TCM_INSERTITEMW, 0, &i);
    TCITEMA ia = {TCIF_TEXT | TCIF_PARAM, 0, 0, (char *)"Two", 0, -1, 62};
    SAY("tabs %d %d", a, SEND(TCM_INSERTITEMA, 1, &ia));
    WCHAR text[32] = L"";
    TCITEMW g = {TCIF_TEXT | TCIF_PARAM | TCIF_IMAGE, 0, 0, text, 32};
    a = SEND(TCM_GETITEMW, 1, &g);
    SAY("get %d: %ls data %d image %d", a, safe(g.pszText), (int)g.lParam, g.iImage);
    RECT r;
    a = SEND(TCM_GETITEMRECT, 1, &r);
    SAY("rect %d: %d %d %d %d", a, RECT_OF(r));
    TCHITTESTINFO hit = {{r.left + 4, r.top + 4}};
    a = SEND(TCM_HITTEST, 0, &hit);
    SAY("hit %d %x", a, hit.flags);
    press(r.left + 4, r.top + 4);
    SAY("now %d, set %d", SEND(TCM_GETCURSEL, 0, 0), SEND(TCM_SETCURSEL, 0, 0));
    r = (RECT){0, 0, 300, 100};
    LSEND(TCM_ADJUSTRECT, FALSE, &r);
    SAY("inside %d %d %d %d", RECT_OF(r));
    SendMessageW(control, WM_KEYDOWN, VK_RIGHT, 0);
    paint();
    end();
    // Items with more bytes of the program's than a pointer.
    make(WC_TABCONTROLW, L"", 0, 300, 100);
    struct { TCITEMHEADERW h; int extra[4]; } x = {{TCIF_TEXT | TCIF_PARAM, 0, 0, L"Extra"}, {5, 6, 7, 8}}, xg = {{TCIF_PARAM}};
    a = SEND(TCM_SETITEMEXTRA, sizeof x.extra, 0);
    int b = SEND(TCM_INSERTITEMW, 0, &x), c = SEND(TCM_GETITEMW, 0, &xg);
    SAY("extra %d %d %d: %d %d %d %d", a, b, c, xg.extra[0], xg.extra[1], xg.extra[2], xg.extra[3]);
    end();
}

static void toolbar(void) {
    make(TOOLBARCLASSNAMEW, L"", TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | TBSTYLE_LIST | CCS_NODIVIDER, 400, 40);
    SEND(TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    HIMAGELIST l = pictures(4);
    SEND(TB_SETIMAGELIST, 0, l);
    SAY("extended %d, image list %d", SEND(TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DRAWDDARROWS | TBSTYLE_EX_MIXEDBUTTONS), (HIMAGELIST)LSEND(TB_GETIMAGELIST, 0, 0) == l);
    int s = SEND(TB_ADDSTRINGW, 0, L"Pool one\0Pool two\0");
    TBBUTTON b[4] = {
        {0, 201, TBSTATE_ENABLED, BTNS_BUTTON | BTNS_SHOWTEXT, {0}, 71, (INT_PTR)L"Direct"}, {0, 0, 0, BTNS_SEP},
        {1, 202, TBSTATE_ENABLED, BTNS_CHECK | BTNS_SHOWTEXT, {0}, 72, s + 1}, {I_IMAGECALLBACK, 203, TBSTATE_ENABLED, BTNS_DROPDOWN, {0}, 73, s},
    };
    SAY("strings at %d, added %d, count %d", s, SEND(TB_ADDBUTTONSW, 4, b), SEND(TB_BUTTONCOUNT, 0, 0));
    TBBUTTON more = {2, 204, TBSTATE_ENABLED, BTNS_BUTTON | BTNS_SHOWTEXT, {0}, -5, (INT_PTR)"Ansi"};
    SAY("inserted %d", SEND(TB_INSERTBUTTONA, 1, &more));
    for (int i = 0; i < 5; i++) {
        TBBUTTON g = {0};
        WCHAR text[64] = L"";
        int a = SEND(TB_GETBUTTON, i, &g), n = SEND(TB_GETBUTTONTEXTW, g.idCommand, text);
        RECT r = {0};
        SEND(TB_GETITEMRECT, i, &r);
        SAY("button %d: %d state %x style %x data %d text %d %ls at %d %d %d %d", a, g.idCommand, g.fsState, g.fsStyle, (int)g.dwData, n, text, RECT_OF(r));
    }
    WCHAR text[64] = L"";
    TBBUTTONINFOW i = {sizeof i, TBIF_TEXT | TBIF_LPARAM | TBIF_SIZE | TBIF_STATE | TBIF_COMMAND, 0, 0, 0, 0, 0, 0, text, 64};
    int a = SEND(TB_GETBUTTONINFOW, 202, &i);
    SAY("info %d: %d %ls data %d size %d state %x", a, i.idCommand, i.pszText, (int)i.lParam, i.cx, i.fsState);
    i.dwMask = TBIF_TEXT | TBIF_LPARAM; i.pszText = L"Renamed"; i.lParam = 99;
    a = SEND(TB_SETBUTTONINFOW, 202, &i);
    TBBUTTON g;
    SEND(TB_GETBUTTON, 3, &g);
    SEND(TB_GETBUTTONTEXTW, 202, text);
    SAY("set %d: %ls data %d, has the text %d", a, text, (int)g.dwData, g.iString != 0);
    SIZE most;
    a = SEND(TB_GETMAXSIZE, 0, &most);
    SAY("size %d: %d %d, padding %x", a, (int)most.cx, (int)most.cy, SEND(TB_GETPADDING, 0, 0));
    TBINSERTMARK mark = {1, TBIMHT_AFTER}, now = {0};
    SEND(TB_SETINSERTMARK, 0, &mark);
    a = SEND(TB_GETINSERTMARK, 0, &now);
    SAY("mark %d: %d %x", a, now.iButton, (int)now.dwFlags);
    TBMETRICS metrics = {sizeof metrics, TBMF_PAD | TBMF_BUTTONSPACING};
    SEND(TB_GETMETRICS, 0, &metrics);
    SAY("metrics %d %d %d %d", metrics.cxPad, metrics.cyPad, metrics.cxButtonSpacing, metrics.cyButtonSpacing);
    RECT r;
    SEND(TB_GETITEMRECT, 0, &r);
    POINT p = {r.left + 5, r.top + 5};
    SAY("hit %d", SEND(TB_HITTEST, 0, &p));
    press(p.x, p.y);
    SEND(TB_GETRECT, 203, &r);
    press(r.right - 4, r.top + 5);
    SAY("hot %d, was %d", SEND(TB_SETHOTITEM, 0, 0), SEND(TB_GETHOTITEM, 0, 0));
    paint();
    // The bar's own tooltip asks it for a text, and the bar asks the program.
    HWND tips = (HWND)LSEND(TB_GETTOOLTIPS, 0, 0);
    TTTOOLINFOW ti = {TTTOOLINFOW_V1_SIZE, 0, control, 201};
    text[0] = 0;
    ti.lpszText = text;
    SendMessageW(tips, TTM_GETTEXTW, 64, (LPARAM)&ti);
    SAY("tip %ls", text);
    UINT id = 0;
    a = SEND(TB_MAPACCELERATORW, L'q', &id);
    SAY("key %d %d, check %d %d, tips %d", a, id, SEND(TB_CHECKBUTTON, 202, TRUE), SEND(TB_ISBUTTONCHECKED, 202, 0), LSEND(TB_GETTOOLTIPS, 0, 0) != 0);
    SAY("delete %d, count %d", SEND(TB_DELETEBUTTON, 0, 0), SEND(TB_BUTTONCOUNT, 0, 0));
    end();
    ImageList_Destroy(l);
}

static void rebar(void) {
    make(REBARCLASSNAMEW, L"", RBS_VARHEIGHT | RBS_BANDBORDERS | CCS_NODIVIDER | CCS_NOPARENTALIGN, 400, 60);
    REBARINFO info = {sizeof info};
    SAY("info %d", SEND(RB_SETBARINFO, 0, &info));
    HWND inner = CreateWindowExW(0, L"BUTTON", L"In", WS_CHILD | WS_VISIBLE, 0, 0, 50, 20, control, (HMENU)5, instance, NULL);
    REBARBANDINFOW b = {sizeof b, RBBIM_STYLE | RBBIM_TEXT | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE | RBBIM_ID | RBBIM_LPARAM, RBBS_GRIPPERALWAYS};
    b.lpText = L"Band"; b.hwndChild = inner; b.cxMinChild = 50; b.cyMinChild = 24; b.cx = 180; b.wID = 31; b.lParam = 81;
    int a = SEND(RB_INSERTBANDW, -1, &b);
    REBARBANDINFOA ba = {sizeof ba, RBBIM_TEXT | RBBIM_SIZE | RBBIM_ID};
    ba.lpText = (char *)"Ansi"; ba.cx = 100; ba.wID = 32;
    SAY("bands %d %d, count %d", a, SEND(RB_INSERTBANDA, -1, &ba), SEND(RB_GETBANDCOUNT, 0, 0));
    for (int i = 0; i < 2; i++) {
        WCHAR text[32] = L"";
        REBARBANDINFOW g = {sizeof g, RBBIM_TEXT | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE | RBBIM_ID | RBBIM_LPARAM | RBBIM_STYLE};
        g.lpText = text; g.cch = 32;
        a = SEND(RB_GETBANDINFOW, i, &g);
        RECT r = {0}, e = {0};
        SEND(RB_GETRECT, i, &r);
        SEND(RB_GETBANDBORDERS, i, &e);
        SAY("band %d: %ls child %d %d %d width %d id %d data %d at %d %d %d %d borders %d %d %d %d", a, text, g.hwndChild == (i ? NULL : inner), g.cxMinChild, g.cyMinChild, g.cx, g.wID, (int)g.lParam, RECT_OF(r), RECT_OF(e));
    }
    RBHITTESTINFO hit = {{4, 4}};
    a = SEND(RB_HITTEST, 0, &hit);
    SAY("hit %d %x %d, index of 32 is %d", a, hit.flags, hit.iBand, SEND(RB_IDTOINDEX, 32, 0));
    RECT r = {0, 0, 300, 60};
    SAY("sized %d, height %d, moved %d", SEND(RB_SIZETORECT, 0, &r), SEND(RB_GETBARHEIGHT, 0, 0), SEND(RB_MOVEBAND, 1, 0));
    paint();
    SAY("delete %d", SEND(RB_DELETEBAND, 0, 0));
    end();
}

static void status(void) {
    make(STATUSCLASSNAMEW, L"", 0, 300, 20);
    int parts[3] = {100, 200, -1}, got[3] = {0};
    int a = SEND(SB_SETPARTS, 3, parts), b = SEND(SB_GETPARTS, 3, got);
    SAY("parts %d %d: %d %d %d", a, b, got[0], got[1], got[2]);
    SAY("text %d %d", SEND(SB_SETTEXTW, 0, L"wide"), SEND(SB_SETTEXTA, 1 | SBT_POPOUT, "ansi"));
    WCHAR text[64] = L"";
    a = SEND(SB_GETTEXTW, 1, text);
    char thin[64] = "";
    b = SEND(SB_GETTEXTA, 0, thin);
    SAY("get %x %ls %x %s", a, text, b, thin);
    int borders[3];
    RECT r;
    SEND(SB_GETBORDERS, 0, borders);
    a = SEND(SB_GETRECT, 1, &r);
    SAY("borders %d %d %d, rect %d: %d %d %d %d", borders[0], borders[1], borders[2], a, RECT_OF(r));
    HICON icon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    a = SEND(SB_SETICON, 0, icon);
    SAY("icon %d %d", a, (HICON)LSEND(SB_GETICON, 0, 0) == icon);
    SEND(SB_SETTIPTEXTW, 0, L"tip");
    text[0] = 0;
    SEND(SB_GETTIPTEXTW, MAKEWPARAM(0, 64), text);
    SAY("tip %ls", text);
    press(110, 8);
    paint();
    end();
}

static void tips(void) {
    HWND owner = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD, 0, 0, 50, 50, parent, (HMENU)6, instance, NULL);
    control = CreateWindowExW(0, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP, 0, 0, 0, 0, parent, NULL, instance, NULL);
    SAY("== tooltips %d", control != NULL);
    TTTOOLINFOW t = {sizeof t, 0, owner, 11, {1, 2, 30, 40}, instance, L"first tip", 91};
    int a = SEND(TTM_ADDTOOLW, 0, &t);
    TTTOOLINFOW c = {sizeof c, 0, parent, 12, {50, 50, 90, 90}, NULL, LPSTR_TEXTCALLBACKW, 92};
    int b = SEND(TTM_ADDTOOLW, 0, &c);
    TTTOOLINFOA ta = {sizeof ta, TTF_IDISHWND, parent, (UINT_PTR)owner, {0}, NULL, (char *)"ansi tip", 93};
    SAY("tools %d %d %d, count %d", a, b, SEND(TTM_ADDTOOLA, 0, &ta), SEND(TTM_GETTOOLCOUNT, 0, 0));
    for (int i = 0; i < 3; i++) {
        WCHAR text[80] = L"";
        TTTOOLINFOW g = {sizeof g};
        g.lpszText = text;
        a = SEND(TTM_ENUMTOOLSW, i, &g);
        SAY("tool %d: flags %x id %d rect %d %d %d %d data %d instance %d text %ls", a, g.uFlags, g.uFlags & TTF_IDISHWND ? (HWND)g.uId == owner : (int)g.uId, RECT_OF(g.rect), (int)g.lParam, g.hinst == instance, safe(g.lpszText));
    }
    WCHAR text[80] = L"";
    TTTOOLINFOW g = {sizeof g, 0, owner, 11};
    g.lpszText = text;
    SEND(TTM_GETTEXTW, 80, &g);
    SAY("text %ls", text);
    g.hwnd = parent; g.uId = 12; text[0] = 0; g.lpszText = text;
    SEND(TTM_GETTEXTW, 80, &g);
    SAY("asked text %ls", text);
    t.lpszText = L"changed";
    SEND(TTM_UPDATETIPTEXTW, 0, &t);
    TTHITTESTINFOW hit = {owner, {5, 5}, {sizeof hit.ti}};
    hit.ti.lpszText = text;
    a = SEND(TTM_HITTESTW, 0, &hit);
    SAY("hit %d: id %d data %d", a, (int)hit.ti.uId, (int)hit.ti.lParam);
    RECT m = {1, 2, 3, 4}, mg = {0};
    SEND(TTM_SETMARGIN, 0, &m);
    SEND(TTM_GETMARGIN, 0, &mg);
    SAY("margin %d %d %d %d, title %d", RECT_OF(mg), SEND(TTM_SETTITLEW, TTI_INFO, L"Title"));
    TTGETTITLE title = {sizeof title, 0, 80, text};
    SEND(TTM_GETTITLE, 0, &title);
    SAY("title %d %ls, bubble %d", (int)title.uTitleBitmap, text, SEND(TTM_GETBUBBLESIZE, 0, &t) != 0);
    t.rect.right = 60; t.lpszText = text;
    SEND(TTM_NEWTOOLRECTW, 0, &t);
    a = SEND(TTM_GETTOOLINFOW, 0, &t);
    SAY("info %d, right %d", a, (int)t.rect.right);
    MSG msg = {owner, WM_MOUSEMOVE, 0, MAKELPARAM(5, 5)};
    SEND(TTM_RELAYEVENT, 0, &msg);
    SEND(TTM_DELTOOLW, 0, &t);
    SAY("left %d", SEND(TTM_GETTOOLCOUNT, 0, 0));
    end();
    DestroyWindow(owner);
}

static void sliders(void) {
    make(UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ARROWKEYS, 20, 40);
    HWND edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD, 0, 0, 50, 20, parent, (HMENU)8, instance, NULL);
    SAY("buddy before %d, now %d", SEND(UDM_SETBUDDY, edit, 0), (HWND)LSEND(UDM_GETBUDDY, 0, 0) == edit);
    SEND(UDM_SETRANGE32, -50, 50);
    int low = 0, high = 0;
    BOOL bad = 9;
    SEND(UDM_GETRANGE32, &low, &high);
    int a = SEND(UDM_SETPOS32, 0, -20), b = SEND(UDM_GETPOS32, 0, &bad);
    WCHAR text[32] = L"";
    GetWindowTextW(edit, text, 32);
    SAY("range %d %d, before %d, position %d %d, buddy %ls", low, high, a, b, bad, text);
    UDACCEL set[2] = {{0, 5}, {3, 20}}, got[2] = {{0}};
    a = SEND(UDM_SETACCEL, 2, set);
    b = SEND(UDM_GETACCEL, 2, got);
    SAY("speeds %d %d: %d %d", a, b, (int)got[1].nSec, (int)got[1].nInc);
    press(10, 8);
    SAY("position %d", SEND(UDM_GETPOS32, 0, NULL));
    paint();
    end();
    DestroyWindow(edit);

    make(TRACKBAR_CLASSW, L"", TBS_AUTOTICKS | TBS_ENABLESELRANGE, 200, 30);
    SEND(TBM_SETRANGE, TRUE, MAKELPARAM(0, 50));
    SEND(TBM_SETTICFREQ, 10, 0);
    SEND(TBM_SETPOS, TRUE, 20);
    RECT r = {0}, c = {0};
    LSEND(TBM_GETTHUMBRECT, 0, &r);
    LSEND(TBM_GETCHANNELRECT, 0, &c);
    DWORD *ticks = (DWORD *)LSEND(TBM_GETPTICS, 0, 0);
    SAY("position %d, ticks %d first %d, thumb %d %d %d %d, channel %d %d %d %d", SEND(TBM_GETPOS, 0, 0), SEND(TBM_GETNUMTICS, 0, 0), ticks ? (int)ticks[0] : -1, RECT_OF(r), RECT_OF(c));
    SendMessageW(control, WM_KEYDOWN, VK_RIGHT, 0);
    SAY("after a key %d", SEND(TBM_GETPOS, 0, 0));
    paint();
    end();

    make(PROGRESS_CLASSW, L"", 0, 200, 20);
    SEND(PBM_SETRANGE32, -10, 90);
    PBRANGE range = {0};
    a = SEND(PBM_GETRANGE, TRUE, &range);
    b = SEND(PBM_SETPOS, 30, 0);
    SAY("range %d: %d %d, position %d %d, step %d %d", a, range.iLow, range.iHigh, b, SEND(PBM_GETPOS, 0, 0), SEND(PBM_SETSTEP, 7, 0), SEND(PBM_STEPIT, 0, 0));
    SAY("by -5: %d, now %d", SEND(PBM_DELTAPOS, -5, 0), SEND(PBM_GETPOS, 0, 0));
    paint();
    end();
}

static void dates(void) {
    make(DATETIMEPICK_CLASSW, L"", DTS_SHOWNONE, 200, 24);
    SYSTEMTIME t = {2024, 2, 4, 29, 13, 14, 15, 0}, g = {0}, range[2] = {{2020, 1, 0, 1}, {2030, 12, 0, 31}}, rg[2] = {{0}};
    int a = SEND(DTM_SETSYSTEMTIME, GDT_VALID, &t), b = SEND(DTM_GETSYSTEMTIME, 0, &g);
    SAY("set %d get %d: %d-%d-%d", a, b, g.wYear, g.wMonth, g.wDay);
    a = SEND(DTM_SETRANGE, GDTR_MIN | GDTR_MAX, range);
    b = SEND(DTM_GETRANGE, 0, rg);
    SAY("range %d %x: %d %d", a, b, rg[0].wYear, rg[1].wYear);
    a = SEND(DTM_SETFORMATW, 0, L"yyyy XX dd");
    WCHAR text[64] = L"";
    paint();
    SendMessageW(control, WM_GETTEXT, 64, (LPARAM)text);
    SAY("format %d: %ls", a, text);
    DATETIMEPICKERINFO info = {sizeof info};
    SEND(DTM_GETDATETIMEPICKERINFO, 0, &info);
    SAY("info: check %d %d %d %d, state %x", RECT_OF(info.rcCheck), (int)info.stateCheck);
    SendMessageW(control, WM_KEYDOWN, VK_UP, 0);
    SAY("none %d, get %d", SEND(DTM_SETSYSTEMTIME, GDT_NONE, 0), SEND(DTM_GETSYSTEMTIME, 0, &g));
    end();

    make(MONTHCAL_CLASSW, L"", MCS_MULTISELECT | MCS_DAYSTATE, 250, 200);
    SYSTEMTIME today = {2024, 2, 0, 10}, two[2] = {{2024, 2, 0, 5}, {2024, 2, 0, 8}}, tg[2] = {{0}};
    SEND(MCM_SETTODAY, 0, &today);
    a = SEND(MCM_SETSELRANGE, 0, two);
    b = SEND(MCM_GETSELRANGE, 0, tg);
    SAY("range %d %d: %d-%d to %d-%d", a, b, tg[0].wMonth, tg[0].wDay, tg[1].wMonth, tg[1].wDay);
    a = SEND(MCM_GETTODAY, 0, &g);
    RECT r = {0};
    b = SEND(MCM_GETMINREQRECT, 0, &r);
    SAY("today %d: %d-%d, least size %d: %d %d", a, g.wMonth, g.wDay, b, r.right > 50, r.bottom > 50);
    a = SEND(MCM_GETMONTHRANGE, GMR_DAYSTATE, tg);
    SAY("months %d: from %d-%d to %d-%d", a, tg[0].wYear, tg[0].wMonth, tg[1].wYear, tg[1].wMonth);
    MCHITTESTINFO hit = {sizeof hit, {125, 110}};
    a = SEND(MCM_HITTEST, 0, &hit);
    SAY("hit %x %x: %d-%d", a, hit.uHit, hit.st.wMonth, hit.st.wDay);
    MONTHDAYSTATE days[3] = {1, 2, 4};
    SAY("day states %d", SEND(MCM_SETDAYSTATE, 3, days));
    press(125, 110);
    WCHAR name[64] = L"";
    MCGRIDINFO grid = {sizeof grid, MCGIP_CALENDAR, MCGIF_DATE | MCGIF_NAME | MCGIF_RECT};
    grid.pszName = name; grid.cchName = 64;
    a = SEND(MCM_GETCALENDARGRIDINFO, 0, &grid);
    SAY("grid %d: from %d-%d, %ls", a, grid.stStart.wYear, grid.stStart.wMonth, name);
    paint();
    end();
}

static void fields(void) {
    make(WC_COMBOBOXEXW, L"", CBS_DROPDOWN, 200, 150);
    COMBOBOXEXITEMW i = {CBEIF_TEXT | CBEIF_LPARAM | CBEIF_IMAGE | CBEIF_INDENT, -1, L"one", 0, 1, 0, 0, 2, 51};
    int a = SEND(CBEM_INSERTITEMW, 0, &i);
    i.pszText = LPSTR_TEXTCALLBACKW; i.lParam = 52;
    int b = SEND(CBEM_INSERTITEMW, 0, &i);
    COMBOBOXEXITEMA ia = {CBEIF_TEXT | CBEIF_LPARAM, 0, (char *)"ansi", 0, 0, 0, 0, 0, 53};
    SAY("items %d %d %d, count %d", a, b, SEND(CBEM_INSERTITEMA, 0, &ia), SEND(CB_GETCOUNT, 0, 0));
    for (int n = 0; n < 3; n++) {
        WCHAR text[64] = L"";
        COMBOBOXEXITEMW g = {CBEIF_TEXT | CBEIF_LPARAM | CBEIF_IMAGE | CBEIF_INDENT, n, text, 64};
        a = SEND(CBEM_GETITEMW, 0, &g);
        SAY("get %d: %ls data %d image %d indent %d", a, safe(g.pszText), (int)g.lParam, g.iImage, g.iIndent);
    }
    HWND combo = (HWND)LSEND(CBEM_GETCOMBOCONTROL, 0, 0), edit = (HWND)LSEND(CBEM_GETEDITCONTROL, 0, 0);
    a = SEND(CB_SETCURSEL, 1, 0);
    WCHAR text[64] = L"";
    GetWindowTextW(control, text, 64);
    COMBOBOXINFO ci = {sizeof ci};
    b = GetComboBoxInfo(combo, &ci);
    SAY("parts %d %d, select %d %ls, info %d %d data %d", combo != NULL, edit != NULL, a, text, b, ci.hwndCombo == combo, SEND(CB_GETITEMDATA, 1, 0));
    SAY("delete %d", SEND(CBEM_DELETEITEM, 0, 0));
    end();

    make(WC_IPADDRESSW, L"", 0, 150, 24);
    SEND(IPM_SETADDRESS, 0, MAKEIPADDRESS(192, 0, 2, 33));
    DWORD address = 0;
    a = SEND(IPM_GETADDRESS, 0, &address);
    SAY("address %d %x, blank %d, range %d", a, (int)address, SEND(IPM_ISBLANK, 0, 0), SEND(IPM_SETRANGE, 0, MAKEIPRANGE(10, 200)));
    SEND(IPM_CLEARADDRESS, 0, 0);
    SAY("blank %d", SEND(IPM_ISBLANK, 0, 0));
    end();

    make(HOTKEY_CLASSW, L"", 0, 100, 24);
    SEND(HKM_SETHOTKEY, MAKEWORD('K', HOTKEYF_CONTROL | HOTKEYF_ALT), 0);
    SAY("key %x", SEND(HKM_GETHOTKEY, 0, 0));
    paint();
    end();

    make(WC_PAGESCROLLERW, L"", PGS_VERT, 100, 100);
    HWND inner = CreateWindowExW(0, L"BUTTON", L"In", WS_CHILD | WS_VISIBLE, 0, 0, 100, 300, control, (HMENU)5, instance, NULL);
    SEND(PGM_SETCHILD, 0, inner);
    SEND(PGM_RECALCSIZE, 0, 0);
    SAY("button %d, state %d %d", SEND(PGM_GETBUTTONSIZE, 0, 0), SEND(PGM_GETBUTTONSTATE, 0, PGB_TOPORLEFT), SEND(PGM_GETBUTTONSTATE, 0, PGB_BOTTOMORRIGHT));
    SEND(PGM_SETPOS, 0, 40);
    SAY("position %d", SEND(PGM_GETPOS, 0, 0));
    press(50, 97);
    SAY("position %d", SEND(PGM_GETPOS, 0, 0));
    end();

    make(ANIMATE_CLASSW, L"", 0, 100, 50);
    SAY("open %d %d, playing %d", SEND(ACM_OPENW, 0, 0), SEND(ACM_OPENA, instance, MAKEINTRESOURCEA(9)), SEND(ACM_ISPLAYING, 0, 0));
    end();

    make(WC_LINK, L"See <a id=\"first\">this</a> and <a href=\"https://example.com/\">that</a>.", 0, 300, 30);
    for (int n = 0; n < 2; n++) {
        static LITEM l, set;
        l = (LITEM){LIF_ITEMINDEX | LIF_STATE | LIF_ITEMID | LIF_URL, n, 0, ~0u};
        a = SEND(LM_GETITEM, 0, &l);
        SAY("link %d: %x id %ls url %ls", a, l.state, l.szID, l.szUrl);
        set = (LITEM){LIF_ITEMINDEX | LIF_ITEMID, n};
        lstrcpyW(set.szID, L"renamed");
        SAY("set %d", SEND(LM_SETITEM, 0, &set));
    }
    paint();
    for (int x = 0; x < 200; x += 10) {
        static LHITTESTINFO hit;
        hit = (LHITTESTINFO){{x, 6}};
        if (SEND(LM_HITTEST, 0, &hit)) { SAY("hit %d %ls", hit.item.iLink, hit.item.szID); press(x, 6); break; }
    }
    end();
}

static LRESULT CALLBACK under(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    if (m == WM_APP) { SAY("  under %d with %d: %d %d", (int)id, (int)data, (int)w, (int)l); return 5 + DefSubclassProc(h, m, w, l); }
    return DefSubclassProc(h, m, w, l);
}
static int CALLBACK each(void *item, void *data) { SAY("  each %d with %d", *(int *)item, *(int *)data); return 1; }
static int CALLBACK compare(void *a, void *b, LPARAM l) { return l == 3 ? *(int *)a - *(int *)b : 0; }
static void others(void) {
    SAY("== subclasses and arrays");
    HWND h = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD, 0, 0, 10, 10, parent, NULL, instance, NULL);
    SAY("set %d %d", SetWindowSubclass(h, under, 1, 1001), SetWindowSubclass(h, under, 2, 1002));
    DWORD_PTR data = 0;
    SAY("sent %d, get %d", (int)SendMessageW(h, WM_APP, 3, -4), GetWindowSubclass(h, under, 1, &data));
    SAY("data %d, gone %d, sent %d", (int)data, RemoveWindowSubclass(h, under, 2), (int)SendMessageW(h, WM_APP, 5, 6));
    DestroyWindow(h);
    static int numbers[4] = {30, 10, 40, 20}, with = 7;
    HDPA d = DPA_Create(4);
    for (int i = 0; i < 4; i++) DPA_InsertPtr(d, i, &numbers[i]);
    BOOL sorted = DPA_Sort(d, compare, 3);
    DPA_EnumCallback(d, each, &with);
    int key = 40;
    SAY("sorted %d, found at %d", sorted, DPA_Search(d, &key, 0, compare, 3, DPAS_SORTED));
    DPA_Destroy(d);
    HDSA s = DSA_Create(sizeof(int), 4);
    for (int i = 0; i < 4; i++) DSA_InsertItem(s, i, &numbers[i]);
    SAY("third %d", *(int *)DSA_GetItemPtr(s, 2));
    DSA_DestroyCallback(s, each, &with);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    instance = GetModuleHandleW(NULL);
    INITCOMMONCONTROLSEX all = {sizeof all, 0xFFFF};
    SAY("classes %d", InitCommonControlsEx(&all));
    WNDCLASSW c = {0};
    c.lpfnWndProc = procedure; c.hInstance = instance; c.lpszClassName = L"Controls";
    RegisterClassW(&c);
    parent = CreateWindowExW(0, L"Controls", L"", WS_OVERLAPPEDWINDOW, 0, 0, 500, 400, NULL, NULL, instance, NULL);
    HDC screen = GetDC(NULL);
    paper = CreateCompatibleDC(screen);
    SelectObject(paper, CreateCompatibleBitmap(screen, 500, 400));
    ReleaseDC(NULL, screen);
    static void (*const parts[])(void) = {images, header, list, tree, tab, toolbar, rebar, status, tips, sliders, dates, fields, others};
    for (int i = 0; i < (int)(sizeof parts / sizeof *parts); i++) parts[i]();
    DestroyWindow(parent);
    SAY("drawn %d", drawn > 0);
    ExitProcess(0);
}
