// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/draw.c: gdi32's drawing, behind mast_gdi(what, ...). Fills and blits with any raster operation, lines,
// shapes and text, into a target of 32-bit pixels with clip rectangles. Shapes and text use Core Graphics and Core
// Text; the rest is plain loops. Plain C, so that the runtime's tests use it too.

#include "fonts.h"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { G_FILL = 1, G_BLIT, G_LINE, G_SHAPE, G_FONT_NEW, G_FONT_METRICS, G_TEXT_EXTENT, G_TEXT, G_CONVERT, G_FONT_FREE, G_FONT_NAME, G_DECODE, G_OUTLINE = 13, G_FONT_FILE, G_FONT_FILES, G_FONT_ROOT };

// Where drawing goes: 32-bit pixels (B, G, R, then a byte GDI leaves 0), clipped to rectangles of device
// coordinates, each left, top, right and bottom.
typedef struct { uint64_t pixels, width, height, stride, clip_count, clips; } Target;
// A brush: 0 solid, 1 a pattern of pixels, 2 hatched, 3 none. The pattern repeats from the origin.
typedef struct { uint64_t kind, color, pattern, width, height, origin_x, origin_y, hatch, background, transparent; } Brush;
// A pen: its style (PS_SOLID 0 to PS_NULL 5), width and colour.
typedef struct { uint64_t style, width, color; } Pen;

static inline uint32_t pixel_of(uint64_t colorref) {
    return (uint32_t)(((colorref & 0xFF) << 16) | (colorref & 0xFF00) | ((colorref >> 16) & 0xFF));
}
static inline uint32_t rop2(uint64_t code, uint32_t p, uint32_t d) {
    uint32_t r = 0, t = (uint32_t)(code - 1) & 15;
    if (t & 1) r |= ~p & ~d;
    if (t & 2) r |= ~p & d;
    if (t & 4) r |= p & ~d;
    if (t & 8) r |= p & d;
    return r & 0xFFFFFF;
}
static inline uint32_t rop3(uint64_t code, uint32_t p, uint32_t s, uint32_t d) {
    switch (code & 0xFF) {
    case 0xCC: return s & 0xFFFFFF;
    case 0xF0: return p & 0xFFFFFF;
    case 0x00: return 0;
    case 0xFF: return 0xFFFFFF;
    case 0x66: return (s ^ d) & 0xFFFFFF;
    case 0x88: return (s & d) & 0xFFFFFF;
    case 0xEE: return (s | d) & 0xFFFFFF;
    }
    uint32_t r = 0, t = (uint32_t)code & 0xFF;
    for (int i = 0; i < 8; i++)
        if (t & (1 << i)) r |= ((i & 4) ? p : ~p) & ((i & 2) ? s : ~s) & ((i & 1) ? d : ~d);
    return r & 0xFFFFFF;
}
static inline uint32_t *pixel_at(Target *t, int64_t x, int64_t y) { return (uint32_t *)(t->pixels + (uint64_t)((int64_t)y * (int64_t)t->stride) + (uint64_t)x * 4); }

// The brush's pixel at a place of the device.
static const uint8_t hatches[6][8] = {
    { 0, 0, 0, 0xFF, 0, 0, 0, 0 }, { 8, 8, 8, 8, 8, 8, 8, 8 }, { 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1 },
    { 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80 }, { 8, 8, 8, 0xFF, 8, 8, 8, 8 }, { 0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81 },
};
static inline int brush_pixel(Brush *b, int64_t x, int64_t y, uint32_t *out) {
    if (!b || b->kind == 3) return 0;
    if (b->kind == 0) { *out = pixel_of(b->color); return 1; }
    int64_t px = x - (int64_t)b->origin_x, py = y - (int64_t)b->origin_y;
    if (b->kind == 2) {
        int bit = (hatches[b->hatch % 6][((py % 8) + 8) % 8] >> (7 - ((px % 8) + 8) % 8)) & 1;
        if (bit) { *out = pixel_of(b->color); return 1; }
        if (b->transparent) return 0;
        *out = pixel_of(b->background);
        return 1;
    }
    int64_t w = (int64_t)b->width, h = (int64_t)b->height;
    if (w <= 0 || h <= 0) return 0;
    *out = ((uint32_t *)b->pattern)[((py % h) + h) % h * w + ((px % w) + w) % w] & 0xFFFFFF;
    return 1;
}

// Calls f on each part of a rectangle that the clip lets through, cut to the target.
typedef void (^Part)(int64_t l, int64_t t, int64_t r, int64_t b);
static void clipped(Target *t, int64_t l, int64_t tp, int64_t r, int64_t b, Part f) {
    if (l < 0) l = 0;
    if (tp < 0) tp = 0;
    if (r > (int64_t)t->width) r = (int64_t)t->width;
    if (b > (int64_t)t->height) b = (int64_t)t->height;
    if (l >= r || tp >= b) return;
    int64_t *c = (int64_t *)t->clips;
    for (uint64_t i = 0; i < t->clip_count; i++, c += 4) {
        int64_t cl = c[0] > l ? c[0] : l, ct = c[1] > tp ? c[1] : tp, cr = c[2] < r ? c[2] : r, cb = c[3] < b ? c[3] : b;
        if (cl < cr && ct < cb) f(cl, ct, cr, cb);
    }
}
static inline int inside(Target *t, int64_t x, int64_t y) {
    if (x < 0 || y < 0 || x >= (int64_t)t->width || y >= (int64_t)t->height) return 0;
    int64_t *c = (int64_t *)t->clips;
    for (uint64_t i = 0; i < t->clip_count; i++, c += 4) if (x >= c[0] && y >= c[1] && x < c[2] && y < c[3]) return 1;
    return 0;
}

// A record of G_BLIT. The destination's rectangle; the source (0 for none), its rectangle; the raster
// operation; the brush; flags: 1 the source is monochrome, 2 the destination is, 4 transparent (TransparentBlt,
// with `key`), 8 AlphaBlend with `blend` (BLENDFUNCTION's bytes); the text and background colours, which a
// monochrome bitmap takes.
typedef struct {
    int64_t x, y, w, h;
    uint64_t source;
    int64_t sx, sy, sw, sh;
    uint64_t rop, brush, flags, key, blend, text, background;
} Blit;

// An image file's bytes (PNG, BMP, ICO and what else ImageIO reads) as 32-bit pixels of premultiplied alpha, in
// memory of malloc's: out gets the pixels, the width and the height.
static uint64_t decode(uint64_t data, uint64_t size, uint64_t *out) {
    CFDataRef bytes = CFDataCreate(NULL, (const UInt8 *)data, (CFIndex)size);
    if (!bytes) return 0;
    CGImageSourceRef source = CGImageSourceCreateWithData(bytes, NULL);
    CFRelease(bytes);
    if (!source) return 0;
    CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    CFRelease(source);
    if (!image) return 0;
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    uint32_t *pixels = calloc(w * h + 1, 4);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(pixels, w, h, 8, w * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(space);
    if (!c) { free(pixels); CGImageRelease(image); return 0; }
    CGContextDrawImage(c, CGRectMake(0, 0, (CGFloat)w, (CGFloat)h), image);
    CGContextRelease(c);
    CGImageRelease(image);
    out[0] = (uint64_t)pixels; out[1] = w; out[2] = h;
    return 1;
}
static void blit_now(Target *d, Blit *bl);
// A source that shares the destination's pixels is copied first, so that overlapping rectangles move as one.
static void blit(Target *d, Blit *bl) {
    Target *s = (Target *)bl->source;
    if (!s || s->pixels != d->pixels || bl->sw == 0 || bl->sh == 0) { blit_now(d, bl); return; }
    int64_t sx = bl->sx, sy = bl->sy, sw = bl->sw, sh = bl->sh;
    if (sw < 0) { sx += sw; sw = -sw; }
    if (sh < 0) { sy += sh; sh = -sh; }
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > (int64_t)s->width) sw = (int64_t)s->width - sx;
    if (sy + sh > (int64_t)s->height) sh = (int64_t)s->height - sy;
    if (sw <= 0 || sh <= 0) return;
    uint32_t *copy = malloc((size_t)(sw * sh * 4));
    if (!copy) return;
    for (int64_t y = 0; y < sh; y++) memcpy(copy + y * sw, pixel_at(s, sx, sy + y), (size_t)sw * 4);
    // The copy stands where the source was: its pixels are offset so that the source's coordinates still hold.
    Target c = { (uint64_t)(copy) - (uint64_t)(sy * sw * 4) - (uint64_t)(sx * 4), (uint64_t)(sx + sw), (uint64_t)(sy + sh), (uint64_t)(sw * 4), 0, 0 };
    Blit b2 = *bl;
    b2.source = (uint64_t)&c;
    blit_now(d, &b2);
    free(copy);
}
static void blit_now(Target *d, Blit *bl) {
    Target *s = (Target *)bl->source;
    int64_t x = bl->x, y = bl->y, w = bl->w, h = bl->h;
    int mirror_x = 0, mirror_y = 0;
    if (w < 0) { x += w; w = -w; mirror_x = 1; }
    if (h < 0) { y += h; h = -h; mirror_y = 1; }
    if (w == 0 || h == 0) return;
    int64_t sw = bl->sw, sh = bl->sh;
    if (sw < 0) { mirror_x ^= 1; sw = -sw; }
    if (sh < 0) { mirror_y ^= 1; sh = -sh; }
    uint32_t text = pixel_of(bl->text), back = pixel_of(bl->background), key = pixel_of(bl->key);
    uint64_t rop = (bl->rop >> 16) & 0xFF;
    uint32_t sca = (bl->blend >> 16) & 0xFF;
    int per_pixel = (bl->blend >> 24) & 1;
    Brush *br = (Brush *)bl->brush;
    clipped(d, x, y, x + w, y + h, ^(int64_t l, int64_t t, int64_t r, int64_t b) {
        for (int64_t py = t; py < b; py++) {
            int64_t sy = 0;
            if (s) {
                int64_t oy = py - y;
                if (mirror_y) oy = h - 1 - oy;
                sy = bl->sy + oy * sh / h;
                if (sy < 0 || sy >= (int64_t)s->height) continue;
            }
            uint32_t *row = pixel_at(d, 0, py);
            for (int64_t px = l; px < r; px++) {
                uint32_t sp = 0, pp = 0, dp = row[px];
                if (s) {
                    int64_t ox = px - x;
                    if (mirror_x) ox = w - 1 - ox;
                    int64_t sx = bl->sx + ox * sw / w;
                    if (sx < 0 || sx >= (int64_t)s->width) continue;
                    sp = *pixel_at(s, sx, sy);
                    if (bl->flags & 8) {
                        // AlphaBlend: the source is premultiplied when it has alpha of its own.
                        uint32_t sa = per_pixel ? (sp >> 24) * sca / 255 : sca;
                        uint32_t out = 0;
                        for (int ch = 0; ch < 24; ch += 8) {
                            uint32_t sc = (sp >> ch) & 0xFF, dc = (dp >> ch) & 0xFF;
                            uint32_t v = per_pixel ? (sc * sca / 255 + dc * (255 - sa) / 255) : (sc * sa + dc * (255 - sa)) / 255;
                            out |= (v > 255 ? 255 : v) << ch;
                        }
                        uint32_t da = (dp >> 24), oa = sa + da * (255 - sa) / 255;
                        row[px] = out | (oa << 24);
                        continue;
                    }
                    if (bl->flags & 4) { if ((sp & 0xFFFFFF) == key) continue; row[px] = sp & 0xFFFFFF; continue; }
                    if ((bl->flags & 1) && !(bl->flags & 2)) sp = (sp & 0xFFFFFF) ? back : text;
                    else if ((bl->flags & 2) && !(bl->flags & 1)) sp = ((sp & 0xFFFFFF) == back) ? 0xFFFFFF : 0;
                }
                if (br) { if (!brush_pixel(br, px, py, &pp)) pp = 0; }
                uint32_t v = rop3(rop, pp, sp, dp);
                if (bl->flags & 2) v = v ? 0xFFFFFF : 0;
                row[px] = v;
            }
        }
    });
}

// Fills with a brush and a binary raster operation (R2_COPYPEN 13 for a plain fill).
static void fill(Target *t, int64_t l, int64_t tp, int64_t r, int64_t b, Brush *br, uint64_t code) {
    if (!br || br->kind == 3) return;
    clipped(t, l, tp, r, b, ^(int64_t cl, int64_t ct, int64_t cr, int64_t cb) {
        for (int64_t y = ct; y < cb; y++) {
            uint32_t *row = pixel_at(t, 0, y);
            if (br->kind == 0 && code == 13) {
                uint32_t p = pixel_of(br->color);
                for (int64_t x = cl; x < cr; x++) row[x] = p;
                continue;
            }
            for (int64_t x = cl; x < cr; x++) {
                uint32_t p;
                if (!brush_pixel(br, x, y, &p)) continue;
                row[x] = code == 13 ? p : rop2(code, p, row[x]);
            }
        }
    });
}

// A line of a pen one pixel wide, without its last point, as GDI draws one.
static const uint8_t dashes[5][8] = { { 0 }, { 18, 6 }, { 3, 3 }, { 9, 6, 3, 6 }, { 9, 3, 3, 3, 3, 3 } };
static void draw_line(Target *t, int64_t x0, int64_t y0, int64_t x1, int64_t y1, Pen *pen, uint64_t code, Brush *back) {
    if (pen->style == 5) return;
    uint32_t p = pixel_of(pen->color);
    int64_t dx = llabs(x1 - x0), dy = -llabs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    int64_t step = 0;
    int style = (int)pen->style;
    while (!(x0 == x1 && y0 == y1)) {
        int on = 1;
        if (style >= 1 && style <= 4) {
            int total = 0;
            for (int i = 0; i < 8 && dashes[style][i]; i++) total += dashes[style][i];
            int k = (int)(step % total), seg = 0;
            for (int i = 0; i < 8 && dashes[style][i]; i++) { if (k < dashes[style][i]) { seg = i; break; } k -= dashes[style][i]; }
            on = (seg % 2) == 0;
        }
        if (inside(t, x0, y0)) {
            uint32_t *d = pixel_at(t, x0, y0);
            if (on) *d = code == 13 ? p : rop2(code, p, *d);
            else if (back) { uint32_t bp; if (brush_pixel(back, x0, y0, &bp)) *d = bp; }
        }
        step++;
        int64_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static CGContextRef context(Target *t) {
    // Rows go down from `pixels`, `stride` bytes apart. A bottom-up DIB's stride is negative: Core Graphics gets
    // its lowest row first, and then needs no flip to have y go down.
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    int64_t stride = (int64_t)t->stride;
    uint8_t *base = (uint8_t *)t->pixels;
    if (stride < 0) base += (int64_t)(t->height - 1) * stride;
    CGContextRef c = CGBitmapContextCreate(base, t->width, t->height, 8, (size_t)(stride < 0 ? -stride : stride), space,
        kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst);
    CGColorSpaceRelease(space);
    if (!c) return NULL;
    if (stride > 0) {
        CGContextTranslateCTM(c, 0, (CGFloat)t->height);
        CGContextScaleCTM(c, 1, -1);
    }
    CGRect *rects = malloc(sizeof(CGRect) * (t->clip_count ? t->clip_count : 1));
    int64_t *cl = (int64_t *)t->clips;
    for (uint64_t i = 0; i < t->clip_count; i++, cl += 4) rects[i] = CGRectMake(cl[0], cl[1], cl[2] - cl[0], cl[3] - cl[1]);
    if (t->clip_count) CGContextClipToRects(c, rects, t->clip_count); else CGContextClipToRect(c, CGRectZero);
    free(rects);
    return c;
}
static void set_color(CGContextRef c, uint64_t colorref, int stroke) {
    CGFloat r = (colorref & 0xFF) / 255.0, g = ((colorref >> 8) & 0xFF) / 255.0, b = ((colorref >> 16) & 0xFF) / 255.0;
    if (stroke) CGContextSetRGBStrokeColor(c, r, g, b, 1); else CGContextSetRGBFillColor(c, r, g, b, 1);
}

// A record of G_SHAPE: its kind (1 ellipse, 2 rounded rectangle, 3 polygon, 4 polyline, 5 pie, 6 chord, 7 arc),
// the bounding rectangle, the corner's width and height, the points (pairs of 64-bit numbers) and their count,
// the pen and brush, the fill mode (1 alternate, 2 winding), and the start and end points of an arc's kinds.
typedef struct {
    uint64_t kind;
    int64_t l, t, r, b, rw, rh;
    uint64_t points, count, pen, brush, mode;
    int64_t x1, y1, x2, y2;
} Shape;

static void shape(Target *t, Shape *sh) {
    CGContextRef c = context(t);
    if (!c) return;
    CGContextSetShouldAntialias(c, false);
    Pen *pen = (Pen *)sh->pen;
    Brush *br = (Brush *)sh->brush;
    CGMutablePathRef path = CGPathCreateMutable();
    CGFloat inset = (pen && pen->style != 5) ? 0.5 : 0;
    CGRect box = CGRectMake(sh->l + inset, sh->t + inset, sh->r - sh->l - 2 * inset, sh->b - sh->t - 2 * inset);
    int closed = 1;
    switch (sh->kind) {
    case 1: CGPathAddEllipseInRect(path, NULL, box); break;
    case 2: {
        CGFloat rw = sh->rw / 2.0, rh = sh->rh / 2.0;
        if (rw > box.size.width / 2) rw = box.size.width / 2;
        if (rh > box.size.height / 2) rh = box.size.height / 2;
        CGPathAddRoundedRect(path, NULL, box, rw < 0 ? 0 : rw, rh < 0 ? 0 : rh);
        break;
    }
    case 3: case 4: {
        int64_t *p = (int64_t *)sh->points;
        for (uint64_t i = 0; i < sh->count; i++) {
            if (i == 0) CGPathMoveToPoint(path, NULL, p[0] + 0.5, p[1] + 0.5);
            else CGPathAddLineToPoint(path, NULL, p[2 * i] + 0.5, p[2 * i + 1] + 0.5);
        }
        if (sh->kind == 3) CGPathCloseSubpath(path); else closed = 0;
        break;
    }
    case 5: case 6: case 7: {
        CGFloat cx = (sh->l + sh->r) / 2.0, cy = (sh->t + sh->b) / 2.0, rx = (sh->r - sh->l) / 2.0, ry = (sh->b - sh->t) / 2.0;
        if (rx <= 0 || ry <= 0) break;
        CGFloat a1 = atan2((sh->y1 - cy) / ry, (sh->x1 - cx) / rx), a2 = atan2((sh->y2 - cy) / ry, (sh->x2 - cx) / rx);
        CGAffineTransform m = CGAffineTransformMake(rx, 0, 0, ry, cx, cy);
        // GDI goes counterclockwise on the screen, which is clockwise with y going down.
        if (sh->kind == 5) CGPathMoveToPoint(path, &m, 0, 0);
        CGPathAddArc(path, &m, 0, 0, 1, a1, a2, true);
        if (sh->kind == 7) closed = 0; else CGPathCloseSubpath(path);
        break;
    }
    }
    if (closed && br && br->kind == 0) {
        set_color(c, br->color, 0);
        CGContextAddPath(c, path);
        if (sh->mode == 2) CGContextFillPath(c); else CGContextEOFillPath(c);
    } else if (closed && br && br->kind != 3) {
        // A patterned or hatched brush: the shape's mask, then the brush through it.
        CGContextSaveGState(c);
        CGContextAddPath(c, path);
        if (sh->mode == 2) CGContextClip(c); else CGContextEOClip(c);
        CGRect bb = CGContextGetClipBoundingBox(c);
        CGContextRestoreGState(c);
        // Pixels of the mask: drawn white on black into a scratch target of the box's size.
        int64_t bl = (int64_t)floor(bb.origin.x), bt = (int64_t)floor(bb.origin.y);
        int64_t bw = (int64_t)ceil(bb.size.width) + 1, bh = (int64_t)ceil(bb.size.height) + 1;
        if (bw > 0 && bh > 0 && bw < 16384 && bh < 16384) {
            uint32_t *mask = calloc((size_t)(bw * bh), 4);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGContextRef mc = CGBitmapContextCreate(mask, bw, bh, 8, bw * 4, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
            CGColorSpaceRelease(space);
            CGContextTranslateCTM(mc, -bl, (CGFloat)bh + bt);
            CGContextScaleCTM(mc, 1, -1);
            CGContextSetShouldAntialias(mc, false);
            CGContextSetRGBFillColor(mc, 1, 1, 1, 1);
            CGContextAddPath(mc, path);
            if (sh->mode == 2) CGContextFillPath(mc); else CGContextEOFillPath(mc);
            CGContextRelease(mc);
            for (int64_t y = 0; y < bh; y++)
                for (int64_t x = 0; x < bw; x++) {
                    if (!(mask[(bh - 1 - y) * bw + x] & 0xFF)) continue;
                    int64_t px = bl + x, py = bt + y;
                    uint32_t v;
                    if (inside(t, px, py) && brush_pixel(br, px, py, &v)) *pixel_at(t, px, py) = v;
                }
            free(mask);
        }
    }
    if (pen && pen->style != 5) {
        set_color(c, pen->color, 1);
        CGContextSetLineWidth(c, pen->width > 1 ? (CGFloat)pen->width : 1);
        if (pen->style >= 1 && pen->style <= 4 && pen->width <= 1) {
            CGFloat d[6]; int n = 0;
            for (int i = 0; i < 6 && dashes[pen->style][i]; i++) d[n++] = dashes[pen->style][i];
            CGContextSetLineDash(c, 0, d, n);
        }
        CGContextAddPath(c, path);
        CGContextStrokePath(c);
    }
    CGPathRelease(path);
    CGContextRelease(c);
}

// Fonts: Core Text's, with the widths of characters rounded to whole pixels as GDI's are, kept as they are asked.
typedef struct {
    CTFontRef font;
    int64_t ascent, descent, leading, height, average, widest, weight;
    uint64_t italic, underline, strike, pitch;
    int16_t *widths;
} Font;

// Faces of Windows that the Mac lacks, and what stands in for them: Selawik, Carlito, Caladea and Inconsolata, which Mast
// brings, have the widths of the ones that they are for.
static const char *substitutes[][2] = {
    { "MS Shell Dlg", "Helvetica" }, { "MS Shell Dlg 2", "Helvetica" }, { "Segoe UI", "Selawik" },
    { "Segoe UI Light", "Selawik Light" }, { "Segoe UI Semilight", "Selawik Semilight" }, { "Segoe UI Semibold", "Selawik Semibold" },
    { "MS Sans Serif", "Helvetica" }, { "System", "Helvetica" }, { "Calibri", "Carlito" },
    { "Consolas", "Inconsolata" }, { "Lucida Console", "Menlo" }, { "Courier", "Courier New" }, { "Fixedsys", "Menlo" },
    { "Terminal", "Menlo" }, { "Cambria", "Caladea" }, { "Segoe UI Symbol", "Apple Symbols" },
    { "MS Gothic", "Hiragino Sans" }, { "MS UI Gothic", "Hiragino Sans" }, { "Meiryo", "Hiragino Sans" },
    { "MS Mincho", "Hiragino Mincho ProN" }, { "SimSun", "STSong" }, { "Microsoft YaHei", "PingFang SC" },
    { "Malgun Gothic", "Apple SD Gothic Neo" }, { "Gulim", "Apple SD Gothic Neo" }, { "Courier New", "Courier New" },
};

// A record of G_FONT_NEW: LOGFONTW's height, width, weight, italic, underline, strike-out, pitch and family; the
// face's UTF-16 and length.
typedef struct { int64_t height, width, weight; uint64_t italic, underline, strike, pitch, face, face_count; } FontAsk;

static CTFontRef make_font(CFStringRef face, CGFloat size, int64_t weight, uint64_t italic) {
    CTFontSymbolicTraits traits = 0;
    if (weight >= 600) traits |= kCTFontBoldTrait;
    if (italic) traits |= kCTFontItalicTrait;
    CTFontRef base = CTFontCreateWithName(face, size, NULL);
    if (!base) return NULL;
    if (!traits) return base;
    CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(base, size, NULL, traits, traits);
    if (!styled && (traits & kCTFontBoldTrait) && italic) styled = CTFontCreateCopyWithSymbolicTraits(base, size, NULL, kCTFontBoldTrait, kCTFontBoldTrait);
    if (styled) { CFRelease(base); base = styled; }
    if (italic && !(CTFontGetSymbolicTraits(base) & kCTFontItalicTrait)) {
        // A family without italics is slanted, as GDI does it: by a fifth.
        CGAffineTransform slant = { 1, 0, 0.2, 1, 0, 0 };
        CTFontRef slanted = CTFontCreateCopyWithAttributes(base, size, &slant, NULL);
        if (slanted) { CFRelease(base); base = slanted; }
    }
    return base;
}
// Whether a font is one of the Mac's interface's own, such as Helvetica, which Windows never had.
static int is_of_mac(CTFontRef f) {
    char path[4096] = "";
    CFURLRef url = CTFontCopyAttribute(f, kCTFontURLAttribute);
    if (url) { CFURLGetFileSystemRepresentation(url, true, (UInt8 *)path, sizeof path); CFRelease(url); }
    return !strncmp(path, "/System/", 8) && !strstr(path, "/Supplemental/");
}
// The height above and below the line, by the numbers that a font has for Windows, as GDI takes them. In the Mac's own fonts
// these mean little, so that those have Core Text's.
static void line_of(CTFontRef f, CGFloat *up, CGFloat *down) {
    *up = CTFontGetAscent(f);
    *down = CTFontGetDescent(f);
    if (is_of_mac(f)) return;
    CFDataRef d = CTFontCopyTable(f, kCTFontTableOS2, kCTFontTableOptionNoOptions);
    if (d && CFDataGetLength(d) >= 78) {
        const UInt8 *p = CFDataGetBytePtr(d) + 74;
        unsigned above = (unsigned)(p[0] << 8 | p[1]), below = (unsigned)(p[2] << 8 | p[3]);
        CGFloat unit = CTFontGetSize(f) / CTFontGetUnitsPerEm(f);
        if (above && above + below) { *up = above * unit; *down = below * unit; }
    }
    if (d) CFRelease(d);
}

static uint64_t font_new(FontAsk *ask) {
    mast_fonts();
    CFStringRef face = ask->face_count ? CFStringCreateWithCharacters(NULL, (const UniChar *)ask->face, (CFIndex)ask->face_count)
        : CFStringCreateWithCString(NULL, (ask->pitch & 3) == 1 ? "Courier New" : "Helvetica", kCFStringEncodingUTF8);
    for (size_t i = 0; i < sizeof substitutes / sizeof *substitutes; i++) {
        CFStringRef from = CFStringCreateWithCString(NULL, substitutes[i][0], kCFStringEncodingUTF8);
        int same = CFStringCompare(face, from, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
        CFRelease(from);
        if (same) { CFRelease(face); face = CFStringCreateWithCString(NULL, substitutes[i][1], kCFStringEncodingUTF8); break; }
    }
    // A face the Mac hasn't: by its pitch. Core Text gives another family for a name it doesn't know.
    CTFontRef probe = CTFontCreateWithName(face, 12, NULL);
    CFStringRef family = probe ? CTFontCopyFamilyName(probe) : NULL;
    if (!family || CFStringCompare(family, face, kCFCompareCaseInsensitive) != kCFCompareEqualTo) {
        CFRange space = CFStringFind(face, CFSTR(" "), 0);
        CFStringRef first = CFStringCreateWithSubstring(NULL, face, CFRangeMake(0, space.location == kCFNotFound ? CFStringGetLength(face) : space.location));
        if (!family || !CFStringHasPrefix(family, first)) {
            CFRelease(face);
            face = CFStringCreateWithCString(NULL, (ask->pitch & 3) == 1 ? "Menlo" : "Helvetica", kCFStringEncodingUTF8);
        }
        CFRelease(first);
    }
    if (family) CFRelease(family);
    if (probe) CFRelease(probe);
    int64_t h = ask->height;
    CGFloat size = 16;
    CTFontRef f = make_font(face, 100, ask->weight, ask->italic);
    if (!f) { CFRelease(face); return 0; }
    CGFloat up, down;
    line_of(f, &up, &down);
    CGFloat cell = up + down;
    // Negative: the characters' height, without the internal leading, which is the em. Positive: the cell's.
    if (h < 0) size = (CGFloat)-h;
    else if (h > 0) size = h * 100 / cell;
    else size = 13;
    CFRelease(f);
    f = make_font(face, size, ask->weight, ask->italic);
    CFRelease(face);
    if (!f) return 0;
    Font *ft = calloc(1, sizeof(Font));
    ft->font = f;
    line_of(f, &up, &down);
    ft->ascent = (int64_t)ceil(up);
    ft->descent = (int64_t)ceil(down);
    // Segoe UI's line is its height without the fraction: 15 pixels at 9 points, by which dialogs are laid out.
    CFStringRef name = CTFontCopyFamilyName(f);
    if (name && CFStringCompare(name, CFSTR("Selawik"), 0) == kCFCompareEqualTo) { ft->ascent = llround(up); ft->descent = (int64_t)(up + down) - ft->ascent; }
    if (name) CFRelease(name);
    ft->height = ft->ascent + ft->descent;
    if (h > 0 && ft->height != h) { ft->descent += h - ft->height; ft->height = h; }
    int64_t em = (int64_t)lround(size);
    ft->leading = ft->height > em ? ft->height - em : 0;
    ft->weight = ask->weight ? ask->weight : 400;
    ft->italic = ask->italic;
    ft->underline = ask->underline;
    ft->strike = ask->strike;
    ft->pitch = (CTFontGetSymbolicTraits(f) & kCTFontMonoSpaceTrait) ? 1 : 2;
    ft->widths = malloc(65536 * sizeof(int16_t));
    for (int i = 0; i < 65536; i++) ft->widths[i] = -1;
    // The average width is that of the lowercase letters and space, weighted as Windows did for its fonts.
    UniChar x = 'x';
    CGGlyph g;
    CGSize adv;
    CTFontGetGlyphsForCharacters(f, &x, &g, 1);
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &adv, 1);
    ft->average = (int64_t)lround(adv.width);
    if (ask->width > 0) ft->average = ask->width;
    UniChar m = 'W';
    CTFontGetGlyphsForCharacters(f, &m, &g, 1);
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &adv, 1);
    ft->widest = (int64_t)lround(adv.width);
    return (uint64_t)ft;
}

// The font that draws a character, and its glyph: the font's own, or the Mac's choice for it.
static CTFontRef glyph_of(Font *ft, const UniChar *c, int n, CGGlyph *g) {
    g[0] = 0; if (n > 1) g[1] = 0;
    if (CTFontGetGlyphsForCharacters(ft->font, c, g, n) && g[0]) return (CTFontRef)CFRetain(ft->font);
    CFStringRef s = CFStringCreateWithCharacters(NULL, c, n);
    CTFontRef other = CTFontCreateForString(ft->font, s, CFRangeMake(0, n));
    CFRelease(s);
    if (other && CTFontGetGlyphsForCharacters(other, c, g, n)) return other;
    if (other) CFRelease(other);
    g[0] = 0;
    return (CTFontRef)CFRetain(ft->font);
}
static int64_t width_of(Font *ft, const UniChar *c, int n) {
    if (n == 1 && ft->widths[c[0]] >= 0) return ft->widths[c[0]];
    CGGlyph g[2];
    CTFontRef f = glyph_of(ft, c, n, g);
    CGSize adv;
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, g, &adv, 1);
    CFRelease(f);
    int64_t w = (int64_t)lround(adv.width);
    if (c[0] == '\t' || c[0] < 32) w = 0;
    if (n == 1) ft->widths[c[0]] = (int16_t)w;
    return w;
}
// The width of text, and into `positions` if it isn't 0 where each unit ends.
static int64_t extent(Font *ft, const UniChar *text, uint64_t count, int64_t *positions) {
    int64_t x = 0;
    for (uint64_t i = 0; i < count; i++) {
        int n = (text[i] >= 0xD800 && text[i] < 0xDC00 && i + 1 < count) ? 2 : 1;
        x += width_of(ft, text + i, n);
        if (positions) { positions[i] = x; if (n == 2) positions[i + 1] = x; }
        i += n - 1;
    }
    return x;
}

// A record of G_TEXT: the font, the text and its length, where the cell's top left goes, the colours, whether the
// background is filled (OPAQUE), the rectangle that ETO_OPAQUE fills and ETO_CLIPPED clips to with its flags (2
// fill, 4 clip), and lpDx's advances or 0.
typedef struct {
    uint64_t font, text, count;
    int64_t x, y;
    uint64_t color, background, opaque;
    int64_t l, t, r, b;
    uint64_t flags, advances;
} Text;

static void draw_text(Target *tg, Text *tx) {
    Font *ft = (Font *)tx->font;
    if (!ft) return;
    const UniChar *s = (const UniChar *)tx->text;
    int64_t *ends = malloc(sizeof(int64_t) * (tx->count + 1));
    int64_t total = extent(ft, s, tx->count, ends);
    if (tx->advances) {
        int32_t *dx = (int32_t *)tx->advances;
        int64_t x = 0;
        for (uint64_t i = 0; i < tx->count; i++) { x += dx[i]; ends[i] = x; }
        total = x;
    }
    if (tx->flags & 2) {
        Brush b = { 0, tx->background };
        fill(tg, tx->l, tx->t, tx->r, tx->b, &b, 13);
    }
    // Clipped also to ETO_CLIPPED's rectangle.
    Target clipped_target = *tg;
    int64_t *rects = NULL;
    if (tx->flags & 4) {
        rects = malloc(sizeof(int64_t) * 4 * (tg->clip_count ? tg->clip_count : 1));
        uint64_t n = 0;
        int64_t *c = (int64_t *)tg->clips;
        for (uint64_t i = 0; i < tg->clip_count; i++, c += 4) {
            int64_t l = c[0] > tx->l ? c[0] : tx->l, t = c[1] > tx->t ? c[1] : tx->t, r = c[2] < tx->r ? c[2] : tx->r, b = c[3] < tx->b ? c[3] : tx->b;
            if (l < r && t < b) { rects[4 * n] = l; rects[4 * n + 1] = t; rects[4 * n + 2] = r; rects[4 * n + 3] = b; n++; }
        }
        clipped_target.clips = (uint64_t)rects;
        clipped_target.clip_count = n;
    }
    Target *t = &clipped_target;
    if (tx->opaque && !(tx->flags & 2)) {
        Brush b = { 0, tx->background };
        fill(t, tx->x, tx->y, tx->x + total, tx->y + ft->height, &b, 13);
    }
    CGContextRef c = context(t);
    if (c) {
        CGContextSetShouldSmoothFonts(c, false);
        CGContextSetShouldSubpixelPositionFonts(c, false);
        CGContextSetShouldSubpixelQuantizeFonts(c, true);
        CGContextSetTextMatrix(c, CGAffineTransformMakeScale(1, -1));
        set_color(c, tx->color, 0);
        int64_t baseline = tx->y + ft->ascent;
        int64_t x = tx->x;
        for (uint64_t i = 0; i < tx->count; i++) {
            int n = (s[i] >= 0xD800 && s[i] < 0xDC00 && i + 1 < tx->count) ? 2 : 1;
            CGGlyph g[2];
            if (s[i] >= 32 && s[i] != 0x7F) {
                CTFontRef f = glyph_of(ft, s + i, n, g);
                // Glyphs' positions are in text space, which the text matrix flips back upright: y goes up there.
                CGPoint p = CGPointMake(x, -baseline);
                if (g[0]) CTFontDrawGlyphs(f, g, &p, 1, c);
                CFRelease(f);
            }
            x = tx->x + ends[i + n - 1];
            i += n - 1;
        }
        if (ft->underline || ft->strike) {
            CGContextSetShouldAntialias(c, false);
            if (ft->underline) CGContextFillRect(c, CGRectMake(tx->x, baseline + 1, total, 1));
            if (ft->strike) CGContextFillRect(c, CGRectMake(tx->x, baseline - ft->ascent / 3, total, 1));
        }
        CGContextRelease(c);
    }
    free(rects);
    free(ends);
}

// A record of G_CONVERT: pixels from one layout to another. Each side: where, width, height, bytes a row, bits a
// pixel (1, 4, 8, 16, 24 or 32), its colour table (RGBQUADs) and their count, and the masks of 16 and 32 bits
// (0 for 5-5-5 and 8-8-8). Rows go top down on both sides: the runtime gives a bottom-up DIB's last row and a
// negative stride.
typedef struct { uint64_t bits; int64_t width, height, stride; uint64_t depth, table, colors, red, green, blue; } Layout;

static uint32_t read_pixel(Layout *l, int64_t x, int64_t y) {
    uint8_t *row = (uint8_t *)l->bits + y * l->stride;
    uint32_t *table = (uint32_t *)l->table;
    switch (l->depth) {
    case 1: { uint32_t i = (row[x >> 3] >> (7 - (x & 7))) & 1; return i < l->colors ? table[i] & 0xFFFFFF : (i ? 0xFFFFFF : 0); }
    case 4: { uint32_t i = (row[x >> 1] >> ((x & 1) ? 0 : 4)) & 15; return i < l->colors ? table[i] & 0xFFFFFF : 0; }
    case 8: { uint32_t i = row[x]; return i < l->colors ? table[i] & 0xFFFFFF : 0; }
    case 16: {
        uint32_t v = ((uint16_t *)row)[x];
        if (l->red) {
            uint32_t out = 0, masks[3] = { (uint32_t)l->blue, (uint32_t)l->green, (uint32_t)l->red };
            for (int c = 0; c < 3; c++) {
                uint32_t m = masks[c]; if (!m) continue;
                int shift = __builtin_ctz(m), bits = __builtin_popcount(m);
                uint32_t part = (v & m) >> shift;
                out |= ((part * 255 + ((1u << bits) - 1) / 2) / ((1u << bits) - 1)) << (8 * c);
            }
            return out;
        }
        uint32_t r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
        return ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (b << 3 | b >> 2);
    }
    case 24: return row[3 * x] | (row[3 * x + 1] << 8) | (row[3 * x + 2] << 16);
    default: {
        uint32_t v = ((uint32_t *)row)[x];
        if (l->red && l->red != 0xFF0000) {
            uint32_t out = 0, masks[3] = { (uint32_t)l->blue, (uint32_t)l->green, (uint32_t)l->red };
            for (int c = 0; c < 3; c++) { uint32_t m = masks[c]; if (!m) continue; out |= (((v & m) >> __builtin_ctz(m)) & 0xFF) << (8 * c); }
            return out | (v & 0xFF000000);
        }
        return v;
    }
    }
}
static int nearest(Layout *l, uint32_t p) {
    uint32_t *table = (uint32_t *)l->table;
    int best = 0; int64_t bd = INT64_MAX;
    for (uint64_t i = 0; i < l->colors; i++) {
        int64_t dr = (int64_t)((table[i] >> 16) & 0xFF) - ((p >> 16) & 0xFF), dg = (int64_t)((table[i] >> 8) & 0xFF) - ((p >> 8) & 0xFF),
                db = (int64_t)(table[i] & 0xFF) - (p & 0xFF);
        int64_t d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = (int)i; if (!d) break; }
    }
    return best;
}
static void write_pixel(Layout *l, int64_t x, int64_t y, uint32_t p) {
    uint8_t *row = (uint8_t *)l->bits + y * l->stride;
    switch (l->depth) {
    case 1: { int i = l->colors ? nearest(l, p) : ((p & 0xFFFFFF) ? 1 : 0); if (i) row[x >> 3] |= 0x80 >> (x & 7); else row[x >> 3] &= ~(0x80 >> (x & 7)); break; }
    case 4: { int i = nearest(l, p); row[x >> 1] = (x & 1) ? (row[x >> 1] & 0xF0) | i : (row[x >> 1] & 0x0F) | (i << 4); break; }
    case 8: row[x] = (uint8_t)nearest(l, p); break;
    case 16: {
        uint32_t r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
        if (l->green == 0x7E0) ((uint16_t *)row)[x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        else ((uint16_t *)row)[x] = (uint16_t)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
        break;
    }
    case 24: row[3 * x] = p & 0xFF; row[3 * x + 1] = (p >> 8) & 0xFF; row[3 * x + 2] = (p >> 16) & 0xFF; break;
    default: ((uint32_t *)row)[x] = p; break;
    }
}
static void convert(Layout *from, Layout *to) {
    int64_t w = from->width < to->width ? from->width : to->width, h = from->height < to->height ? from->height : to->height;
    if (from->depth == 32 && to->depth == 32 && !from->red && !to->red) {
        for (int64_t y = 0; y < h; y++) memcpy((uint8_t *)to->bits + y * to->stride, (uint8_t *)from->bits + y * from->stride, (size_t)w * 4);
        return;
    }
    for (int64_t y = 0; y < h; y++)
        for (int64_t x = 0; x < w; x++) write_pixel(to, x, y, read_pixel(from, x, y));
}

// A glyph's outline as numbers: for each part its kind, then its points in 65536ths of a pixel. A move 0, a line 1, a
// quadratic curve 2, a cubic one 3, a contour's end 4: Core Graphics' own numbers.
typedef struct { int64_t *to; uint64_t n, room; } Outline;
static void outline_part(void *info, const CGPathElement *e) {
    static const int points[] = { 1, 1, 2, 3, 0 };
    Outline *o = info;
    int count = points[e->type];
    if (!o->room) return;
    if (o->n + 1 + 2 * (uint64_t)count > o->room) { o->room = 0; return; }
    o->to[o->n++] = e->type;
    for (int i = 0; i < count; i++) { o->to[o->n++] = llround(e->points[i].x * 65536); o->to[o->n++] = llround(e->points[i].y * 65536); }
}

// The Mac's font files, as C:\Windows\Fonts has them: by their own names, and those that programs open by the names of
// Windows' own by these too.
static const struct { const char *name, *file; } windows_names[] = {
    { "arialbd.ttf", "Arial Bold.ttf" }, { "ariali.ttf", "Arial Italic.ttf" }, { "arialbi.ttf", "Arial Bold Italic.ttf" }, { "ariblk.ttf", "Arial Black.ttf" },
    { "cour.ttf", "Courier New.ttf" }, { "courbd.ttf", "Courier New Bold.ttf" }, { "couri.ttf", "Courier New Italic.ttf" }, { "courbi.ttf", "Courier New Bold Italic.ttf" },
    { "times.ttf", "Times New Roman.ttf" }, { "timesbd.ttf", "Times New Roman Bold.ttf" }, { "timesi.ttf", "Times New Roman Italic.ttf" }, { "timesbi.ttf", "Times New Roman Bold Italic.ttf" },
    { "verdanab.ttf", "Verdana Bold.ttf" }, { "verdanai.ttf", "Verdana Italic.ttf" }, { "verdanaz.ttf", "Verdana Bold Italic.ttf" }, { "tahomabd.ttf", "Tahoma Bold.ttf" },
    { "georgiab.ttf", "Georgia Bold.ttf" }, { "georgiai.ttf", "Georgia Italic.ttf" }, { "georgiaz.ttf", "Georgia Bold Italic.ttf" },
    { "trebuc.ttf", "Trebuchet MS.ttf" }, { "trebucbd.ttf", "Trebuchet MS Bold.ttf" }, { "trebucit.ttf", "Trebuchet MS Italic.ttf" }, { "trebucbi.ttf", "Trebuchet MS Bold Italic.ttf" },
    { "comic.ttf", "Comic Sans MS.ttf" }, { "comicbd.ttf", "Comic Sans MS Bold.ttf" }, { "micross.ttf", "Microsoft Sans Serif.ttf" }, { "wingding.ttf", "Wingdings.ttf" },
    { "segoeui.ttf", "selawk.ttf" }, { "segoeuib.ttf", "selawkb.ttf" }, { "segoeuil.ttf", "selawkl.ttf" }, { "segoeuisl.ttf", "selawksl.ttf" }, { "seguisb.ttf", "selawksb.ttf" },
    { "calibri.ttf", "Carlito-Regular.ttf" }, { "calibrib.ttf", "Carlito-Bold.ttf" }, { "calibrii.ttf", "Carlito-Italic.ttf" }, { "calibriz.ttf", "Carlito-BoldItalic.ttf" },
    { "cambriab.ttf", "Caladea-Bold.ttf" }, { "cambriai.ttf", "Caladea-Italic.ttf" }, { "cambriaz.ttf", "Caladea-BoldItalic.ttf" },
    { "consola.ttf", "Inconsolata-SemiExpanded.ttf" }, { "consolab.ttf", "Inconsolata-SemiExpandedBold.ttf" }, { "lucon.ttf", "Menlo.ttc" },
    { "seguisym.ttf", "Apple Symbols.ttf" }, { "seguiemj.ttf", "Apple Color Emoji.ttc" }, { "cambria.ttc", "Caladea-Regular.ttf" },
};
typedef struct { char *name, *path; } FontPath;
static FontPath *font_paths;
static size_t font_path_count;
static int by_name(const void *a, const void *b) { return strcasecmp(((const FontPath *)a)->name, ((const FontPath *)b)->name); }
static void find_font_paths(void *unused) {
    (void)unused;
    mast_fonts();
    CFArrayRef urls = CTFontManagerCopyAvailableFontURLs();
    CFIndex n = urls ? CFArrayGetCount(urls) : 0;
    size_t more = sizeof windows_names / sizeof *windows_names;
    FontPath *list = calloc((size_t)n + more, sizeof *list);
    size_t count = 0;
    for (CFIndex i = 0; list && i < n; i++) {
        char path[4096];
        if (!CFURLGetFileSystemRepresentation(CFArrayGetValueAtIndex(urls, i), true, (UInt8 *)path, sizeof path) || path[0] != '/') continue;
        const char *name = strrchr(path, '/') + 1;
        if (!*name || *name == '.') continue;
        list[count].path = strdup(path + 1);
        list[count].name = strdup(name);
        if (list[count].path && list[count].name) count++;
    }
    if (urls) CFRelease(urls);
    if (count) qsort(list, count, sizeof *list, by_name);
    // A collection of fonts has a URL for each of them.
    size_t kept = 0;
    for (size_t i = 0; i < count; i++) if (!kept || by_name(&list[kept - 1], &list[i])) list[kept++] = list[i];
    count = kept;
    for (size_t i = 0; i < more && kept; i++) {
        FontPath wanted = { (char *)windows_names[i].file, NULL }, known = { (char *)windows_names[i].name, NULL };
        FontPath *real = bsearch(&wanted, list, kept, sizeof *list, by_name);
        if (real && !bsearch(&known, list, kept, sizeof *list, by_name)) list[count++] = (FontPath){ known.name, real->path };
    }
    if (count) qsort(list, count, sizeof *list, by_name);
    font_paths = list;
    font_path_count = count;
}
static void know_font_paths(void) {
    static dispatch_once_t once;
    dispatch_once_f(&once, NULL, find_font_paths);
}

uint64_t mast_gdi(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    switch (what) {
    case G_FILL: {
        // a: the target; b: a rectangle (four 64-bit numbers); c: the brush; d: the binary raster operation.
        int64_t *r = (int64_t *)b;
        fill((Target *)a, r[0], r[1], r[2], r[3], (Brush *)c, d ? d : 13);
        return 1;
    }
    case G_BLIT: blit((Target *)a, (Blit *)b); return 1;
    case G_OUTLINE: {
        // a: the font; b: a UTF-16 unit; c: room for d 64-bit numbers. How many the outline takes; 0 if too many.
        Font *ft = (Font *)a;
        if (!ft) return 0;
        UniChar ch = (UniChar)b;
        CGGlyph g[2];
        CTFontRef f = glyph_of(ft, &ch, 1, g);
        CGPathRef path = g[0] ? CTFontCreatePathForGlyph(f, g[0], NULL) : NULL;
        CFRelease(f);
        if (!path) return 0;
        Outline o = { (int64_t *)c, 0, d };
        CGPathApply(path, &o, outline_part);
        CGPathRelease(path);
        return o.room ? o.n : 0;
    }
    case G_DECODE: return decode(a, b, (uint64_t *)c);
    case G_LINE: {
        // a: the target; b: the two points; c: the pen; d: the binary raster operation; e: the background brush
        // that the gaps of a styled pen get, or 0 (TRANSPARENT).
        int64_t *p = (int64_t *)b;
        Pen *pen = (Pen *)c;
        if (pen->width <= 1) { draw_line((Target *)a, p[0], p[1], p[2], p[3], pen, d ? d : 13, (Brush *)e); return 1; }
        Shape s = { 4 };
        int64_t pts[4] = { p[0], p[1], p[2], p[3] };
        s.points = (uint64_t)pts; s.count = 2; s.pen = c;
        shape((Target *)a, &s);
        return 1;
    }
    case G_SHAPE: shape((Target *)a, (Shape *)b); return 1;
    case G_FONT_NEW: return font_new((FontAsk *)a);
    case G_FONT_FREE: {
        Font *ft = (Font *)a;
        if (ft) { CFRelease(ft->font); free(ft->widths); free(ft); }
        return 1;
    }
    case G_FONT_METRICS: {
        // Into b: height, ascent, descent, internal leading, external leading, average width, widest, weight,
        // italic, underline, strike-out, pitch (1 fixed, 2 variable).
        Font *ft = (Font *)a;
        int64_t *o = (int64_t *)b;
        if (!ft) return 0;
        o[0] = ft->height; o[1] = ft->ascent; o[2] = ft->descent; o[3] = ft->leading; o[4] = 0;
        o[5] = ft->average; o[6] = ft->widest; o[7] = ft->weight; o[8] = (int64_t)ft->italic;
        o[9] = (int64_t)ft->underline; o[10] = (int64_t)ft->strike; o[11] = (int64_t)ft->pitch;
        return 1;
    }
    case G_FONT_NAME: {
        // Into b, room for c units: the face's family name in UTF-16. Its length.
        Font *ft = (Font *)a;
        if (!ft) return 0;
        CFStringRef n = CTFontCopyFamilyName(ft->font);
        CFIndex len = CFStringGetLength(n);
        if (b && c) CFStringGetCharacters(n, CFRangeMake(0, len < (CFIndex)c ? len : (CFIndex)c), (UniChar *)b);
        CFRelease(n);
        return (uint64_t)len;
    }
    case G_TEXT_EXTENT: {
        // a: the font; b: UTF-16, c: its length; d: where each unit ends, or 0. The width.
        Font *ft = (Font *)a;
        if (!ft) return 0;
        return (uint64_t)extent(ft, (const UniChar *)b, c, (int64_t *)d);
    }
    case G_TEXT: draw_text((Target *)a, (Text *)b); return 1;
    // Where the font file of a name is, from the root of the Mac's volume, or 0; the text stays.
    case G_FONT_FILE: {
        know_font_paths();
        FontPath wanted = { (char *)a, NULL };
        FontPath *found = font_path_count ? bsearch(&wanted, font_paths, font_path_count, sizeof *font_paths, by_name) : NULL;
        return found ? (uint64_t)found->path : 0;
    }
    // The names of all, each with an end, into room for b bytes at a, and how many bytes that takes.
    case G_FONT_FILES: {
        know_font_paths();
        uint64_t size = 0;
        for (size_t i = 0; i < font_path_count; i++) {
            size_t n = strlen(font_paths[i].name) + 1;
            if (size + n <= b) memcpy((char *)a + size, font_paths[i].name, n);
            size += n;
        }
        return size;
    }
    // The folder that those paths are from, one more than its descriptor.
    case G_FONT_ROOT: return (uint64_t)(open("/", O_SEARCH | O_DIRECTORY | O_CLOEXEC) + 1);
    case G_CONVERT: convert((Layout *)a, (Layout *)b); return 1;
    }
    return 0;
}
