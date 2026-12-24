// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// fonts FOLDER: CoreText reads every font of the folder, and those that stand in for a font of Windows by width have its
// widths. Where the Mac has the font itself, it is the measure; else a few widths that are known for it from the
// widths that PDF files have in them.
#include <CoreText/CoreText.h>
#include <math.h>
#include <stdio.h>

static int bad;
static CTFontRef from_file(const char *folder, const char *name) {
  char path[2048]; snprintf(path, sizeof path, "%s/%s.ttf", folder, name);
  CFURLRef u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), 0);
  CFArrayRef a = CTFontManagerCreateFontDescriptorsFromURL(u); CFRelease(u);
  if (!a || !CFArrayGetCount(a)) return NULL;
  return CTFontCreateWithFontDescriptor(CFArrayGetValueAtIndex(a, 0), 1000, NULL);
}
static double width(CTFontRef f, UniChar c) { CGGlyph g; CGSize s; if (!CTFontGetGlyphsForCharacters(f, &c, &g, 1)) return -1; CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &s, 1); return s.width; }
static CTFontRef open_font(const char *folder, const char *name) {
  CTFontRef f = from_file(folder, name);
  if (!f) { bad = 1; printf("  FAILED: CoreText can't read %s\n", name); }
  return f;
}
static void same(const char *folder, const char *name, const char *mac, int claimed) { // against a font of the Mac's
  CTFontRef a = open_font(folder, name), b = from_file("/System/Library/Fonts/Supplemental", mac);
  if (!a) return;
  if (!b) { printf("  %-28s this Mac has no %s to compare\n", name, mac); return; }
  int all = 0, differ = 0; double most = 0;
  for (UniChar c = 32; c < 0x250; c++) { if (c > 126 && c < 160) continue; double x = width(a, c), y = width(b, c); if (x < 0 || y < 0) continue; all++; double d = fabs(x - y); if (d > 1.5) { differ++; if (claimed) printf("    U+%04X: %.0f, not %.0f\n", c, x, y); } if (d > most) most = d; }
  printf("  %-28s %-22s %d of %d characters as wide, most apart %.0f/1000\n", name, mac, all - differ, all, most);
  if (claimed && differ * 50 > all) bad = 1, printf("  FAILED: not the same widths\n");
}
static void known(const char *folder, const char *name, const char *target, const char *text, const int *w) {
  CTFontRef a = open_font(folder, name); if (!a) return;
  int ok = 1; for (int i = 0; text[i]; i++) if (fabs(width(a, text[i]) - w[i]) > 1) ok = 0, printf("  FAILED: %s: %c is %.0f wide, not %d\n", name, text[i], width(a, text[i]), w[i]);
  if (ok) printf("  %-28s %-22s the %zu widths known for it\n", name, target, strlen(text)); else bad = 1;
}

int main(int argc, char **argv) {
  const char *d = argv[1];
  static const char *const liberation[3][2] = {{"Sans", "Arial"}, {"Serif", "Times New Roman"}, {"Mono", "Courier New"}}, *const face[4][2] = {{"Regular", ""}, {"Bold", " Bold"}, {"Italic", " Italic"}, {"BoldItalic", " Bold Italic"}};
  for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { char a[64], b[64]; snprintf(a, 64, "Liberation%s-%s", liberation[i][0], face[j][0]); snprintf(b, 64, "%s%s", liberation[i][1], face[j][1]); same(d, a, b, 1); }
  known(d, "Carlito-Regular", "Calibri", " .0AMWami", (int[]){226, 252, 507, 579, 855, 890, 479, 799, 229});
  known(d, "Caladea-Regular", "Cambria", " .0AMWami", (int[]){220, 205, 554, 623, 815, 921, 488, 832, 278});
  known(d, "selawk", "Segoe UI", " .0AMWami", (int[]){274, 217, 539, 645, 898, 934, 509, 861, 242});
  known(d, "Inconsolata-SemiExpanded", "Consolas", " .0AMWami", (int[]){550, 550, 550, 550, 550, 550, 550, 550, 550});
  known(d, "Inconsolata-SemiExpandedBold", "Consolas Bold", " .0AMWami", (int[]){550, 550, 550, 550, 550, 550, 550, 550, 550});
  same(d, "DejaVuSans", "Verdana", 0); same(d, "DejaVuSans", "Tahoma", 0);
  static const char *const rest[] = {"Carlito-Bold", "Carlito-Italic", "Carlito-BoldItalic", "Caladea-Bold", "Caladea-Italic", "Caladea-BoldItalic", "selawkb", "selawkl", "selawksb", "selawksl", "DejaVuSans-Bold", "DejaVuSans-Oblique", "DejaVuSans-BoldOblique", "NotoSansSymbols2-Regular"};
  int read = 0; for (size_t i = 0; i < sizeof rest / sizeof *rest; i++) read += !!open_font(d, rest[i]);
  CTFontRef s = open_font(d, "NotoSansSymbols2-Regular"); if (s && width(s, 0x2713) <= 0) bad = 1, printf("  FAILED: no check mark in the symbols\n");
  printf("  %d other fonts read\n", read);
  return bad;
}
