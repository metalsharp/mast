// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What X11 itself draws: rectangles, lines, arcs, polygons, pictures and text, into memory. All shapes become rows of pixels, and
// those go through the GC's clip, pattern, function and planes in one place. Text is drawn with the Mac's fonts.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "x11.h"

// == Drawables ==

static uint32_t all_bits(int depth) { return depth >= 32 ? ~0u : (1u << depth) - 1; }

void drawable_make(struct drawable *d, int width, int height, int depth) {
    uint32_t *bits = calloc((size_t)width * (size_t)height, 4);
    if (!bits) abort();
    int w = width < d->width ? width : d->width, h = height < d->height ? height : d->height;
    for (int y = 0; d->bits && y < h; y++) memcpy(bits + (size_t)y * (size_t)width, d->bits + (size_t)y * (size_t)d->width, (size_t)w * 4);
    free(d->bits);
    d->bits = bits, d->width = width, d->height = height, d->depth = depth;
}
void drawable_free(struct drawable *d) { free(d->bits); d->bits = NULL; }

static uint32_t *at(const struct drawable *d, int x, int y) { return d->bits + (size_t)y * (size_t)d->width + x; }
static int cut(int *x, int *y, int *width, int *height, int w, int h) {
    if (*x < 0) *width += *x, *x = 0;
    if (*y < 0) *height += *y, *y = 0;
    if (*width > w - *x) *width = w - *x;
    if (*height > h - *y) *height = h - *y;
    return *width > 0 && *height > 0;
}

void clear(struct window *w, int x, int y, int width, int height) {
    if (w->input_only || !w->d.bits || !cut(&x, &y, &width, &height, w->d.width, w->d.height)) return;
    // The parent's background goes on in a window that has it.
    struct window *of = w;
    int dx = 0, dy = 0;
    while (of->parent_background && of->parent && of->parent->d.depth == w->d.depth) dx += of->x + of->border, dy += of->y + of->border, of = of->parent;
    const struct drawable *p = of->background_pixmap;
    // Without a background it keeps what it has.
    if (!p && !of->has_background) return;
    for (int j = y; j < y + height; j++) {
        uint32_t *to = at(&w->d, x, j);
        if (p) for (int i = 0; i < width; i++) to[i] = *at(p, (x + i + dx) % p->width, (j + dy) % p->height);
        else for (int i = 0; i < width; i++) to[i] = of->background;
    }
    damaged(w);
}

static void compose(struct window *w, uint32_t *to, int width, int height, int x, int y, CGRect clip, bool frames) {
    if (w->input_only) return;
    CGRect mine = CGRectIntersection(clip, CGRectMake(x, y, w->d.width, w->d.height));
    if (w->border && w->parent != root && w != root) {
        CGRect edge = CGRectIntersection(clip, CGRectMake(x - w->border, y - w->border, w->d.width + 2 * w->border, w->d.height + 2 * w->border));
        for (int j = (int)CGRectGetMinY(edge); !CGRectIsEmpty(edge) && j < (int)CGRectGetMaxY(edge); j++)
            for (int i = (int)CGRectGetMinX(edge); i < (int)CGRectGetMaxX(edge); i++) to[(size_t)j * (size_t)width + (size_t)i] = w->border_pixel | 0xFF000000;
    }
    if (CGRectIsEmpty(mine)) return;
    int x1 = (int)CGRectGetMinX(mine), x2 = (int)CGRectGetMaxX(mine), y1 = (int)CGRectGetMinY(mine), y2 = (int)CGRectGetMaxY(mine);
    IOSurfaceRef frame = frames && w->frames ? ui_frame_of(w->frames) : NULL;
    for (int j = y1; j < y2 && !frame; j++) {
        uint32_t *line = to + (size_t)j * (size_t)width;
        const uint32_t *from = at(&w->d, 0, j - y);
        if (w->d.depth == 32) memcpy(line + x1, from + (x1 - x), (size_t)(x2 - x1) * 4);
        else for (int i = x1; i < x2; i++) line[i] = from[i - x] | 0xFF000000;
    }
    if (frame) {
        IOSurfaceLock(frame, kIOSurfaceLockReadOnly, NULL);
        const uint8_t *from = IOSurfaceGetBaseAddress(frame);
        size_t row = IOSurfaceGetBytesPerRow(frame), fw = IOSurfaceGetWidth(frame), fh = IOSurfaceGetHeight(frame);
        uint32_t kind = IOSurfaceGetPixelFormat(frame);
        for (int j = y1; j < y2; j++) for (int i = x1; i < x2; i++) {
            uint32_t v;
            memcpy(&v, from + (size_t)(j - y) * fh / (size_t)w->d.height * row + (size_t)(i - x) * fw / (size_t)w->d.width * (kind == 'RGhA' ? 8 : 4), 4);
            // 10 bits of each color: the upper 8 of them.
            if (kind == 'b3a8') v = (v & 0x3FF) >> 2 << 16 | (v >> 12 & 0xFF) << 8 | (v >> 22 & 0xFF);
            if (kind == 'l10r') v = (v >> 22 & 0xFF) << 16 | (v >> 12 & 0xFF) << 8 | (v >> 2 & 0xFF);
            to[(size_t)j * (size_t)width + (size_t)i] = v | 0xFF000000;
        }
        IOSurfaceUnlock(frame, kIOSurfaceLockReadOnly, NULL);
        CFRelease(frame);
    }
    for (struct window *c = w->bottom; c; c = c->above) if (c->mapped) compose(c, to, width, height, x + c->x + c->border, y + c->y + c->border, mine, frames);
}
uint32_t *seen(struct window *w, bool frames) {
    uint32_t *all = calloc((size_t)w->d.width * (size_t)w->d.height, 4);
    if (all) compose(w, all, w->d.width, w->d.height, 0, 0, CGRectMake(0, 0, w->d.width, w->d.height), frames);
    return all;
}

void show(struct window *w) {
    w->dirty = false;
    if (w->input_only || !w->visible) return;
    IOSurfaceRef free_one = NULL;
    for (int i = 0; i < 3 && !free_one; i++) {
        IOSurfaceRef *p = &w->pictures[i];
        if (*p && ((int)IOSurfaceGetWidth(*p) != w->d.width || (int)IOSurfaceGetHeight(*p) != w->d.height)) { CFRelease(*p); *p = NULL; }
        if (*p && IOSurfaceIsInUse(*p)) continue;
        if (!*p) {
            const void *keys[] = {kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement, kIOSurfacePixelFormat};
            int numbers[] = {w->d.width, w->d.height, 4, 'BGRA'};
            const void *values[4];
            for (int k = 0; k < 4; k++) values[k] = CFNumberCreate(NULL, kCFNumberIntType, &numbers[k]);
            CFDictionaryRef how = CFDictionaryCreate(NULL, keys, values, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            *p = IOSurfaceCreate(how);
            CFRelease(how);
            for (int k = 0; k < 4; k++) CFRelease(values[k]);
            if (!*p) return;
        }
        free_one = *p;
    }
    // All three are on their way: the next turn has a free one.
    if (!free_one) { w->dirty = true; return; }
    uint32_t *all = seen(w, false);
    if (!all) return;
    IOSurfaceLock(free_one, 0, NULL);
    for (int y = 0; y < w->d.height; y++)
        memcpy((char *)IOSurfaceGetBaseAddress(free_one) + (size_t)y * IOSurfaceGetBytesPerRow(free_one), all + (size_t)y * (size_t)w->d.width, (size_t)w->d.width * 4);
    IOSurfaceUnlock(free_one, 0, NULL);
    free(all);
    ui_picture(w->d.thing.id, free_one);
}

// == Rows of pixels ==

bool inside(const struct within *w, int x, int y) {
    if (x < w->x1 || y < w->y1 || x >= w->x2 || y >= w->y2) return false;
    if (w->mask) {
        int mx = x - w->dx, my = y - w->dy;
        return mx >= 0 && my >= 0 && mx < w->mask->width && my < w->mask->height && *at(w->mask, mx, my) & 1;
    }
    if (w->count < 0) return true;
    for (int i = 0; i < w->count; i++) if (CGRectContainsPoint(w->clip[i], CGPointMake(x - w->dx, y - w->dy))) return true;
    return false;
}

static uint32_t mix(int function, uint32_t s, uint32_t d) {
    switch (function) {
    case 0: return 0;
    case 1: return s & d;
    case 2: return s & ~d;
    case 3: return s;
    case 4: return ~s & d;
    case 5: return d;
    case 6: return s ^ d;
    case 7: return s | d;
    case 8: return ~(s | d);
    case 9: return ~(s ^ d);
    case 10: return ~d;
    case 11: return s | ~d;
    case 12: return ~s;
    case 13: return ~s | d;
    case 14: return ~(s & d);
    default: return ~0u;
    }
}

struct pen { struct drawable *d; const struct gc *g; struct within in; bool simple; const struct drawable *tile, *stipple; uint32_t planes; };
static struct pen pen(struct drawable *d, const struct gc *g) {
    struct pen p = {d, g, {0, 0, d->width, d->height, g->clipped ? g->clips : -1, g->clip_x, g->clip_y, g->clip, g->mask}};
    p.planes = g->planes & all_bits(d->depth);
    p.simple = !p.in.mask && p.in.count < 0 && g->function == 3 && p.planes == all_bits(d->depth) && (!g->fill_style || (g->fill_style == 1 && !g->tile) || (g->fill_style > 1 && !g->stipple));
    if (g->fill_style == 1) p.tile = g->tile;
    if (g->fill_style > 1) p.stipple = g->stipple;
    return p;
}
static int modulo(int a, int b) { int r = a % b; return r < 0 ? r + b : r; }
static void dot(const struct pen *p, int x, int y, uint32_t v) {
    if (!inside(&p->in, x, y)) return;
    uint32_t *to = at(p->d, x, y);
    *to = (mix(p->g->function, v, *to) & p->planes) | (*to & ~p->planes);
}
static void row(const struct pen *p, int x, int y, int n) {
    if (y < 0 || y >= p->d->height) return;
    if (x < 0) n += x, x = 0;
    if (n > p->d->width - x) n = p->d->width - x;
    if (n <= 0) return;
    const struct gc *g = p->g;
    if (p->simple) {
        uint32_t *to = at(p->d, x, y), v = g->foreground & p->planes;
        for (int i = 0; i < n; i++) to[i] = v;
        return;
    }
    for (int i = x; i < x + n; i++) {
        uint32_t v = g->foreground;
        if (p->tile) v = *at(p->tile, modulo(i - g->tile_x, p->tile->width), modulo(y - g->tile_y, p->tile->height));
        if (p->stipple && !(*at(p->stipple, modulo(i - g->tile_x, p->stipple->width), modulo(y - g->tile_y, p->stipple->height)) & 1)) {
            if (g->fill_style == 2) continue;
            v = g->background;
        }
        dot(p, i, y, v);
    }
}
static void box(const struct pen *p, int x, int y, int width, int height) { for (int j = 0; j < height; j++) row(p, x, y + j, width); }

typedef struct { double x, y; } Spot;
static int by_number(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
// A pixel is inside if its middle is, as X11 has it.
static void polygon(const struct pen *p, const Spot *all, size_t n, bool winding) {
    if (n < 3) return;
    double top = INFINITY, bottom = -INFINITY;
    for (size_t i = 0; i < n; i++) top = fmin(top, all[i].y), bottom = fmax(bottom, all[i].y);
    int y1 = (int)fmax(0, floor(top)), y2 = (int)fmin(p->d->height - 1, ceil(bottom));
    struct { double x; int way; } *hits = malloc(n * sizeof *hits);
    for (int y = y1; y <= y2; y++) {
        double middle = y + .5;
        size_t count = 0;
        for (size_t i = 0; i < n; i++) {
            Spot a = all[i], b = all[(i + 1) % n];
            if ((a.y <= middle) == (b.y <= middle)) continue;
            hits[count].x = a.x + (middle - a.y) * (b.x - a.x) / (b.y - a.y);
            hits[count++].way = a.y < b.y ? 1 : -1;
        }
        qsort(hits, count, sizeof *hits, by_number);
        int around = 0;
        for (size_t i = 0; i + 1 < count; i++) {
            around += winding ? hits[i].way : 1;
            if (winding ? !around : !(around & 1)) continue;
            int from = (int)ceil(hits[i].x - .5), to = (int)ceil(hits[i + 1].x - .5);
            row(p, from, y, to - from);
        }
    }
    free(hits);
}
// How far along its dashes a line is: whether there is ink, and in which color.
struct dash { const struct gc *g; double along; };
static bool ink(struct dash *d, uint32_t *color) {
    const struct gc *g = d->g;
    if (!g->line_style || !g->dash_count) { *color = g->foreground; return true; }
    int total = 0;
    for (int i = 0; i < g->dash_count; i++) total += g->dashes[i];
    double a = fmod(d->along + g->dash_offset, total * 2);
    int i = 0;
    for (; a >= g->dashes[i % g->dash_count]; i++) a -= g->dashes[i % g->dash_count];
    *color = i & 1 ? g->background : g->foreground;
    return !(i & 1) || g->line_style == 2;
}
static void thin(const struct pen *p, int x1, int y1, int x2, int y2, bool last, struct dash *d) {
    int dx = abs(x2 - x1), dy = abs(y2 - y1), sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, e = dx - dy;
    for (int x = x1, y = y1, left = 40000;; left--) {
        bool end = (x == x2 && y == y2) || !left;
        uint32_t color;
        if ((!end || last) && ink(d, &color)) { if (p->tile || p->stipple) row(p, x, y, 1); else dot(p, x, y, color); }
        d->along++;
        if (end) return;
        int e2 = 2 * e;
        if (e2 > -dy) e -= dy, x += sx;
        if (e2 < dx) e += dx, y += sy;
    }
}
static size_t arc_points(Spot *out, double x, double y, double width, double height, int from, int extent) {
    if (extent > 360 * 64) extent = 360 * 64;
    if (extent < -360 * 64) extent = -360 * 64;
    int n = 8 + (int)fmin(200, (width + height) / 4);
    for (int i = 0; i <= n; i++) {
        double a = (from + (double)extent * i / n) / 64 * M_PI / 180;
        out[i] = (Spot){x + width / 2 + cos(a) * width / 2, y + height / 2 - sin(a) * height / 2};
    }
    return (size_t)n + 1;
}
// Lines with a width: a rectangle for each, and round where two meet. The function applies once for each of them.
static void lines(const struct pen *p, const Spot *all, size_t n, bool closed) {
    const struct gc *g = p->g;
    struct dash d = {g, 0};
    if (g->line_width <= 1) {
        for (size_t i = 0; i + 1 < n; i++)
            thin(p, (int)lrint(all[i].x), (int)lrint(all[i].y), (int)lrint(all[i + 1].x), (int)lrint(all[i + 1].y), i + 2 == n && g->cap && !closed, &d);
        return;
    }
    double half = g->line_width / 2.0;
    struct gc color = *g;
    struct pen q = *p;
    q.g = &color;
    for (size_t i = 0; i + 1 < n; i++) {
        Spot a = all[i], b = all[i + 1];
        double length = hypot(b.x - a.x, b.y - a.y);
        if (!length) continue;
        double ux = (b.x - a.x) / length, uy = (b.y - a.y) / length;
        for (double from = 0; from < length;) {
            uint32_t c;
            bool is = ink(&d, &c);
            double to = length;
            if (g->line_style) for (to = from + 1, d.along++; to < length; to++, d.along++) { uint32_t c2; if (ink(&d, &c2) != is || c2 != c) break; }
            to = fmin(to, length);
            double before = from == 0 && i == 0 && g->cap == 3 && !closed ? half : 0, after = to == length && i + 2 == n && g->cap == 3 && !closed ? half : 0;
            color.foreground = c;
            if (is) {
                // The middle of a pixel is half a pixel from its corner.
                double x1 = a.x + ux * (from - before) + .5, y1 = a.y + uy * (from - before) + .5, x2 = a.x + ux * (to + after) + .5, y2 = a.y + uy * (to + after) + .5;
                Spot r[4] = {{x1 - uy * half, y1 + ux * half}, {x2 - uy * half, y2 + ux * half}, {x2 + uy * half, y2 - ux * half}, {x1 + uy * half, y1 - ux * half}};
                polygon(&q, r, 4, true);
            }
            from = to;
        }
        bool joint = i + 2 < n || closed;
        if (g->function == 3 && !g->line_style && (joint || g->cap == 2 || (!i && g->cap == 2))) {
            Spot round[220];
            if (joint || g->cap == 2) polygon(p, round, arc_points(round, b.x + .5 - half, b.y + .5 - half, g->line_width, g->line_width, 0, 360 * 64), true);
            if (!i && g->cap == 2) polygon(p, round, arc_points(round, a.x + .5 - half, a.y + .5 - half, g->line_width, g->line_width, 0, 360 * 64), true);
        }
    }
}

// == Text ==

struct font {
    struct thing thing;
    CTFontRef font;
    int ascent, descent, width;
    bool cursors;
    struct { int advance, left, right, ascent, descent; uint8_t *mask; } glyphs[256];      // the mask is right - left wide
};
static struct font *font_of(uint32_t id) {
    struct font *f = thing(id, FONT);
    if (f) return f;
    struct gc *g = thing(id, GC);
    return g ? thing(g->font, FONT) : NULL;
}
// A name as "fixed", "9x15" or -maker-family-weight-slant-width-style-pixels-points-…: its family, size and looks.
static bool font_open(struct font *f, const char *name, size_t size) {
    char all[256], *field[15] = {0};
    if (size >= sizeof all) return false;
    memcpy(all, name, size), all[size] = 0;
    if (!strcasecmp(all, "cursor")) f->cursors = true;
    const char *family = "Menlo";
    int pixels = 13, cell = 0, high = 0;
    bool bold = false, slanted = false;
    if (*all == '-') {
        int n = 0;
        for (char *p = all; p && n < 15; p = strchr(p, '-')) *p++ = 0, field[n++] = p;
        if (n < 14) for (int i = n; i < 15; i++) field[i] = (char *)"*";
        static const struct { const char *of, *is; } known[] = {{"helvetica", "Helvetica"}, {"arial", "Arial"}, {"times", "Times New Roman"}, {"courier", "Courier New"},
            {"new century schoolbook", "Times New Roman"}, {"lucida", "Lucida Grande"}, {"dejavu sans", "Helvetica"}, {"*", "Helvetica"}};
        for (size_t i = 0; i < sizeof known / sizeof *known; i++) if (field[1] && !strcasecmp(field[1], known[i].of)) family = known[i].is;
        if (field[10] && (*field[10] == 'c' || *field[10] == 'm')) family = "Menlo";
        bold = field[2] && !strncasecmp(field[2], "bold", 4);
        slanted = field[3] && (*field[3] == 'i' || *field[3] == 'o');
        if (atoi(field[6]) > 0) pixels = atoi(field[6]);
        else if (field[7] && atoi(field[7]) > 0) pixels = (atoi(field[7]) * 96 + 360) / 720;
    } else if (sscanf(all, "%dx%d", &cell, &high) == 2 && cell > 3 && cell < 64 && high > 5 && high < 100) {
        bold = strstr(all, "bold") != NULL;
        pixels = high;
    } else if (!strcasecmp(all, "variable")) family = "Helvetica";
    else if (strcasecmp(all, "fixed") && !f->cursors) return false;
    else cell = 6, high = 13;
    // The size is that of a line, so the letters are smaller. One with a cell has the width of that.
    double points = cell ? cell / 0.602 : pixels / 1.17;
    CFStringRef called = CFStringCreateWithCString(NULL, family, kCFStringEncodingUTF8);
    CTFontRef plain = CTFontCreateWithName(called, points, NULL);
    CFRelease(called);
    CTFontSymbolicTraits traits = (bold ? kCTFontTraitBold : 0) | (slanted ? kCTFontTraitItalic : 0);
    f->font = traits ? CTFontCreateCopyWithSymbolicTraits(plain, points, NULL, traits, traits) : NULL;
    if (f->font) CFRelease(plain); else f->font = plain;
    f->ascent = (int)ceil(CTFontGetAscent(f->font)), f->descent = (int)ceil(CTFontGetDescent(f->font));
    if (high) { f->descent = high / 5 ? high / 5 : 1; f->ascent = high - f->descent; }
    for (int c = 0; c < 256; c++) {
        UniChar u = (UniChar)c;
        CGGlyph glyph = 0;
        if (c < 32 || (c >= 127 && c < 160) || !CTFontGetGlyphsForCharacters(f->font, &u, &glyph, 1)) { if (cell) f->glyphs[c].advance = cell; continue; }
        CGSize advance;
        CTFontGetAdvancesForGlyphs(f->font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        CGRect bounds = CTFontGetBoundingRectsForGlyphs(f->font, kCTFontOrientationHorizontal, &glyph, NULL, 1);
        f->glyphs[c].advance = cell ? cell : (int)lrint(advance.width);
        if (f->glyphs[c].advance > f->width) f->width = f->glyphs[c].advance;
        if (CGRectIsEmpty(bounds)) continue;
        int left = (int)floor(CGRectGetMinX(bounds)), right = (int)ceil(CGRectGetMaxX(bounds)) + 1, up = (int)ceil(CGRectGetMaxY(bounds)) + 1, down = -(int)floor(CGRectGetMinY(bounds));
        if (down < 0) down = 0;
        size_t w = (size_t)(right - left), h = (size_t)(up + down);
        uint8_t *mask = calloc(w, h);
        CGContextRef g = CGBitmapContextCreate(mask, w, h, 8, w, NULL, (CGBitmapInfo)kCGImageAlphaOnly);
        CTFontDrawGlyphs(f->font, &glyph, &(CGPoint){-left, down}, 1, g);
        CGContextRelease(g);
        f->glyphs[c].left = left, f->glyphs[c].right = right, f->glyphs[c].ascent = up, f->glyphs[c].descent = down, f->glyphs[c].mask = mask;
    }
    return true;
}
static int text_width(const struct font *f, const uint8_t *s, size_t n, int bytes) {
    int all = 0;
    for (size_t i = 0; i < n; i++, s += bytes) all += f->glyphs[bytes == 2 && s[0] ? 0 : s[bytes - 1]].advance;
    return all;
}
static uint32_t blend(uint32_t under, uint32_t over, uint32_t a) {
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) out |= ((under >> s & 0xFF) * (255 - a) + (over >> s & 0xFF) * a + 127) / 255 << s;
    return out;
}
static int text(const struct pen *p, const struct font *f, int x, int y, const uint8_t *s, size_t n, int bytes) {
    for (size_t i = 0; i < n; i++, s += bytes) {
        int c = bytes == 2 && s[0] ? 0 : s[bytes - 1], w = f->glyphs[c].right - f->glyphs[c].left, h = f->glyphs[c].ascent + f->glyphs[c].descent;
        for (int j = 0; f->glyphs[c].mask && j < h; j++) for (int k = 0; k < w; k++) {
            uint32_t a = f->glyphs[c].mask[j * w + k];
            if (!a) continue;
            int tx = x + f->glyphs[c].left + k, ty = y - f->glyphs[c].ascent + j;
            // Soft edges where that means something.
            if (p->g->function == 3 && p->d->depth >= 24 && !p->g->fill_style) { if (inside(&p->in, tx, ty)) { uint32_t *to = at(p->d, tx, ty); *to = blend(*to, p->g->foreground | (p->d->depth == 32 ? p->g->foreground & 0xFF000000 : 0), a); } }
            else if (a >= 128) row(p, tx, ty, 1);
        }
        x += f->glyphs[c].advance;
    }
    return x;
}
static void put_char(uint8_t *to, const struct font *f, int c) {
    set16(to, (uint32_t)f->glyphs[c].left), set16(to + 2, (uint32_t)f->glyphs[c].right), set16(to + 4, (uint32_t)f->glyphs[c].advance);
    set16(to + 6, (uint32_t)f->glyphs[c].ascent), set16(to + 8, (uint32_t)f->glyphs[c].descent), set16(to + 10, 0);
}
static void query_font(struct client *c, const struct font *f) {
    uint8_t a[32] = {0}, more[28 + 256 * 12] = {0};
    int left = 99, right = -99, least = 999, most = 0, up = 0, down = 0;
    for (int i = 32; i < 256; i++) if (f->glyphs[i].advance) {
        if (f->glyphs[i].left < left) left = f->glyphs[i].left;
        if (f->glyphs[i].right > right) right = f->glyphs[i].right;
        if (f->glyphs[i].advance < least) least = f->glyphs[i].advance;
        if (f->glyphs[i].advance > most) most = f->glyphs[i].advance;
        if (f->glyphs[i].ascent > up) up = f->glyphs[i].ascent;
        if (f->glyphs[i].descent > down) down = f->glyphs[i].descent;
    }
    set16(a + 8, (uint32_t)left), set16(a + 12, (uint32_t)least);
    // The head goes on for 28 more bytes: the largest of all letters, and what holds for the font.
    set16(a + 24, (uint32_t)left), set16(a + 26, (uint32_t)right), set16(a + 28, (uint32_t)most), set16(a + 30, (uint32_t)up);
    uint8_t *m = more;
    set16(m, (uint32_t)down), set16(m + 8, 0), set16(m + 10, 255), set16(m + 12, 32), set16(m + 14, 0);
    m[16] = 0, m[17] = 0, m[18] = 0, m[19] = 1, set16(m + 20, (uint32_t)f->ascent), set16(m + 22, (uint32_t)f->descent), set32(m + 24, 256), m += 28;
    for (int i = 0; i < 256; i++) put_char(m + i * 12, f, i);
    answer(c, a, more, sizeof more);
}
static const char *const font_names[] = {"fixed", "cursor", "6x13", "7x13", "8x13", "9x15", "10x20",
    "-misc-fixed-medium-r-semicondensed--13-120-75-75-c-60-iso8859-1", "-adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1",
    "-adobe-helvetica-bold-r-normal--12-120-75-75-p-70-iso8859-1", "-adobe-courier-medium-r-normal--12-120-75-75-m-70-iso8859-1",
    "-adobe-times-medium-r-normal--12-120-75-75-p-64-iso8859-1"};
static bool like(const char *pattern, size_t n, const char *name) {
    if (!n) return !*name;
    if (*pattern == '*') return like(pattern + 1, n - 1, name) || (*name && like(pattern, n, name + 1));
    return *name && (*pattern == '?' || (*pattern | 32) == (*name | 32)) && like(pattern + 1, n - 1, name + 1);
}

// A GC that was given no font has this one.
static struct font *default_font(void) {
    static struct font *f;
    if (!f) f = calloc(1, sizeof *f), font_open(f, "fixed", 5);
    return f;
}

// == Cursors ==

void cursor_shape(struct ui_cursor **out, int kind, int width, int height, int hot_x, int hot_y) {
    *out = calloc(1, sizeof **out + (kind == CURSOR_PICTURE ? (size_t)width * (size_t)height * 4 : 0));
    **out = (struct ui_cursor){kind, width, height, hot_x, hot_y};
}

// == Colors ==

static const struct { const char *name; uint32_t rgb; } colors[] = {
    {"black", 0}, {"white", 0xFFFFFF}, {"red", 0xFF0000}, {"green", 0x00FF00}, {"blue", 0x0000FF}, {"yellow", 0xFFFF00}, {"cyan", 0x00FFFF}, {"magenta", 0xFF00FF},
    {"gray", 0xBEBEBE}, {"grey", 0xBEBEBE}, {"darkgray", 0xA9A9A9}, {"darkgrey", 0xA9A9A9}, {"lightgray", 0xD3D3D3}, {"lightgrey", 0xD3D3D3}, {"dimgray", 0x696969}, {"dimgrey", 0x696969},
    {"slategray", 0x708090}, {"slategrey", 0x708090}, {"darkslategray", 0x2F4F4F}, {"darkslategrey", 0x2F4F4F}, {"gainsboro", 0xDCDCDC}, {"whitesmoke", 0xF5F5F5}, {"snow", 0xFFFAFA}, {"ivory", 0xFFFFF0},
    {"navy", 0x000080}, {"navyblue", 0x000080}, {"darkblue", 0x00008B}, {"mediumblue", 0x0000CD}, {"royalblue", 0x4169E1}, {"steelblue", 0x4682B4}, {"lightblue", 0xADD8E6}, {"skyblue", 0x87CEEB},
    {"deepskyblue", 0x00BFFF}, {"dodgerblue", 0x1E90FF}, {"cornflowerblue", 0x6495ED}, {"cadetblue", 0x5F9EA0}, {"turquoise", 0x40E0D0}, {"aquamarine", 0x7FFFD4}, {"darkgreen", 0x006400}, {"forestgreen", 0x228B22},
    {"seagreen", 0x2E8B57}, {"limegreen", 0x32CD32}, {"lightgreen", 0x90EE90}, {"palegreen", 0x98FB98}, {"springgreen", 0x00FF7F}, {"olivedrab", 0x6B8E23}, {"khaki", 0xF0E68C}, {"gold", 0xFFD700},
    {"goldenrod", 0xDAA520}, {"orange", 0xFFA500}, {"darkorange", 0xFF8C00}, {"coral", 0xFF7F50}, {"tomato", 0xFF6347}, {"orangered", 0xFF4500}, {"salmon", 0xFA8072}, {"pink", 0xFFC0CB},
    {"hotpink", 0xFF69B4}, {"deeppink", 0xFF1493}, {"maroon", 0xB03060}, {"firebrick", 0xB22222}, {"brown", 0xA52A2A}, {"sienna", 0xA0522D}, {"chocolate", 0xD2691E}, {"tan", 0xD2B48C},
    {"wheat", 0xF5DEB3}, {"beige", 0xF5F5DC}, {"bisque", 0xFFE4C4}, {"linen", 0xFAF0E6}, {"purple", 0xA020F0}, {"violet", 0xEE82EE}, {"orchid", 0xDA70D6}, {"plum", 0xDDA0DD}, {"thistle", 0xD8BFD8},
    {"lavender", 0xE6E6FA}, {"indigo", 0x4B0082}, {"darkred", 0x8B0000}, {"darkcyan", 0x008B8B}, {"darkmagenta", 0x8B008B}, {"antiquewhite", 0xFAEBD7}, {"midnightblue", 0x191970}, {"lightyellow", 0xFFFFE0},
};
bool color_named(const char *name, size_t size, uint32_t *rgb) {
    char all[40];
    size_t n = 0;
    for (size_t i = 0; i < size && n < sizeof all - 1; i++) if (name[i] != ' ') all[n++] = (char)(name[i] >= 'A' && name[i] <= 'Z' ? name[i] | 32 : name[i]);
    all[n] = 0;
    for (size_t i = 0; i < sizeof colors / sizeof *colors; i++) if (!strcmp(all, colors[i].name)) { *rgb = colors[i].rgb; return true; }
    int shade, end = 0;
    // gray0 to gray100.
    if ((sscanf(all, "gray%d%n", &shade, &end) == 1 || sscanf(all, "grey%d%n", &shade, &end) == 1) && !all[end] && shade >= 0 && shade <= 100) { *rgb = (uint32_t)((shade * 255 + 50) / 100) * 0x10101; return true; }
    return false;
}

// == Requests ==

#define NEED(n) do { if (size < (size_t)(n)) return BadLength; } while (0)
#define DRAWABLE(o) ({ struct drawable *d_ = drawable(get32(r + (o))); if (!d_) return BadDrawable; if (d_->thing.kind == WINDOW && ((struct window *)d_)->input_only) return BadMatch; d_; })
#define GC_AT(o) ({ struct gc *g_ = thing(get32(r + (o)), GC); if (!g_) return BadGC; g_; })

static void touched(struct drawable *d) { if (d->thing.kind == WINDOW) damaged((struct window *)d); }

static int gc_values(struct gc *g, uint32_t mask, const uint8_t *v, const uint8_t *end) {
    for (int bit = 0; bit < 23; bit++) {
        if (!(mask & 1u << bit)) continue;
        if (v + 4 > end) return BadLength;
        uint32_t n = get32(v);
        v += 4;
        bad_value = n;
        switch (bit) {
        case 0: if (n > 15) return BadValue; g->function = (int)n; break;
        case 1: g->planes = n; break;
        case 2: g->foreground = n; break;
        case 3: g->background = n; break;
        case 4: g->line_width = (uint16_t)n; break;
        case 5: g->line_style = (int)n; break;
        case 6: g->cap = (int)n; break;
        case 7: g->join = (int)n; break;
        case 8: g->fill_style = (int)n; break;
        case 9: g->fill_rule = (int)n; break;
        case 10: case 11: case 19: {
            // The program may free its pixmap at once.
            struct drawable *d = n ? thing(n, PIXMAP) : NULL, **to = bit == 10 ? &g->tile : bit == 11 ? &g->stipple : &g->mask;
            if (!d && (n || bit != 19)) return BadPixmap;
            hold(d);
            drop(to);
            *to = d;
            if (bit == 19) g->clipped = false;
            break;
        }
        case 12: g->tile_x = (int16_t)n; break;
        case 13: g->tile_y = (int16_t)n; break;
        case 14: if (!thing(n, FONT)) return BadFont; g->font = n; break;
        case 15: g->subwindows = (int)n; break;
        case 16: g->exposures = n; break;
        case 17: g->clip_x = (int16_t)n; break;
        case 18: g->clip_y = (int16_t)n; break;
        case 20: g->dash_offset = (int)n; break;
        case 21: g->dash_count = 2, g->dashes[0] = g->dashes[1] = (uint8_t)(n ? n : 1); break;
        case 22: g->arc_mode = (int)n; break;
        }
    }
    return 0;
}

static void copy_done(struct client *c, const struct gc *g, uint32_t id, int major) {
    if (!g->exposures) return;
    uint8_t e[32] = {14};
    set32(e + 4, id);
    e[10] = (uint8_t)major;
    event(c, e);
}
static int copy(struct client *c, uint8_t *r, size_t size) {
    bool plane = r[0] == 63;
    NEED(plane ? 32 : 28);
    struct drawable *from = DRAWABLE(4), *to = DRAWABLE(8);
    struct gc *g = GC_AT(12);
    if (!plane && from->depth != to->depth) return BadMatch;
    int sx = get16s(r + 16), sy = get16s(r + 18), dx = get16s(r + 20), dy = get16s(r + 22), width = get16(r + 24), height = get16(r + 26);
    uint32_t bit = plane ? get32(r + 28) : 0;
    struct pen p = pen(to, g);
    // From a window with what is in it, if the GC asks for that, and always from one picture as it was before.
    uint32_t *all = from->thing.kind == WINDOW && (g->subwindows || from == &root->d) ? seen((struct window *)from, true) : NULL;
    const uint32_t *source = all ? all : from->bits;
    int x1 = 0, y1 = 0, w = width, h = height;
    if (sx < 0) x1 = -sx;
    if (sy < 0) y1 = -sy;
    if (sx + w > from->width) w = from->width - sx;
    if (sy + h > from->height) h = from->height - sy;
    if (dx + x1 < 0) x1 = -dx;
    if (dy + y1 < 0) y1 = -dy;
    if (dx + w > to->width) w = to->width - dx;
    if (dy + h > to->height) h = to->height - dy;
    bool up = from == to && sy < dy, left = from == to && sy == dy && sx < dx;
    bool whole = !p.in.mask && p.in.count < 0 && g->function == 3 && p.planes == all_bits(to->depth) && !plane;
    for (int j = 0; j < h - y1 && w > x1; j++) {
        int y = up ? h - 1 - j : y1 + j;
        const uint32_t *line = source + (size_t)(sy + y) * (size_t)from->width + sx;
        if (whole) { memmove(at(to, dx + x1, dy + y), line + x1, (size_t)(w - x1) * 4); continue; }
        for (int i = 0; i < w - x1; i++) {
            int x = left ? w - 1 - i : x1 + i;
            dot(&p, dx + x, dy + y, plane ? (line[x] & bit ? g->foreground : g->background) : line[x]);
        }
    }
    free(all);
    touched(to);
    copy_done(c, g, to->thing.id, r[0]);
    return 0;
}

static size_t row_bytes(int width, int bits) { return ((size_t)width * (size_t)bits + 31) / 32 * 4; }
static int bits_of(int depth) { return depth == 1 ? 1 : depth <= 8 ? 8 : 32; }
static uint32_t pixel_in(const uint8_t *line, int x, int bits) {
    return bits == 1 ? line[x >> 3] >> (x & 7) & 1 : bits == 8 ? line[x] : get32(line + (size_t)x * 4);
}
static int put_image(struct client *c, uint8_t *r, size_t size) {
    NEED(24);
    struct drawable *to = DRAWABLE(4);
    struct gc *g = GC_AT(8);
    int format = r[1], width = get16(r + 12), height = get16(r + 14), dx = get16s(r + 16), dy = get16s(r + 18), pad = r[20], depth = r[21];
    struct pen p = pen(to, g);
    const uint8_t *data = r + 24;
    if (format == 2) {
        if (depth != to->depth || pad) return BadMatch;
        int bits = bits_of(depth);
        size_t line = row_bytes(width, bits);
        NEED(24 + line * (size_t)height);
        bool whole = bits == 32 && !p.in.mask && p.in.count < 0 && g->function == 3 && p.planes == all_bits(depth);
        for (int y = 0; y < height; y++, data += line) {
            if (whole) {
                int x1 = dx < 0 ? -dx : 0, w = dx + width > to->width ? to->width - dx : width;
                if (dy + y >= 0 && dy + y < to->height && w > x1) memcpy(at(to, dx + x1, dy + y), data + (size_t)x1 * 4, (size_t)(w - x1) * 4);
            } else for (int x = 0; x < width; x++) dot(&p, dx + x, dy + y, pixel_in(data, x, bits));
        }
    } else {
        if (format == 0 ? depth != 1 : depth != to->depth) return BadMatch;
        size_t line = row_bytes(width + pad, 1);
        NEED(24 + line * (size_t)height * (size_t)depth);
        for (int y = 0; y < height; y++) for (int x = 0; x < width; x++) {
            uint32_t v = 0;
            for (int d = 0; d < depth; d++) v = v << 1 | pixel_in(data + ((size_t)d * (size_t)height + (size_t)y) * line, x + pad, 1);
            dot(&p, dx + x, dy + y, format ? v : v ? g->foreground : g->background);
        }
    }
    touched(to);
    return 0;
}
static int get_image(struct client *c, uint8_t *r, size_t size) {
    NEED(20);
    struct drawable *from = DRAWABLE(4);
    int x = get16s(r + 8), y = get16s(r + 10), width = get16(r + 12), height = get16(r + 14), format = r[1];
    uint32_t planes = get32(r + 16);
    if (x < 0 || y < 0 || x + width > from->width || y + height > from->height || !width || !height) return BadMatch;
    if (from->thing.kind == WINDOW && !viewable((struct window *)from)) return BadMatch;
    uint32_t *all = from->thing.kind == WINDOW ? seen((struct window *)from, true) : NULL;
    const uint32_t *source = all ? all : from->bits;
    uint8_t a[32] = {0};
    a[1] = (uint8_t)from->depth;
    if (from->thing.kind == WINDOW) set32(a + 8, ((struct window *)from)->visual);
    int bits = format == 2 ? bits_of(from->depth) : 1, count = 0;
    for (int d = 0; d < from->depth; d++) count += planes >> d & 1;
    size_t line = row_bytes(width, bits);
    uint8_t *out = calloc(line * (size_t)height, format == 2 ? 1 : (size_t)(count ? count : 1)), *o = out;
    for (int d = format == 2 ? 0 : from->depth - 1; d >= 0; d--) {
        if (format != 2 && !(planes >> d & 1)) continue;
        for (int j = 0; j < height; j++, o += line) {
            const uint32_t *l = source + (size_t)(y + j) * (size_t)from->width + x;
            for (int i = 0; i < width; i++) {
                uint32_t v = l[i] & all_bits(from->depth);
                if (format != 2) o[i >> 3] |= (uint8_t)((v >> d & 1) << (i & 7));
                else if (bits == 32) set32(o + (size_t)i * 4, v & planes);
                else if (bits == 8) o[i] = (uint8_t)(v & planes);
                else o[i >> 3] |= (uint8_t)((v & planes & 1) << (i & 7));
            }
        }
    }
    answer(c, a, out, (size_t)(o - out));
    free(out), free(all);
    return 0;
}

static size_t points(Spot *out, const uint8_t *r, const uint8_t *end, bool relative) {
    size_t n = 0;
    for (; r + 4 <= end; r += 4, n++) {
        out[n] = (Spot){get16s(r), get16s(r + 2)};
        if (relative && n) out[n].x += out[n - 1].x, out[n].y += out[n - 1].y;
    }
    return n;
}

static int create_cursor(struct client *c, uint8_t *r, size_t size) {
    NEED(32);
    uint32_t id = get32(r + 4);
    struct cursor *k = calloc(1, sizeof *k);
    uint32_t color[2];
    for (int i = 0; i < 2; i++) color[i] = 0xFF000000 | (uint32_t)get16(r + (r[0] == 93 ? 16 : 20) + i * 6) >> 8 << 16 | (uint32_t)get16(r + (r[0] == 93 ? 18 : 22) + i * 6) >> 8 << 8 | get16(r + (r[0] == 93 ? 20 : 24) + i * 6) >> 8;
    if (r[0] == 93) {
        struct drawable *shape = thing(get32(r + 8), PIXMAP), *mask = get32(r + 12) ? thing(get32(r + 12), PIXMAP) : NULL;
        if (!shape || (get32(r + 12) && !mask)) { free(k); return BadPixmap; }
        if (mask && (mask->width != shape->width || mask->height != shape->height)) { free(k); return BadMatch; }
        bool any = false;
        cursor_shape(&k->look, CURSOR_PICTURE, shape->width, shape->height, get16(r + 28), get16(r + 30));
        for (int i = 0; i < shape->width * shape->height; i++) if (!mask || mask->bits[i] & 1) k->look->pixels[i] = color[!(shape->bits[i] & 1)], any = true;
        if (!any) k->look->kind = CURSOR_NONE;
    } else {
        // Of the font of cursors, every second letter is a shape and the next its mask.
        struct font *f = thing(get32(r + 8), FONT);
        if (!f) { free(k); return BadFont; }
        cursor_shape(&k->look, f->cursors ? get16(r + 16) & ~1 : 68, 0, 0, 0, 0);
    }
    add_thing(&k->thing, id, CURSOR, c);
    return 0;
}

int draw_request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    switch (r[0]) {
    case 45: {
        NEED(12);
        size_t n = get16(r + 8);
        NEED(12 + n);
        struct font *f = calloc(1, sizeof *f);
        if (!font_open(f, (char *)r + 12, n)) { free(f); return BadName; }
        add_thing(&f->thing, get32(r + 4), FONT, c);
        return 0;
    }
    case 46: { NEED(8); struct thing *f = thing(get32(r + 4), FONT); if (!f) return BadFont; remove_thing(f); free_drawing(f); return 0; }
    case 47: { NEED(8); struct font *f = font_of(get32(r + 4)); if (!f) return BadFont; query_font(c, f); return 0; }
    case 48: {
        NEED(8);
        struct font *f = font_of(get32(r + 4));
        if (!f) return BadFont;
        size_t n = (size - 8) / 2 - r[1];
        set16(a + 8, (uint32_t)f->ascent), set16(a + 10, (uint32_t)f->descent), set16(a + 12, (uint32_t)f->ascent), set16(a + 14, (uint32_t)f->descent);
        int width = text_width(f, r + 8, n, 2);
        set32(a + 16, (uint32_t)width), set32(a + 24, (uint32_t)width);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 49: case 50: {
        NEED(8);
        size_t n = get16(r + 6), most = get16(r + 4), count = 0, used = 0;
        NEED(8 + n);
        char all[1024];
        for (size_t i = 0; i < sizeof font_names / sizeof *font_names && count < most; i++) if (like((char *)r + 8, n, font_names[i])) {
            size_t l = strlen(font_names[i]);
            all[used++] = (char)l, memcpy(all + used, font_names[i], l), used += l, count++;
        }
        if (r[0] == 49) { set16(a + 8, (uint32_t)count); answer(c, a, all, used); return 0; }
        // One with numbers for each would follow; the last has no name.
        uint8_t none[28] = {0};
        answer(c, a, none, 28);
        return 0;
    }
    case 51: return 0;
    case 52: answer(c, a, NULL, 0); return 0;
    case 53: {
        NEED(16);
        int width = get16(r + 12), height = get16(r + 14), depth = r[1];
        if (!drawable(get32(r + 8))) return BadDrawable;
        if (!width || !height || (depth != 1 && depth != 4 && depth != 8 && depth != 24 && depth != 32)) return BadValue;
        struct drawable *p = calloc(1, sizeof *p);
        add_thing(&p->thing, get32(r + 4), PIXMAP, c);
        drawable_make(p, width, height, depth);
        p->refs = 1;
        return 0;
    }
    case 54: { NEED(8); struct drawable *p = thing(get32(r + 4), PIXMAP); if (!p) return BadPixmap; remove_thing(&p->thing); free_drawing(&p->thing); return 0; }
    case 55: {
        NEED(16);
        if (!drawable(get32(r + 8))) return BadDrawable;
        struct gc *g = calloc(1, sizeof *g);
        g->function = 3, g->planes = ~0u, g->background = 1, g->cap = 1, g->exposures = true, g->dash_count = 2, g->dashes[0] = g->dashes[1] = 4, g->arc_mode = 1;
        add_thing(&g->thing, get32(r + 4), GC, c);
        int e = gc_values(g, get32(r + 12), r + 16, r + size);
        if (e) { remove_thing(&g->thing); free_drawing(&g->thing); }
        return e;
    }
    case 56: NEED(12); return gc_values(GC_AT(4), get32(r + 8), r + 12, r + size);
    case 57: {
        NEED(16);
        struct gc *f = GC_AT(4), *t = GC_AT(8);
        uint32_t m = get32(r + 12);
#define TAKE(bit, field) if (m & 1u << bit) t->field = f->field
        TAKE(0, function); TAKE(1, planes); TAKE(2, foreground); TAKE(3, background); TAKE(4, line_width); TAKE(5, line_style); TAKE(6, cap); TAKE(7, join); TAKE(8, fill_style);
        TAKE(9, fill_rule); TAKE(12, tile_x); TAKE(13, tile_y); TAKE(14, font); TAKE(15, subwindows); TAKE(16, exposures); TAKE(17, clip_x); TAKE(18, clip_y);
        TAKE(20, dash_offset); TAKE(22, arc_mode);
        if (m & 1 << 10) hold(f->tile), drop(&t->tile), t->tile = f->tile;
        if (m & 1 << 11) hold(f->stipple), drop(&t->stipple), t->stipple = f->stipple;
        if (m & 1 << 19 && t != f) {
            free(t->clip);
            hold(f->mask), drop(&t->mask);
            t->mask = f->mask, t->clipped = f->clipped, t->clips = f->clips;
            t->clip = f->clip ? memcpy(malloc((size_t)f->clips * sizeof(CGRect) + 1), f->clip, (size_t)f->clips * sizeof(CGRect)) : NULL;
        }
        if (m & 1 << 21) t->dash_count = f->dash_count, memcpy(t->dashes, f->dashes, sizeof t->dashes);
        return 0;
    }
    case 58: {
        NEED(12);
        struct gc *g = GC_AT(4);
        size_t n = get16(r + 10);
        NEED(12 + n);
        g->dash_offset = get16(r + 8), g->dash_count = n > 32 ? 32 : (int)n;
        for (int i = 0; i < g->dash_count; i++) if (!(g->dashes[i] = r[12 + i])) return BadValue;
        return 0;
    }
    case 59: {
        NEED(12);
        struct gc *g = GC_AT(4);
        size_t n = (size - 12) / 8;
        free(g->clip);
        drop(&g->mask);
        g->clip = malloc(n * sizeof(CGRect) + 1), g->clips = (int)n, g->clipped = true, g->clip_x = get16s(r + 8), g->clip_y = get16s(r + 10);
        for (size_t i = 0; i < n; i++) g->clip[i] = CGRectMake(get16s(r + 12 + i * 8), get16s(r + 14 + i * 8), get16(r + 16 + i * 8), get16(r + 18 + i * 8));
        return 0;
    }
    case 60: { NEED(8); struct gc *g = GC_AT(4); remove_thing(&g->thing); free_drawing(&g->thing); return 0; }
    case 61: {
        NEED(16);
        struct window *w = window_of(get32(r + 4));
        if (!w) return BadWindow;
        int x = get16s(r + 8), y = get16s(r + 10), width = get16(r + 12), height = get16(r + 14);
        if (!width) width = w->d.width - x;
        if (!height) height = w->d.height - y;
        clear(w, x, y, width, height);
        if (r[1] && cut(&x, &y, &width, &height, w->d.width, w->d.height)) {
            uint8_t e[32] = {12};
            set32(e + 4, w->d.thing.id), set16(e + 8, (uint32_t)x), set16(e + 10, (uint32_t)y), set16(e + 12, (uint32_t)width), set16(e + 14, (uint32_t)height);
            send_masked(w, 1 << 15, e);
        }
        return 0;
    }
    case 62: case 63: return copy(c, r, size);
    case 72: return put_image(c, r, size);
    case 73: return get_image(c, r, size);
    case 64: case 65: case 66: case 67: case 68: case 69: case 70: case 71: case 74: case 75: case 76: case 77: break;
    case 93: case 94: return create_cursor(c, r, size);
    case 95: { NEED(8); struct cursor *k = thing(get32(r + 4), CURSOR); if (!k) return BadCursor; remove_thing(&k->thing); input_look(); free_drawing(&k->thing); return 0; }
    case 96: return 0;
    default: return -1;
    }
    // What draws shapes and text.
    NEED(12);
    struct drawable *d = DRAWABLE(4);
    struct gc *g = GC_AT(8);
    struct pen p = pen(d, g);
    const uint8_t *from = r + 12, *end = r + size;
    switch (r[0]) {
    case 64: {
        Spot *all = malloc(size * sizeof *all / 4);
        size_t n = points(all, from, end, r[1]);
        for (size_t i = 0; i < n; i++) row(&p, (int)all[i].x, (int)all[i].y, 1);
        free(all);
        break;
    }
    case 65: {
        Spot *all = malloc(size * sizeof *all / 4);
        size_t n = points(all, from, end, r[1]);
        lines(&p, all, n, n > 2 && all[0].x == all[n - 1].x && all[0].y == all[n - 1].y);
        free(all);
        break;
    }
    case 66: for (; from + 8 <= end; from += 8) lines(&p, (Spot[]){{get16s(from), get16s(from + 2)}, {get16s(from + 4), get16s(from + 6)}}, 2, false); break;
    case 67: for (; from + 8 <= end; from += 8) {
        double x = get16s(from), y = get16s(from + 2), w = get16(from + 4), h = get16(from + 6);
        lines(&p, (Spot[]){{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, {x, y}}, 5, true);
    } break;
    case 68: case 71: for (; from + 12 <= end; from += 12) {
        Spot all[230];
        double x = get16s(from), y = get16s(from + 2), w = get16(from + 4), h = get16(from + 6);
        size_t n = arc_points(all, x, y, w, h, get16s(from + 8), get16s(from + 10));
        if (r[0] == 68) lines(&p, all, n, abs(get16s(from + 10)) >= 360 * 64);
        else { if (g->arc_mode && abs(get16s(from + 10)) < 360 * 64) all[n++] = (Spot){x + w / 2, y + h / 2}; polygon(&p, all, n, true); }
    } break;
    case 69: {
        NEED(16);
        Spot *all = malloc(size * sizeof *all / 4);
        size_t n = points(all, r + 16, end, r[13]);
        polygon(&p, all, n, g->fill_rule);
        free(all);
        break;
    }
    case 70: for (; from + 8 <= end; from += 8) box(&p, get16s(from), get16s(from + 2), get16(from + 4), get16(from + 6)); break;
    case 74: case 75: {
        NEED(16);
        struct font *f = g->font ? thing(g->font, FONT) : NULL;
        int x = get16s(r + 12), y = get16s(r + 14), bytes = r[0] == 75 ? 2 : 1;
        for (from = r + 16; from + 2 <= end;) {
            size_t n = from[0];
            // Another font, with its number the other way around.
            if (n == 255) { if (from + 5 > end) break; g->font = (uint32_t)from[1] << 24 | (uint32_t)from[2] << 16 | (uint32_t)from[3] << 8 | from[4]; f = thing(g->font, FONT); if (!f) return BadFont; from += 5; continue; }
            if (from + 2 + n * (size_t)bytes > end) break;
            x += (int8_t)from[1];
            if (!f) f = default_font();
            x = text(&p, f, x, y, from + 2, n, bytes);
            from += 2 + n * (size_t)bytes;
        }
        break;
    }
    case 76: case 77: {
        NEED(16);
        struct font *f = g->font ? thing(g->font, FONT) : NULL;
        if (!f) f = default_font();
        int x = get16s(r + 12), y = get16s(r + 14), bytes = r[0] == 77 ? 2 : 1;
        size_t n = r[1];
        NEED(16 + n * (size_t)bytes);
        // On its background, whatever function and pattern the GC has.
        struct gc plain = *g;
        plain.function = 3, plain.fill_style = 0;
        struct pen q = pen(d, &plain);
        plain.foreground = g->background;
        box(&q, x, y - f->ascent, text_width(f, r + 16, n, bytes), f->ascent + f->descent);
        plain.foreground = g->foreground;
        text(&q, f, x, y, r + 16, n, bytes);
        break;
    }
    }
    touched(d);
    return 0;
}

void free_font(struct thing *t) {
    struct font *f = (struct font *)t;
    CFRelease(f->font);
    for (int i = 0; i < 256; i++) free(f->glyphs[i].mask);
}
