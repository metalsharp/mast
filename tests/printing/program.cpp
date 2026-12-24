// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Printing with a made-up printer, see run.sh: what printers there are, their paper, documents of GDI's and in the printer's own
// language, and the dialogs, whose answers the test gives.

#include <windows.h>
#include <winspool.h>
#include <commdlg.h>
#include <stdio.h>
#include <vector>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("%d: FAILED: %s (error %lu)\n", __LINE__, #x, GetLastError()); failures++; } } while (0)
static const wchar_t NAME[] = L"Mast Test Printer", PDF[] = L"Microsoft Print to PDF";

static void draw(HDC dc, const wchar_t *text) {
    int dots = GetDeviceCaps(dc, LOGPIXELSY), w = GetDeviceCaps(dc, HORZRES), h = GetDeviceCaps(dc, VERTRES);
    HFONT font = CreateFontW(-MulDiv(36, dots, 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"), old = (HFONT)SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 0, 160));
    CHECK(TextOutW(dc, dots / 2, dots / 2, text, lstrlenW(text)));
    HPEN pen = CreatePen(PS_SOLID, dots / 20, RGB(200, 0, 0)), before = (HPEN)SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    CHECK(Rectangle(dc, dots / 10, dots / 10, w - dots / 10, h - dots / 10));
    RECT r = {dots, 2 * dots, 3 * dots, 3 * dots};
    HBRUSH green = CreateSolidBrush(RGB(0, 160, 0));
    FillRect(dc, &r, green);
    // An inch in MM_HIMETRIC, with y going up.
    int saved = SaveDC(dc);
    SetMapMode(dc, MM_HIMETRIC);
    POINT p[2] = {{0, 0}, {2540, -2540}};
    LPtoDP(dc, p, 2);
    CHECK(abs(p[1].x - p[0].x - dots) <= 1 && abs(p[1].y - p[0].y - dots) <= 1);
    RestoreDC(dc, saved);
    SelectObject(dc, before);
    SelectObject(dc, old);
    DeleteObject(green); DeleteObject(pen); DeleteObject(font);
}

static void printers() {
    DWORD need = 0, count = 0;
    CHECK(!EnumPrintersW(PRINTER_ENUM_LOCAL, NULL, 2, NULL, 0, &need, &count) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && need && !count);
    std::vector<BYTE> room(need);
    CHECK(EnumPrintersW(PRINTER_ENUM_LOCAL, NULL, 2, room.data(), need, &need, &count) && count == 2);
    PRINTER_INFO_2W *i = (PRINTER_INFO_2W *)room.data();
    CHECK(!lstrcmpW(i[0].pPrinterName, NAME) && !lstrcmpW(i[1].pPrinterName, PDF) && !lstrcmpW(i[1].pPortName, L"PORTPROMPT:"));
    CHECK(i[0].pDevMode && i[0].pDevMode->dmSize == sizeof(DEVMODEW) && !lstrcmpW(i[0].pDevMode->dmDeviceName, NAME));
    CHECK((i[0].Attributes & PRINTER_ATTRIBUTE_DEFAULT) && !(i[1].Attributes & PRINTER_ATTRIBUTE_DEFAULT) && !i[0].Status);
    CHECK(!EnumPrintersA(PRINTER_ENUM_LOCAL, NULL, 4, NULL, 0, &need, &count));
    room.assign(need, 0);
    CHECK(EnumPrintersA(PRINTER_ENUM_LOCAL, NULL, 4, room.data(), need, &need, &count) && count == 2);
    CHECK(!lstrcmpA(((PRINTER_INFO_4A *)room.data())[1].pPrinterName, "Microsoft Print to PDF"));
    CHECK(EnumPrintersW(PRINTER_ENUM_CONNECTIONS, NULL, 4, NULL, 0, &need, &count) && !count && !need);
    wchar_t name[64];
    DWORD size = 64;
    CHECK(GetDefaultPrinterW(name, &size) && !lstrcmpW(name, NAME) && size == sizeof(NAME) / 2);
    size = 3;
    CHECK(!GetDefaultPrinterW(name, &size) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && size == sizeof(NAME) / 2);
    HANDLE h = NULL;
    CHECK(!OpenPrinterW((LPWSTR)L"No such printer", &h, NULL) && GetLastError() == ERROR_INVALID_PRINTER_NAME);
    CHECK(OpenPrinterW((LPWSTR)NAME, &h, NULL) && h);
    CHECK(!GetPrinterW(h, 5, NULL, 0, &need) && need);
    room.assign(need, 0);
    CHECK(GetPrinterW(h, 5, room.data(), need, &need) && !lstrcmpW(((PRINTER_INFO_5W *)room.data())->pPrinterName, NAME));
    CHECK(!EnumFormsW(h, 1, NULL, 0, &need, &count) && need);
    room.assign(need, 0);
    CHECK(EnumFormsW(h, 1, room.data(), need, &need, &count) && count > 5);
    CHECK(!lstrcmpW(((FORM_INFO_1W *)room.data())[0].pName, L"Letter") && ((FORM_INFO_1W *)room.data())[0].Size.cx == 215900);

    LONG n = DocumentPropertiesW(NULL, h, (LPWSTR)NAME, NULL, NULL, 0);
    CHECK(n >= (LONG)sizeof(DEVMODEW));
    std::vector<BYTE> m(n);
    DEVMODEW *mode = (DEVMODEW *)m.data();
    CHECK(DocumentPropertiesW(NULL, h, (LPWSTR)NAME, mode, NULL, DM_OUT_BUFFER) == IDOK);
    mode->dmFields = DM_ORIENTATION | DM_PAPERSIZE;
    mode->dmOrientation = DMORIENT_LANDSCAPE;
    mode->dmPaperSize = DMPAPER_A5;
    CHECK(DocumentPropertiesW(NULL, h, (LPWSTR)NAME, mode, mode, DM_IN_BUFFER | DM_OUT_BUFFER) == IDOK);
    CHECK(mode->dmPaperWidth == 1480 && mode->dmPaperLength == 2100 && mode->dmOrientation == DMORIENT_LANDSCAPE && !lstrcmpW(mode->dmFormName, L"A5"));
    HDC dc = CreateDCW(NULL, NAME, NULL, mode);
    CHECK(dc && GetDeviceCaps(dc, TECHNOLOGY) == DT_RASPRINTER && GetDeviceCaps(dc, PHYSICALWIDTH) == 2480 && GetDeviceCaps(dc, PHYSICALHEIGHT) == 1748);
    CHECK(GetDeviceCaps(dc, PHYSICALOFFSETX) == 50 && GetDeviceCaps(dc, HORZRES) == 2380 && GetDeviceCaps(dc, LOGPIXELSX) == 300);
    CHECK(GetObjectType(dc) == OBJ_DC);
    RECT box;
    CHECK(GetClipBox(dc, &box) != ERROR && box.right == 2380);
    DeleteDC(dc);

    int papers = DeviceCapabilitiesW(NAME, L"", DC_PAPERS, NULL, NULL);
    std::vector<WORD> ids(papers);
    std::vector<wchar_t> names(64 * papers);
    CHECK(papers > 5 && DeviceCapabilitiesW(NAME, L"", DC_PAPERS, (LPWSTR)ids.data(), NULL) == papers && ids[0] == DMPAPER_LETTER);
    CHECK(DeviceCapabilitiesW(NAME, L"", DC_PAPERNAMES, names.data(), NULL) == papers && !lstrcmpW(&names[0], L"Letter"));
    CHECK(DeviceCapabilitiesW(NAME, L"", DC_COPIES, NULL, NULL) == 999 && DeviceCapabilitiesW(NAME, L"", DC_DUPLEX, NULL, NULL) == 1);
    CHECK(DeviceCapabilitiesW(L"No such printer", L"", DC_COPIES, NULL, NULL) == -1);

    // The printer's own language, straight through.
    DOC_INFO_1A raw = {(LPSTR)"A label", NULL, (LPSTR)"RAW"};
    DWORD wrote = 0;
    CHECK(!WritePrinter(h, (LPVOID)"x", 1, &wrote) && GetLastError() == ERROR_SPL_NO_STARTDOC);
    CHECK(StartDocPrinterA(h, 1, (LPBYTE)&raw) && StartPagePrinter(h));
    CHECK(WritePrinter(h, (LPVOID)"^XA^FDMast^XZ", 13, &wrote) && wrote == 13);
    CHECK(EndPagePrinter(h) && EndDocPrinter(h));
    CHECK(ClosePrinter(h) && !ClosePrinter(h));
}

static void documents() {
    HDC dc = CreateDCA("WINSPOOL", "Mast Test Printer", NULL, NULL);
    DOCINFOW doc = {sizeof(doc), L"Two pages"};
    CHECK(StartPage(dc) <= 0);
    CHECK(StartDocW(dc, &doc) > 0);
    CHECK(StartPage(dc) > 0);
    draw(dc, L"The first page");
    CHECK(EndPage(dc) > 0);
    CHECK(StartPage(dc) > 0);
    draw(dc, L"The second page");
    CHECK(GetPixel(dc, 350, 650) == RGB(0, 160, 0) && GetPixel(dc, 5, 5) == RGB(255, 255, 255));
    CHECK(EndPage(dc) > 0);
    CHECK(EndDoc(dc) > 0);
    CHECK(StartDocW(dc, &doc) > 0 && StartPage(dc) > 0 && AbortDoc(dc) > 0 && EndDoc(dc) <= 0);
    CHECK(DeleteDC(dc));
    // To a file, and then through the panel that asks where to.
    dc = CreateDCW(L"WINSPOOL", PDF, NULL, NULL);
    CHECK(dc && GetDeviceCaps(dc, PHYSICALOFFSETX) == 0 && GetDeviceCaps(dc, HORZRES) == GetDeviceCaps(dc, PHYSICALWIDTH));
    doc.lpszOutput = L"named.pdf";
    CHECK(StartDocW(dc, &doc) > 0 && StartPage(dc) > 0);
    draw(dc, L"A file");
    CHECK(EndPage(dc) > 0 && EndDoc(dc) > 0);
    CHECK(GetFileAttributesW(L"named.pdf") != INVALID_FILE_ATTRIBUTES);
    doc.lpszOutput = NULL;
    CHECK(StartDocW(dc, &doc) > 0 && StartPage(dc) > 0 && EndPage(dc) > 0 && EndDoc(dc) > 0);
    CHECK(DeleteDC(dc));
    CHECK(!CreateDCW(L"WINSPOOL", L"No such printer", NULL, NULL));
    dc = CreateDCW(L"DISPLAY", NULL, NULL, NULL);
    CHECK(dc && GetDeviceCaps(dc, TECHNOLOGY) == DT_RASDISPLAY && GetDeviceCaps(dc, LOGPIXELSX) == 96);
    DeleteDC(dc);
}

static void dialogs(bool cancel) {
    PRINTDLGW pd = {sizeof(pd)};
    pd.Flags = PD_RETURNDEFAULT | PD_RETURNDC;
    CHECK(PrintDlgW(&pd) && pd.hDC && pd.hDevMode && pd.hDevNames);
    DEVNAMES *names = (DEVNAMES *)GlobalLock(pd.hDevNames);
    CHECK(names && !lstrcmpW((wchar_t *)names + names->wDeviceOffset, NAME) && !lstrcmpW((wchar_t *)names + names->wDriverOffset, L"winspool") && names->wDefault == DN_DEFAULTPRN);
    GlobalUnlock(pd.hDevNames);
    DeleteDC(pd.hDC);
    pd.hDC = NULL;
    // Asked: 2 copies of the pages 2 to 9, of which there are 5, on A4 across.
    pd.Flags = PD_RETURNDC | PD_COLLATE;
    pd.nMinPage = 1; pd.nMaxPage = 5; pd.nCopies = 1;
    BOOL good = PrintDlgW(&pd);
    if (cancel) {
        CHECK(!good && !CommDlgExtendedError() && !pd.hDC);
        PRINTDLGEXW ex = {sizeof(ex)};
        ex.dwResultAction = 7;
        ex.Flags = PD_NOPAGENUMS;
        ex.nStartPage = START_PAGE_GENERAL;
        CHECK(PrintDlgExW(&ex) == S_OK && ex.dwResultAction == PD_RESULT_CANCEL);
        return;
    }
    CHECK(good && pd.hDC && pd.nCopies == 2 && (pd.Flags & PD_PAGENUMS) && pd.nFromPage == 2 && pd.nToPage == 5);
    DEVMODEW *mode = (DEVMODEW *)GlobalLock(pd.hDevMode);
    CHECK(mode && mode->dmPaperSize == DMPAPER_A4 && mode->dmOrientation == DMORIENT_LANDSCAPE && mode->dmCopies == 1);
    GlobalUnlock(pd.hDevMode);
    CHECK(GetDeviceCaps(pd.hDC, PHYSICALWIDTH) == 3508);
    DeleteDC(pd.hDC);
    PRINTPAGERANGE ranges[4] = {};
    PRINTDLGEXW ex = {sizeof(ex)};
    ex.Flags = PD_RETURNDC | PD_USEDEVMODECOPIESANDCOLLATE;
    ex.nMaxPageRanges = 4; ex.lpPageRanges = ranges; ex.nMinPage = 1; ex.nMaxPage = 20; ex.nStartPage = START_PAGE_GENERAL;
    CHECK(PrintDlgExW(&ex) == S_OK && ex.dwResultAction == PD_RESULT_PRINT && ex.hDC && ex.nPageRanges == 1 && ranges[0].nFromPage == 2 && ranges[0].nToPage == 9);
    CHECK(ex.nCopies == 1);
    mode = (DEVMODEW *)GlobalLock(ex.hDevMode);
    CHECK(mode && mode->dmCopies == 2);
    GlobalUnlock(ex.hDevMode);
    DeleteDC(ex.hDC);
    PAGESETUPDLGW ps = {sizeof(ps)};
    ps.hDevMode = pd.hDevMode; ps.hDevNames = pd.hDevNames;
    ps.Flags = PSD_INHUNDREDTHSOFMILLIMETERS | PSD_MARGINS;
    SetRect(&ps.rtMargin, 1000, 2000, 1500, 2500);
    CHECK(PageSetupDlgW(&ps) && ps.ptPaperSize.x == 29700 && ps.ptPaperSize.y == 21000 && ps.rtMargin.top == 2000 && ps.rtMargin.right == 1500);
    PRINTDLGA a = {sizeof(a)};
    a.Flags = PD_RETURNDEFAULT;
    CHECK(PrintDlgA(&a));
    DEVMODEA *am = (DEVMODEA *)GlobalLock(a.hDevMode);
    CHECK(am && !lstrcmpA((char *)am->dmDeviceName, "Mast Test Printer") && am->dmSize == sizeof(DEVMODEA));
    GlobalUnlock(a.hDevMode);
}

int main(int count, char **) {
    if (count > 1) dialogs(true);
    else { printers(); documents(); dialogs(false); }
    printf("printing: %d failures\n", failures);
    return failures != 0;
}
