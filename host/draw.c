// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/draw.c: gdi32's drawing, behind mast_gdi(what, ...). Fills and blits with any raster operation, lines,
// shapes and text, into a target of 32-bit pixels with clip rectangles. Shapes are paths, see paths.h, and text uses
// Core Graphics and Core Text; the rest is plain loops. Plain C, so that the runtime's tests use it too.

#include "added-fonts.h"
#include "fonts.h"
#include "paths.h"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <os/lock.h>
#include "print.h"
#include "build/readers/readers.h"

enum { G_FILL = 1, G_BLIT, G_LINE, G_SHAPE, G_FONT_NEW, G_FONT_METRICS, G_TEXT_EXTENT, G_TEXT, G_CONVERT, G_FONT_FREE, G_FONT_NAME, G_DECODE, G_OUTLINE = 13, G_FONT_FILE, G_FONT_FILES, G_FONT_ROOT,
    G_PATH, G_PATH_MAKE, G_PATH_ROWS, G_ARC, G_TEXT_PATH, G_BLIT_MAPPED, G_FONT_ADD, G_FONT_REMOVE, G_FAMILIES, G_FACES, G_FONT_OUTLINE, G_FONT_DATA, G_KERNING, G_GLYPHS, G_BRING, G_CONVERT_CHANGED, G_PROFILE, G_FONT_NAMES };

// Where drawing goes: 32-bit pixels (B, G, R, then a byte GDI leaves 0), clipped to rectangles of device
// coordinates, each left, top, right and bottom. `guest` is 0, or the Layout of a DIB section's bits in another format, which
// the pixels stand for: only what a call reads or draws on is taken from there and put back, see `bring`.
typedef struct { uint64_t pixels, width, height, stride, clip_count, clips, guest; } Target;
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
// with `key`), 8 AlphaBlend with `blend` (BLENDFUNCTION's bytes), 16 HALFTONE, by which a source that is made smaller gives
// the average of the pixels that come together; the text and background colours, which a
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
// What a blit makes of a pixel. `sp` is the source's, if there is one.
typedef struct { uint64_t flags, rop; uint32_t text, back, key, alpha; int sourced, per_pixel; Brush *brush; } Mix;
static Mix mix_of(const Blit *bl) {
    return (Mix){ bl->flags, (bl->rop >> 16) & 0xFF, pixel_of(bl->text), pixel_of(bl->background), pixel_of(bl->key), (uint32_t)(bl->blend >> 16) & 0xFF,
        bl->source != 0, (bl->blend >> 24) & 1, (Brush *)bl->brush };
}
// A raster operation on all of a pixel's 32 bits, between two bitmaps that have as many (flag 32): a program may keep an alpha there, or
// something else than a picture, as dgVoodoo does with its code. A paint's fourth byte is 0.
static uint32_t whole_rop(uint32_t code, uint32_t p, uint32_t s, uint32_t d) {
    uint32_t v = 0;
    for (int k = 0; k < 8; k++) if (code >> k & 1) v |= (k & 4 ? p : ~p) & (k & 2 ? s : ~s) & (k & 1 ? d : ~d);
    return v;
}
static inline void mix(const Mix *m, uint32_t *at, int64_t px, int64_t py, uint32_t sp) {
    uint32_t pp = 0, dp = *at;
    if (m->sourced) {
        if (m->flags & 8) {
            // AlphaBlend: the source is premultiplied when it has alpha of its own.
            uint32_t sca = m->alpha, sa = m->per_pixel ? (sp >> 24) * sca / 255 : sca;
            uint32_t out = 0;
            for (int ch = 0; ch < 24; ch += 8) {
                uint32_t sc = (sp >> ch) & 0xFF, dc = (dp >> ch) & 0xFF;
                uint32_t v = m->per_pixel ? (sc * sca / 255 + dc * (255 - sa) / 255) : (sc * sa + dc * (255 - sa)) / 255;
                out |= (v > 255 ? 255 : v) << ch;
            }
            uint32_t da = (dp >> 24), oa = sa + da * (255 - sa) / 255;
            *at = out | (oa << 24);
            return;
        }
        if (m->flags & 4) { if ((sp & 0xFFFFFF) != m->key) *at = sp & 0xFFFFFF; return; }
        if ((m->flags & 1) && !(m->flags & 2)) sp = (sp & 0xFFFFFF) ? m->back : m->text;
        else if ((m->flags & 2) && !(m->flags & 1)) sp = ((sp & 0xFFFFFF) == m->back) ? 0xFFFFFF : 0;
    }
    if (m->brush) { if (!brush_pixel(m->brush, px, py, &pp)) pp = 0; }
    uint32_t v = m->sourced && m->flags & 32 ? whole_rop((uint32_t)m->rop, pp & 0xFFFFFF, sp, dp) : rop3(m->rop, pp, sp, dp);
    if (m->flags & 2) v = v ? 0xFFFFFF : 0;
    *at = v;
}
static void blit_now(Target *d, Blit *bl);
// A source that shares the destination's pixels is copied first, so that overlapping rectangles move as one.
static void blit(Target *d, Blit *bl) {
    Target *s = (Target *)bl->source;
    if (!s || s->pixels != d->pixels || bl->sw == 0 || bl->sh == 0) { blit_now(d, bl); return; }
    int64_t sx = bl->sx, sy = bl->sy, sw = bl->sw, sh = bl->sh;
    if (sw < 0) { sx += sw; sw = 1 - sw; }
    if (sh < 0) { sy += sh; sh = 1 - sh; }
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
// What readers/pixels.blood does with a whole row: 1 AlphaBlend, 2 TransparentBlt, 3 a raster operation with one color of the
// paint, or without it. 0 is pixel by pixel: a monochrome side, or a paint that has a pattern.
static int row_way(const Mix *m, uint32_t *paint) {
    *paint = 0;
    if (m->sourced && m->flags & 8) return 1;
    if (m->sourced && m->flags & 4) return 2;
    if (m->flags & 2 || (m->sourced && m->flags & 1)) return 0;
    if ((m->rop >> 4 & 15) == (m->rop & 15) || !m->brush || m->brush->kind == 3) return 3;
    if (m->brush->kind != 0) return 0;
    *paint = pixel_of(m->brush->color);
    return 3;
}
// The averages of the blocks of a rectangle of `s` that become the pixels of one of w by h, of which the rows `from` to `to` are
// needed. The others are left as they come.
static uint32_t *averaged(Target *s, int64_t left, int64_t top, int64_t sw, int64_t sh, int64_t w, int64_t h, int64_t from, int64_t to) {
    uint32_t *out = malloc((size_t)(w * h) * 4);
    uint64_t *sums = out ? malloc((size_t)w * 24) : NULL;
    if (!sums) { free(out); return NULL; }
    for (int64_t y = from; y < to; y++) {
        int64_t t = y * sh / h, b = (y + 1) * sh / h;
        if (b <= t) b = t + 1;
        memset(sums, 0, (size_t)w * 24);
        for (int64_t sy = t; sy < b; sy++) {
            const uint32_t *p = pixel_at(s, left, top + sy);
            for (int64_t x = 0; x < w; x++) {
                uint64_t *q = sums + 3 * x;
                int64_t l = x * sw / w, r = (x + 1) * sw / w;
                do { uint32_t v = p[l]; q[0] += v & 0xFF; q[1] += v >> 8 & 0xFF; q[2] += v >> 16 & 0xFF; } while (++l < r);
            }
        }
        for (int64_t x = 0; x < w; x++) {
            const uint64_t *q = sums + 3 * x;
            int64_t wide = (x + 1) * sw / w - x * sw / w;
            uint64_t n = (uint64_t)((wide > 0 ? wide : 1) * (b - t));
            out[y * w + x] = (uint32_t)((q[0] + n / 2) / n | (q[1] + n / 2) / n << 8 | (q[2] + n / 2) / n << 16);
        }
    }
    free(sums);
    return out;
}
static void row_whole(uint32_t *to, const uint32_t *from, size_t n, uint32_t code, uint32_t paint) {
    if (code == 0xCC) { memmove(to, from, n * 4); return; }
    for (size_t i = 0; i < n; i++) to[i] = whole_rop(code, paint, from[i], to[i]);
}
static void blit_now(Target *d, Blit *bl) {
    Target *s = (Target *)bl->source;
    int64_t x = bl->x, y = bl->y, w = bl->w, h = bl->h;
    int mirror_x = 0, mirror_y = 0;
    if (w < 0) { x += w; w = -w; mirror_x = 1; }
    if (h < 0) { y += h; h = -h; mirror_y = 1; }
    if (w == 0 || h == 0) return;
    int64_t sw = bl->sw, sh = bl->sh;
    // A source that goes to the left begins with its corner's own pixel, unless there is none.
    int64_t left = bl->sx, top = bl->sy;
    if (sw < 0) { mirror_x ^= 1; left += sw + (s && left < (int64_t)s->width); sw = -sw; }
    if (sh < 0) { mirror_y ^= 1; top += sh + (s && top < (int64_t)s->height); sh = -sh; }
    // What HALFTONE makes smaller is made so first, and then drawn as it is.
    Target less = { 0 };
    if (s && bl->flags & 16 && !(bl->flags & 15) && (sw > w || sh > h) && left >= 0 && top >= 0 && left + sw <= (int64_t)s->width && top + sh <= (int64_t)s->height) {
        int64_t nw = sw > w ? w : sw, nh = sh > h ? h : sh, first = y < 0 ? -y : 0, last = y + h > (int64_t)d->height ? (int64_t)d->height - y : h;
        if (first >= last) return;
        int64_t a = mirror_y ? h - last : first, b = mirror_y ? h - first : last;
        less.pixels = (uint64_t)averaged(s, left, top, sw, sh, nw, nh, a * nh / h, (b * nh + h - 1) / h);
        if (less.pixels) { less.width = (uint64_t)nw; less.height = (uint64_t)nh; less.stride = (uint64_t)nw * 4; s = &less; left = top = 0; sw = nw; sh = nh; }
    }
    Mix how = mix_of(bl);
    uint32_t paint;
    int way = row_way(&how, &paint);
    // The places of a stretched or mirrored row in the source, and the row that they make. Without a source it is zeros.
    int plain = s && sw == w && !mirror_x;
    uint32_t *places = way && !plain && d->width <= 0x100000 ? calloc(d->width, 8) : NULL, *picked = places ? places + d->width : NULL;
    if (!plain && !places) way = 0;
    clipped(d, x, y, x + w, y + h, ^(int64_t l, int64_t t, int64_t r, int64_t b) {
        int rows = way;
        if (s && way) {
            int64_t first = left + (mirror_x ? w - 1 - (l - x) : l - x) * sw / w, last = left + (mirror_x ? w - 1 - (r - 1 - x) : r - 1 - x) * sw / w;
            if (first < 0 || last < 0 || first >= (int64_t)s->width || last >= (int64_t)s->width) rows = 0;
            if (rows && !plain) for (int64_t px = l; px < r; px++) places[px - l] = (uint32_t)(left + (mirror_x ? w - 1 - (px - x) : px - x) * sw / w);
        }
        int64_t have = -1;
        for (int64_t py = t; py < b; py++) {
            int64_t sy = 0;
            if (s) {
                int64_t oy = py - y;
                if (mirror_y) oy = h - 1 - oy;
                sy = top + oy * sh / h;
                if (sy < 0 || sy >= (int64_t)s->height) continue;
            }
            uint32_t *row = pixel_at(d, 0, py);
            if (rows) {
                size_t n = (size_t)(r - l);
                const uint32_t *from = plain ? pixel_at(s, left + l - x, sy) : picked;
                if (s && !plain && have != sy) { mast_row_pick(picked, n, pixel_at(s, 0, sy), s->width, places, n); have = sy; }
                if (rows == 1) mast_row_blend(row + l, n, from, n, how.alpha, (uint32_t)how.per_pixel);
                else if (rows == 2) mast_row_key(row + l, n, from, n, how.key);
                else if (s && how.flags & 32) row_whole(row + l, from, n, (uint32_t)how.rop, paint);
                else mast_row_rop(row + l, n, from, n, (uint32_t)how.rop, paint);
                continue;
            }
            for (int64_t px = l; px < r; px++) {
                uint32_t sp = 0;
                if (s) {
                    int64_t ox = px - x;
                    if (mirror_x) ox = w - 1 - ox;
                    int64_t sx = left + ox * sw / w;
                    if (sx < 0 || sx >= (int64_t)s->width) continue;
                    sp = *pixel_at(s, sx, sy);
                }
                mix(&how, row + px, px, py, sp);
            }
        }
    });
    free(places);
    free((void *)less.pixels);
}

// A record of G_BLIT_MAPPED: a blit whose destination isn't an upright rectangle, or that has a mask. `m` takes the source's
// rectangle as a square of 1 by 1 to the device: x's part of x, x's of y, y's of x, y's of y, and the shifts. The mask is a
// monochrome Target, or 0, of which the rectangle at mx and my is laid over the source's; where it is black, the raster
// operation is `other`, or if `keeps` nothing is drawn.
typedef struct { Blit b; double m[6]; uint64_t mask; int64_t mx, my, mw, mh; uint64_t other, keeps; } Mapped;
static void blit_mapped(Target *d, Mapped *q) {
    Blit *bl = &q->b;
    const double *m = q->m;
    double det = m[0] * m[3] - m[1] * m[2];
    if (fabs(det) < 1e-9) return;
    Target s = { 0 }, k = { 0 };
    uint32_t *copy = NULL;
    if (bl->source) {
        s = *(Target *)bl->source;
        if (s.pixels == d->pixels) {
            copy = malloc(s.width * s.height * 4);
            if (!copy) return;
            for (uint64_t y = 0; y < s.height; y++) memcpy(copy + y * s.width, pixel_at(&s, 0, (int64_t)y), s.width * 4);
            s.pixels = (uint64_t)copy;
            s.stride = s.width * 4;
        }
    }
    if (q->mask) k = *(Target *)q->mask;
    double l = m[4] + fmin(m[0], 0) + fmin(m[2], 0), r = m[4] + fmax(m[0], 0) + fmax(m[2], 0);
    double t = m[5] + fmin(m[1], 0) + fmin(m[3], 0), b = m[5] + fmax(m[1], 0) + fmax(m[3], 0);
    Mix on = mix_of(bl), off = on;
    off.rop = (q->other >> 16) & 0xFF;
    Target *src = &s, *mask = &k;
    clipped(d, (int64_t)floor(fmax(l, -1e6)), (int64_t)floor(fmax(t, -1e6)), (int64_t)ceil(fmin(r, 1e6)) + 1, (int64_t)ceil(fmin(b, 1e6)) + 1, ^(int64_t cl, int64_t ct, int64_t cr, int64_t cb) {
        for (int64_t py = ct; py < cb; py++) {
            uint32_t *row = pixel_at(d, 0, py);
            for (int64_t px = cl; px < cr; px++) {
                // A whole number is an edge between pixels here, so a pixel's middle is half further.
                double dx = px + 0.5 - m[4], dy = py + 0.5 - m[5];
                double u = (dx * m[3] - dy * m[2]) / det, v = (dy * m[0] - dx * m[1]) / det;
                if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
                const Mix *how = &on;
                if (q->mask) {
                    int64_t kx = q->mx + (int64_t)(u * (double)q->mw), ky = q->my + (int64_t)(v * (double)q->mh);
                    int white = kx >= 0 && ky >= 0 && kx < (int64_t)mask->width && ky < (int64_t)mask->height && (*pixel_at(mask, kx, ky) & 0xFFFFFF);
                    if (!white) { if (q->keeps) continue; how = &off; }
                }
                uint32_t sp = 0;
                if (bl->source) {
                    int64_t sx = bl->sx + (int64_t)floor(u * (double)bl->sw), sy = bl->sy + (int64_t)floor(v * (double)bl->sh);
                    if (sx < 0 || sy < 0 || sx >= (int64_t)src->width || sy >= (int64_t)src->height) continue;
                    sp = *pixel_at(src, sx, sy);
                }
                mix(how, row + px, px, py, sp);
            }
        }
    });
    free(copy);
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
static void set_color(CGContextRef c, uint64_t colorref) {
    CGContextSetRGBFillColor(c, (colorref & 0xFF) / 255.0, ((colorref >> 8) & 0xFF) / 255.0, ((colorref >> 16) & 0xFF) / 255.0, 1);
}

// Fills the inside of a path, and draws along it.
static void fill_rows(Target *t, const PathPoint *p, size_t n, int winding, Brush *br, uint64_t code) {
    if (!br || br->kind == 3) return;
    path_rows(p, n, winding, 0, (int64_t)t->height, ^(int64_t y, int64_t l, int64_t r) { fill(t, l, y, r, y + 1, br, code); });
}
static void draw_path(Target *t, PathAsk *a) {
    const PathPoint *p = (const PathPoint *)a->points;
    uint64_t code = a->rop ? a->rop : 13;
    if (a->brush) {
        Points lines = flattened(p, a->count, a->x, a->y);
        fill_rows(t, lines.at, lines.n, a->mode == 2, (Brush *)a->brush, code);
        free(lines.at);
    }
    Stroke *s = (Stroke *)a->stroke;
    if (!s) return;
    Brush plain = { 0, s->color };
    Brush *br = s->brush ? (Brush *)s->brush : &plain;
    if (s->thin) {
        int64_t total = 0;
        size_t dashes = s->dash_count > 16 ? 16 : s->dash_count;
        for (size_t i = 0; i < dashes; i++) total += (int64_t)s->dashes[i];
        thin_pixels(p, a->count, a->x, a->y, ^(int64_t x, int64_t y, int64_t step) {
            if (!inside(t, x, y)) return;
            Brush *with = br;
            if (total) {
                int64_t k = step % total;
                size_t i = 0;
                while (i + 1 < dashes && k >= (int64_t)s->dashes[i]) k -= (int64_t)s->dashes[i++];
                if (i & 1) with = (Brush *)s->gaps;
            }
            uint32_t v, *at = pixel_at(t, x, y);
            if (with && brush_pixel(with, x, y, &v)) *at = with != br || code == 13 ? v : rop2(code, v, *at);
        });
        return;
    }
    Points wide = widened(p, a->count, a->x, a->y, s), lines = flattened(wide.at, wide.n, 0, 0);
    fill_rows(t, lines.at, lines.n, 1, br, code);
    free(wide.at);
    free(lines.at);
}

// Fonts: Core Text's, with the widths of characters rounded to whole pixels as GDI's are, kept as they are asked.
typedef struct {
    CTFontRef font;
    int64_t ascent, descent, leading, height, average, widest, weight;
    uint64_t italic, underline, strike, pitch;
    int16_t *widths[256]; // by a character's high byte, each once one of its characters was asked for; -1 for what wasn't
} Font;
static int16_t *width_place(Font *ft, UniChar c) {
    int16_t **some = &ft->widths[c >> 8];
    if (!*some && (*some = malloc(256 * sizeof **some))) memset(*some, 0xFF, 256 * sizeof **some);
    return *some ? *some + (c & 0xFF) : NULL;
}
// The pairs of G_KERNING, of the font that was asked for last: a program asks once for each, and Steam has 40 fonts of 270 KB.
static struct { Font *of; uint64_t *pairs, count; } kerning;

// Faces of Windows that the Mac lacks, and what stands in for them: Selawik, Carlito, Caladea and Inconsolata, which Mast
// brings, have the widths of the ones that they are for.
static const char *substitutes[][2] = {
#ifdef __ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__
    { "Tahoma", "Arial" }, { "Microsoft Sans Serif", "Helvetica" },     // the Mac has it, iOS not
#endif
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
// face's UTF-16 and length; and by how much its characters are to be wider than their height makes them, a double, or 0.
typedef struct { int64_t height, width, weight; uint64_t italic, underline, strike, pitch, face, face_count; double wider; } FontAsk;

static CTFontRef stretched(CTFontRef base, CGFloat size, CGFloat wide, CGFloat slant) {
    CGAffineTransform m = { wide, 0, slant, 1, 0, 0 };
    CTFontRef made = CTFontCreateCopyWithAttributes(base, size, &m, NULL);
    if (!made) return base;
    CFRelease(base);
    return made;
}
static CTFontRef make_font(CFStringRef face, CGFloat size, int64_t weight, uint64_t italic) {
    int slanted_already = 0;
    CTFontDescriptorRef brought = added_face(face, weight, italic != 0, 0, &slanted_already);
    if (brought) {
        CTFontRef own = CTFontCreateWithFontDescriptor(brought, size, NULL);
        CFRelease(brought);
        if (own) return italic && !slanted_already ? stretched(own, size, 1, 0.2) : own;
    }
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

// The name to ask Core Text for, for one that a program gives, which it takes; or without `any`, NULL if there is no such face.
static CFStringRef real_face(CFStringRef face, uint64_t pitch, int any) {
    mast_fonts();
    int unused;
    CTFontDescriptorRef brought = added_face(face, 400, 0, !any, &unused);
    if (brought) { CFRelease(brought); return face; }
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
        if (!any || !family || !CFStringHasPrefix(family, first)) {
            CFRelease(face);
            face = any ? CFStringCreateWithCString(NULL, (pitch & 3) == 1 ? "Menlo" : "Helvetica", kCFStringEncodingUTF8) : NULL;
        }
        CFRelease(first);
    }
    if (family) CFRelease(family);
    if (probe) CFRelease(probe);
    return face;
}
static uint64_t font_new(FontAsk *ask) {
    CFStringRef face = real_face(ask->face_count ? CFStringCreateWithCharacters(NULL, (const UniChar *)ask->face, (CFIndex)ask->face_count)
        : CFStringCreateWithCString(NULL, (ask->pitch & 3) == 1 ? "Courier New" : "Helvetica", kCFStringEncodingUTF8), ask->pitch, 1);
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
    // A width asked for is the average character's, to which all are stretched.
    CGFloat wider = ask->wider > 0 ? ask->wider : 1;
    if (ask->width) {
        UniChar one = 'x';
        CGGlyph glyph;
        CGSize step;
        CTFontGetGlyphsForCharacters(f, &one, &glyph, 1);
        CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &glyph, &step, 1);
        if (step.width > 0) wider = llabs(ask->width) / step.width;
    }
    if (fabs(wider - 1) > 0.02) f = stretched(f, size, wider * CTFontGetMatrix(f).a, CTFontGetMatrix(f).c);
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
    // The average width is that of the lowercase letters and space, weighted as Windows did for its fonts.
    UniChar x = 'x';
    CGGlyph g;
    CGSize adv;
    CTFontGetGlyphsForCharacters(f, &x, &g, 1);
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &adv, 1);
    ft->average = (int64_t)lround(adv.width);
    if (ask->width) ft->average = llabs(ask->width);
    UniChar m = 'W';
    CTFontGetGlyphsForCharacters(f, &m, &g, 1);
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &adv, 1);
    ft->widest = (int64_t)lround(adv.width);
    return (uint64_t)ft;
}

// The names of the families that there are, each with a zero, into room for `room` units at `to`; how many units that takes.
static CFComparisonResult name_order(const void *a, const void *b, void *unused) { (void)unused; return CFStringCompare(a, b, kCFCompareCaseInsensitive | kCFCompareLocalized); }
static uint64_t families(UniChar *to, uint64_t room) {
    mast_fonts();
    CFMutableArrayRef all = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    CFArrayRef own = CTFontManagerCopyAvailableFontFamilyNames();
    for (CFIndex i = 0; own && i < CFArrayGetCount(own); i++) {
        CFStringRef n = CFArrayGetValueAtIndex(own, i);
        // Names that begin with a dot are the Mac's own business.
        if (CFStringGetLength(n) && CFStringGetLength(n) < 32 && CFStringGetCharacterAtIndex(n, 0) != '.') CFArrayAppendValue(all, n);
    }
    if (own) CFRelease(own);
    for (size_t i = 0; i < sizeof substitutes / sizeof *substitutes; i++) {
        CFStringRef n = CFStringCreateWithCString(NULL, substitutes[i][0], kCFStringEncodingUTF8);
        CFArrayAppendValue(all, n);
        CFRelease(n);
    }
    pthread_mutex_lock(&added_lock);
    for (Added *a = added_fonts; a; a = a->next) for (size_t i = 0; !(a->flags & 0x20) && a->key && i < a->count; i++) if (CFStringGetLength(a->faces[i].family) < 32) CFArrayAppendValue(all, a->faces[i].family);
    pthread_mutex_unlock(&added_lock);
    CFIndex n = CFArrayGetCount(all);
    CFArraySortValues(all, CFRangeMake(0, n), name_order, NULL);
    uint64_t size = 0;
    CFStringRef last = NULL;
    for (CFIndex i = 0; i < n; i++) {
        CFStringRef s = CFArrayGetValueAtIndex(all, i);
        if (last && CFStringCompare(last, s, kCFCompareCaseInsensitive) == kCFCompareEqualTo) continue;
        last = s;
        CFIndex k = CFStringGetLength(s);
        if (size + (uint64_t)k + 1 <= room) { CFStringGetCharacters(s, CFRangeMake(0, k), to + size); to[size + (uint64_t)k] = 0; }
        size += (uint64_t)k + 1;
    }
    CFRelease(all);
    return size;
}
// A record of G_FACES: the face's weight and whether it is italic; its height, ascent, descent, internal leading, average and
// widest width at the size of 13 pixels; its pitch, whether it is a font of symbols; the em, the line's height and the average
// width in the font's own units; the six words of a FONTSIGNATURE; and its whole name and its style's.
typedef struct { int64_t weight, italic, height, ascent, descent, leading, average, widest, pitch, symbol, em, cell, wide; uint32_t signature[6]; UniChar full[64], style[32]; } FaceAsk;
static void put_name(CFStringRef s, UniChar *to, CFIndex room) {
    CFIndex n = s ? CFStringGetLength(s) : 0;
    if (n >= room) n = room - 1;
    if (n) CFStringGetCharacters(s, CFRangeMake(0, n), to);
    to[n] = 0;
    if (s) CFRelease(s);
}
static uint64_t faces(const UniChar *name, uint64_t count, FaceAsk *to, uint64_t room) {
    CFStringRef asked = CFStringCreateWithCharacters(NULL, name, (CFIndex)count), face = real_face((CFStringRef)CFRetain(asked), 0, 0);
    uint64_t n = 0;
    for (int k = 0; face && k < 4 && n < room; k++) {
        int64_t weight = k & 1 ? 700 : 400;
        int italic = k >> 1, slanted = 0;
        CTFontRef f = NULL;
        CTFontDescriptorRef brought = added_face(face, weight, italic, 1, &slanted);
        if (brought) { if (slanted == italic) f = CTFontCreateWithFontDescriptor(brought, 13, NULL); CFRelease(brought); }
        else f = make_font(face, 13, weight, (uint64_t)italic);
        if (!f) continue;
        CTFontSymbolicTraits t = CTFontGetSymbolicTraits(f);
        int bold = (t & kCTFontBoldTrait) != 0, is_italic = (t & kCTFontItalicTrait) != 0;
        // A family that has nothing regular is known by what it has.
        if (bold == (k & 1) && is_italic == italic) {
            FaceAsk *o = &to[n++];
            memset(o, 0, sizeof *o);
            CGFloat up, down;
            line_of(f, &up, &down);
            CGGlyph g[2];
            CGSize adv[2];
            CTFontGetGlyphsForCharacters(f, (const UniChar[]){ 'x', 'W' }, g, 2);
            CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, g, adv, 2);
            o->weight = weight; o->italic = italic;
            o->ascent = (int64_t)ceil(up); o->descent = (int64_t)ceil(down); o->height = o->ascent + o->descent;
            o->leading = o->height > 13 ? o->height - 13 : 0;
            o->average = lround(adv[0].width); o->widest = lround(adv[1].width);
            o->pitch = t & kCTFontMonoSpaceTrait ? 1 : 2;
            o->em = CTFontGetUnitsPerEm(f);
            o->cell = llround((up + down) * o->em / 13);
            o->wide = llround(adv[0].width * o->em / 13);
            CFDataRef d = CTFontCopyTable(f, kCTFontTableOS2, kCTFontTableOptionNoOptions);
            const UInt8 *p = d ? CFDataGetBytePtr(d) : NULL;
            CFIndex size = d ? CFDataGetLength(d) : 0;
            if (size >= 58) for (int i = 0; i < 4; i++) o->signature[i] = big16(p + 42 + 4 * i) << 16 | big16(p + 44 + 4 * i);
            if (size >= 86) for (int i = 0; i < 2; i++) o->signature[4 + i] = big16(p + 78 + 4 * i) << 16 | big16(p + 80 + 4 * i);
            if (size >= 6) o->weight = big16(p + 4);
            if (d) CFRelease(d);
            // The bit of the charset for symbols.
            o->symbol = o->signature[4] >> 31;
            put_name(windows_name(f, 4), o->full, 64);
            put_name(windows_name(f, 2), o->style, 32);
        }
        CFRelease(f);
    }
    // One with other weights only.
    if (face && !n && room) {
        CTFontRef f = make_font(face, 13, 400, 0);
        if (f) {
            FaceAsk *o = to;
            memset(o, 0, sizeof *o);
            CGFloat up, down;
            line_of(f, &up, &down);
            o->weight = 400; o->ascent = (int64_t)ceil(up); o->descent = (int64_t)ceil(down); o->height = o->ascent + o->descent; o->leading = o->height > 13 ? o->height - 13 : 0;
            o->average = 6; o->widest = 13; o->pitch = 2; o->em = CTFontGetUnitsPerEm(f); o->cell = o->em; o->wide = o->em / 2;
            put_name(windows_name(f, 4), o->full, 64);
            put_name(windows_name(f, 2), o->style, 32);
            CFRelease(f);
            n = 1;
        }
    }
    if (face) CFRelease(face);
    CFRelease(asked);
    return n;
}
// What OUTLINETEXTMETRIC has more than TEXTMETRIC, in the order that its fields have, in pixels: PANOSE's ten bytes as one number
// each at 0; the selection and the embedding's kind; the caret's rise and run and the italic angle in tenths of a degree; the em
// in the font's units; the typographic ascent, descent and gap; the heights of capitals and of x; the box of all glyphs, left,
// top, right and bottom; the Mac's ascent, descent and gap; the smallest size; the sizes and offsets of small characters below
// and above, x and y; the lines through and under, size and place. The names after it: family, face, style and whole, 128 units
// each.
static void font_outline(Font *ft, int64_t *o, UniChar *names) {
    CTFontRef f = ft->font;
    double em = CTFontGetUnitsPerEm(f), k = CTFontGetSize(f) / em;
    CFDataRef tables[4] = { CTFontCopyTable(f, kCTFontTableOS2, 0), CTFontCopyTable(f, kCTFontTableHhea, 0), CTFontCopyTable(f, kCTFontTableHead, 0), CTFontCopyTable(f, kCTFontTablePost, 0) };
    static const UInt8 none[96];
    static const CFIndex sizes[4] = { 78, 36, 54, 32 };
    const UInt8 *t[4];
    for (int i = 0; i < 4; i++) t[i] = tables[i] && CFDataGetLength(tables[i]) >= sizes[i] ? CFDataGetBytePtr(tables[i]) : none;
    const UInt8 *os2 = t[0], *hhea = t[1], *head = t[2], *post = t[3];
    #define PX(P) llround(big16s(P) * k)
    memset(o, 0, 45 * sizeof *o);
    for (int i = 0; i < 10; i++) o[i] = os2[32 + i];
    o[10] = os2 == none ? 0x40 : big16(os2 + 62);
    o[11] = big16(os2 + 8);
    o[12] = hhea == none ? 1 : big16s(hhea + 18); o[13] = big16s(hhea + 20);
    o[14] = llround((int32_t)(big16(post + 4) << 16 | big16(post + 6)) * 10.0 / 65536);
    o[15] = (int64_t)em;
    o[16] = os2 == none ? ft->ascent : PX(os2 + 68); o[17] = os2 == none ? -ft->descent : PX(os2 + 70); o[18] = PX(os2 + 72);
    o[19] = llround(CTFontGetCapHeight(f)); o[20] = llround(CTFontGetXHeight(f));
    o[21] = PX(head + 36); o[22] = PX(head + 42); o[23] = PX(head + 40); o[24] = PX(head + 38);
    o[25] = PX(hhea + 4); o[26] = PX(hhea + 6); o[27] = PX(hhea + 8);
    o[28] = big16(head + 46);
    for (int i = 0; i < 8; i++) o[29 + i] = PX(os2 + 10 + 2 * i);
    o[37] = PX(os2 + 26); o[38] = PX(os2 + 28);
    o[39] = PX(post + 10); o[40] = PX(post + 8);
    if (!o[37]) o[37] = 1;
    if (!o[39]) o[39] = 1;
    #undef PX
    for (int i = 0; i < 4; i++) if (tables[i]) CFRelease(tables[i]);
    static const unsigned ids[4] = { 1, 4, 2, 3 };
    for (int i = 0; i < 4; i++) put_name(windows_name(f, ids[i]), names + 128 * i, 128);
}

// The font's `kern` table, by characters: of each pair the first, the second above bit 16, and above bit 32 what their
// step changes by in 65536ths of a pixel. Only subtables of format 0, pairs along the line, as GDI has them; the table is
// OpenType's (version 0) or Apple's (version 1.0).
static uint64_t kerning_of(Font *ft, uint64_t **out) {
    if (kerning.of != ft) {
        free(kerning.pairs);
        kerning.of = ft; kerning.pairs = NULL; kerning.count = 0;
        CFDataRef d = CTFontCopyTable(ft->font, kCTFontTableKern, kCTFontTableOptionNoOptions);
        size_t n = d ? (size_t)CFDataGetLength(d) : 0;
        const uint8_t *p = d ? CFDataGetBytePtr(d) : NULL;
        #define U16(at) ((uint32_t)p[at] << 8 | p[(at) + 1])
        int apple = n >= 8 && U16(0) == 1;
        size_t at = apple ? 8 : 4, head = apple ? 8 : 6;
        uint32_t tables = n < 8 ? 0 : apple ? U16(4) << 16 | U16(6) : U16(2);
        uint16_t *characters = NULL;
        double k = CTFontGetSize(ft->font) * CTFontGetMatrix(ft->font).a / CTFontGetUnitsPerEm(ft->font);
        for (uint32_t i = 0; i < tables && at + head + 8 <= n; i++) {
            size_t length = apple ? (size_t)U16(at) << 16 | U16(at + 2) : U16(at + 2);
            uint32_t cover = U16(at + 4);
            // Format 0 of what is horizontal, and neither minimums nor across the line.
            int plain = apple ? !(cover & 0xE0FF) : (cover & 0xFF07) == 1;
            uint32_t pairs = U16(at + head);
            if (plain && !characters) {
                characters = calloc(65536, sizeof *characters);
                // The lowest character of each glyph.
                for (uint32_t c = 0xFFFF; characters && c >= 0x20; c--) {
                    UniChar u = (UniChar)c;
                    CGGlyph g = 0;
                    if ((c < 0xD800 || c > 0xDFFF) && CTFontGetGlyphsForCharacters(ft->font, &u, &g, 1) && g) characters[g] = u;
                }
            }
            if (plain && characters) {
                uint64_t *more = realloc(kerning.pairs, (kerning.count + pairs + 1) * sizeof *more);
                if (more) kerning.pairs = more;
                for (uint32_t j = 0; more && j < pairs && at + head + 8 + 6 * (size_t)j + 6 <= n; j++) {
                    size_t q = at + head + 8 + 6 * (size_t)j;
                    uint16_t a = characters[U16(q)], b = characters[U16(q + 2)];
                    if (a && b) more[kerning.count++] = (uint64_t)a | (uint64_t)b << 16 | (uint64_t)(uint32_t)(int32_t)lround((int16_t)U16(q + 4) * k * 65536) << 32;
                }
            }
            if (length < head) break;
            at += length;
        }
        #undef U16
        free(characters);
        if (d) CFRelease(d);
    }
    *out = kerning.pairs;
    return kerning.count;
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
    int16_t *known = n == 1 ? width_place(ft, c[0]) : NULL;
    if (known && *known >= 0) return *known;
    CGGlyph g[2];
    CTFontRef f = glyph_of(ft, c, n, g);
    CGSize adv;
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, g, &adv, 1);
    CFRelease(f);
    int64_t w = (int64_t)lround(adv.width);
    if (c[0] == '\t' || c[0] < 32) w = 0;
    if (known) *known = (int16_t)w;
    return w;
}
// Numbers from the top down, as glyphs of their own, for characters that a font lacks and that another of the Mac's has. A program
// that asks for glyphs without asking which are lacking draws them all, and the Mac's font may have fewer than the one of
// Windows' that it stands for: Selawik for Segoe UI has no Cyrillic. They are the same for every font, and never go.
static os_unfair_lock lent_lock = OS_UNFAIR_LOCK_INIT;
static UniChar lent[16384];
static uint16_t lent_number[65536];
static unsigned lent_count;
static CGGlyph lend(Font *ft, UniChar c) {
    CGGlyph g[2];
    if (c < 32 || (c >= 0xD800 && c < 0xE000) || c >= 0xFFFE) return 0;
    CTFontRef f = glyph_of(ft, &c, 1, g);
    CFStringRef name = CTFontCopyPostScriptName(f);
    int none = !g[0] || CFEqual(f, ft->font) || (name && CFStringFind(name, CFSTR("LastResort"), 0).length);
    if (name) CFRelease(name);
    CFRelease(f);
    if (none) return 0;
    os_unfair_lock_lock(&lent_lock);
    if (!lent_number[c] && lent_count < sizeof lent / sizeof *lent) { lent[lent_count] = c; lent_number[c] = (uint16_t)(0xFFFE - lent_count++); }
    CGGlyph number = lent_number[c];
    os_unfair_lock_unlock(&lent_lock);
    return number >= CTFontGetGlyphCount(ft->font) ? number : 0;
}
// The character of such a number, or 0.
static UniChar lent_of(Font *ft, CGGlyph g) {
    if (g < CTFontGetGlyphCount(ft->font) || g > 0xFFFE) return 0;
    os_unfair_lock_lock(&lent_lock);
    UniChar c = 0xFFFEu - g < lent_count ? lent[0xFFFE - g] : 0;
    os_unfair_lock_unlock(&lent_lock);
    return c;
}
// A text's units are characters, or the font's own glyphs where the lowest bit of the font's address says so.
static Font *font_of(uint64_t f) { return (Font *)(f & ~1ull); }
static int has_glyphs(uint64_t f) { return (int)(f & 1); }
// The width of text, and into `positions` if it isn't 0 where each unit ends.
static int64_t extent(uint64_t font, const UniChar *text, uint64_t count, int64_t *positions) {
    Font *ft = font_of(font);
    int64_t x = 0;
    if (has_glyphs(font)) {
        CGSize steps[64];
        for (uint64_t i = 0; i < count; i++) {
            if (i % 64 == 0) CTFontGetAdvancesForGlyphs(ft->font, kCTFontOrientationHorizontal, text + i, steps, (CFIndex)(count - i < 64 ? count - i : 64));
            UniChar c = lent_of(ft, text[i]);
            x += c ? width_of(ft, &c, 1) : (int64_t)lround(steps[i % 64].width);
            if (positions) positions[i] = x;
        }
        return x;
    }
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
    // Six numbers of 64 bits that take the text's own coordinates to the device's, or 0: x along the line and y down from the
    // cell's top left, as the matrix of Mapped. The place above and the flags aren't looked at then.
    uint64_t matrix;
} Text;

// Where each unit of the text ends, in memory of malloc's, and the whole width.
static int64_t *ends_of(Text *tx, int64_t *total) {
    int64_t *ends = malloc(sizeof(int64_t) * (tx->count + 1));
    *total = extent(tx->font, (const UniChar *)tx->text, tx->count, ends);
    if (tx->advances) {
        int32_t *dx = (int32_t *)tx->advances;
        int64_t x = 0;
        for (uint64_t i = 0; i < tx->count; i++) { x += dx[i]; ends[i] = x; }
        *total = x;
    }
    return ends;
}
// What draws a text's unit `i`: the font, or NULL where there is nothing to draw, its glyph, and how many units it takes.
static CTFontRef drawn(Text *tx, uint64_t i, int *n, CGGlyph *g) {
    Font *ft = font_of(tx->font);
    const UniChar *s = (const UniChar *)tx->text + i;
    *n = 1;
    UniChar other = 0;
    if (has_glyphs(tx->font)) {
        g[0] = s[0];
        if (s[0] < CTFontGetGlyphCount(ft->font)) return (CTFontRef)CFRetain(ft->font);
        if (!(other = lent_of(ft, s[0]))) return NULL;
        s = &other;
    } else if (s[0] >= 0xD800 && s[0] < 0xDC00 && i + 1 < tx->count) *n = 2;
    if (s[0] < 32 || s[0] == 0x7F) return NULL;
    CTFontRef f = glyph_of(ft, s, *n, g);
    if (g[0]) return f;
    CFRelease(f);
    return NULL;
}
static CGAffineTransform text_matrix(Text *tx) {
    if (!tx->matrix) return CGAffineTransformMakeTranslation(tx->x, tx->y);
    double *m = (double *)tx->matrix;
    return CGAffineTransformMake(m[0], m[1], m[2], m[3], m[4], m[5]);
}
static void add_box(CGMutablePathRef path, const CGAffineTransform *m, CGFloat l, CGFloat t, CGFloat w, CGFloat h) { CGPathAddRect(path, m, CGRectMake(l, t, w, h)); }
// The outlines of text as a path. The middle of a pixel is a whole number there, and its edge in a font's outline.
static Points text_path(Text *tx) {
    Points out = { 0 };
    Font *ft = font_of(tx->font);
    if (!ft) return out;
    int64_t total, *ends = ends_of(tx, &total);
    CGAffineTransform m = CGAffineTransformConcat(text_matrix(tx), CGAffineTransformMakeTranslation(-0.5, -0.5));
    CGMutablePathRef all = CGPathCreateMutable();
    if (tx->opaque) add_box(all, &m, 0, 0, total, ft->height);
    for (uint64_t i = 0; i < tx->count; i++) {
        int n;
        CGGlyph g[2];
        CTFontRef f = drawn(tx, i, &n, g);
        if (f) {
            CGAffineTransform up = CGAffineTransformConcat(CGAffineTransformMake(1, 0, 0, -1, i ? ends[i - 1] : 0, ft->ascent), m);
            CGPathRef one = CTFontCreatePathForGlyph(f, g[0], &up);
            if (one) { CGPathAddPath(all, NULL, one); CGPathRelease(one); }
            CFRelease(f);
        }
        i += n - 1;
    }
    if (ft->underline) add_box(all, &m, 0, ft->ascent + 1, total, 1);
    if (ft->strike) add_box(all, &m, 0, ft->ascent - ft->ascent / 3, total, 1);
    CGPathApply(all, &out, add_points);
    CGPathRelease(all);
    free(ends);
    return out;
}
static void draw_turned(Target *t, Text *tx) {
    Font *ft = font_of(tx->font);
    int64_t total, *ends = ends_of(tx, &total);
    CGAffineTransform m = text_matrix(tx);
    if (tx->opaque) {
        CGMutablePathRef box = CGPathCreateMutable();
        CGAffineTransform middle = CGAffineTransformConcat(m, CGAffineTransformMakeTranslation(-0.5, -0.5));
        add_box(box, &middle, 0, 0, total, ft->height);
        Points p = { 0 };
        CGPathApply(box, &p, add_points);
        CGPathRelease(box);
        Brush b = { 0, tx->background };
        fill_rows(t, p.at, p.n, 1, &b, 13);
        free(p.at);
    }
    CGContextRef c = context(t);
    if (c) {
        CGContextSetShouldSmoothFonts(c, false);
        CGContextConcatCTM(c, m);
        CGContextSetTextMatrix(c, CGAffineTransformMakeScale(1, -1));
        set_color(c, tx->color);
        for (uint64_t i = 0; i < tx->count; i++) {
            int n;
            CGGlyph g[2];
            CTFontRef f = drawn(tx, i, &n, g);
            if (f) {
                CGPoint p = CGPointMake(i ? ends[i - 1] : 0, -ft->ascent);
                CTFontDrawGlyphs(f, g, &p, 1, c);
                CFRelease(f);
            }
            i += n - 1;
        }
        if (ft->underline) CGContextFillRect(c, CGRectMake(0, ft->ascent + 1, total, 1));
        if (ft->strike) CGContextFillRect(c, CGRectMake(0, ft->ascent - ft->ascent / 3, total, 1));
        CGContextRelease(c);
    }
    free(ends);
}

static void draw_text(Target *tg, Text *tx) {
    Font *ft = font_of(tx->font);
    if (!ft) return;
    if (tx->matrix) { draw_turned(tg, tx); return; }
    int64_t total, *ends = ends_of(tx, &total);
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
        set_color(c, tx->color);
        int64_t baseline = tx->y + ft->ascent;
        int64_t x = tx->x;
        for (uint64_t i = 0; i < tx->count; i++) {
            int n;
            CGGlyph g[2];
            CTFontRef f = drawn(tx, i, &n, g);
            if (f) {
                // Glyphs' positions are in text space, which the text matrix flips back upright: y goes up there.
                CGPoint p = CGPointMake(x, -baseline);
                CTFontDrawGlyphs(f, g, &p, 1, c);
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

// Whether the masks are those of 5-6-5, or of 8-8-8 with blue first.
static int usual(const Layout *l) {
    if (l->depth == 16) return l->red == 0xF800 && l->green == 0x7E0 && l->blue == 0x1F;
    return l->red == 0xFF0000 && l->green == 0xFF00 && l->blue == 0xFF;
}
// A pixel of 16 or 32 bits whose parts are where the masks say, and the other way round. Masks come from files too, so they may
// be anything: empty, wider than 8 bits, or with bits that the pixel hasn't got.
static uint32_t by_masks(const Layout *l, uint32_t v, uint32_t bits) {
    uint32_t out = 0, masks[3] = { (uint32_t)l->blue & bits, (uint32_t)l->green & bits, (uint32_t)l->red & bits };
    for (int c = 0; c < 3; c++) {
        if (!masks[c]) continue;
        uint64_t most = masks[c] >> __builtin_ctz(masks[c]), part = (v & masks[c]) >> __builtin_ctz(masks[c]);
        out |= (uint32_t)((part * 255 + most / 2) / most) << (8 * c);
    }
    return out;
}
static uint32_t to_masks(const Layout *l, uint32_t p, uint32_t bits) {
    uint32_t out = 0, masks[3] = { (uint32_t)l->blue & bits, (uint32_t)l->green & bits, (uint32_t)l->red & bits };
    for (int c = 0; c < 3; c++) {
        if (!masks[c]) continue;
        uint64_t most = masks[c] >> __builtin_ctz(masks[c]), part = (p >> (8 * c)) & 0xFF;
        out |= ((uint32_t)((part * most + 127) / 255) << __builtin_ctz(masks[c])) & masks[c];
    }
    return out;
}
static uint32_t read_pixel(Layout *l, int64_t x, int64_t y) {
    uint8_t *row = (uint8_t *)l->bits + y * l->stride;
    uint32_t *table = (uint32_t *)l->table;
    switch (l->depth) {
    case 1: { uint32_t i = (row[x >> 3] >> (7 - (x & 7))) & 1; return i < l->colors ? table[i] & 0xFFFFFF : (i ? 0xFFFFFF : 0); }
    case 4: { uint32_t i = (row[x >> 1] >> ((x & 1) ? 0 : 4)) & 15; return i < l->colors ? table[i] & 0xFFFFFF : 0; }
    case 8: { uint32_t i = row[x]; return i < l->colors ? table[i] & 0xFFFFFF : 0; }
    case 16: {
        uint32_t v = ((uint16_t *)row)[x];
        if (l->red) return by_masks(l, v, 0xFFFF);
        uint32_t r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
        return ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (b << 3 | b >> 2);
    }
    case 24: return row[3 * x] | (row[3 * x + 1] << 8) | (row[3 * x + 2] << 16);
    default: {
        uint32_t v = ((uint32_t *)row)[x];
        // The byte that no mask has stays what it is.
        if (l->red && !usual(l)) return by_masks(l, v, 0xFFFFFFFF) | (v & 0xFF000000 & ~(uint32_t)(l->red | l->green | l->blue));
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
        if (l->red) ((uint16_t *)row)[x] = (uint16_t)to_masks(l, p, 0xFFFF);
        else ((uint16_t *)row)[x] = (uint16_t)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
        break;
    }
    case 24: row[3 * x] = p & 0xFF; row[3 * x + 1] = (p >> 8) & 0xFF; row[3 * x + 2] = (p >> 16) & 0xFF; break;
    default: ((uint32_t *)row)[x] = l->red && !usual(l) ? to_masks(l, p, 0xFFFFFFFF) | (p & 0xFF000000 & ~(uint32_t)(l->red | l->green | l->blue)) : p; break;
    }
}
static void convert(Layout *from, Layout *to) {
    int64_t w = from->width < to->width ? from->width : to->width, h = from->height < to->height ? from->height : to->height;
    if (from->depth == 32 && to->depth == 32 && !from->red && !to->red) {
        for (int64_t y = 0; y < h; y++) memcpy((uint8_t *)to->bits + y * to->stride, (uint8_t *)from->bits + y * from->stride, (size_t)w * 4);
        return;
    }
    if (w <= 0 || h <= 0) return;
    // A row is pixels of 32 bits in between, unless it is that already on one side.
    static uint32_t nothing;
    uint32_t in = from->depth, out = to->depth;
    if (in == 16 && from->red) in = usual(from) ? 17 : 0;
    if (in == 32 && from->red && !usual(from)) in = 0;
    if (in < 8) in = 0;
    if (out == 16 && to->red) out = usual(to) ? 17 : 0;
    if (out == 32 && to->red && !usual(to)) out = 0;
    if (out < 8 || (out == 8 && to->colors > 256)) out = 0;
    size_t n = (size_t)w, table = from->colors < 256 ? from->colors : 256;
    uint32_t *between = in == 32 || out == 32 ? NULL : malloc(n * 4), *known = out == 8 ? calloc(2 * 1024, 4) : NULL;
    if ((in != 32 && out != 32 && !between) || (out == 8 && !known)) { free(between); free(known); return; }
    for (int64_t y = 0; y < h; y++) {
        const uint8_t *a = (uint8_t *)from->bits + y * from->stride;
        uint8_t *b = (uint8_t *)to->bits + y * to->stride;
        uint32_t *row = in == 32 ? (uint32_t *)a : out == 32 ? (uint32_t *)b : between;
        if (!in) for (int64_t x = 0; x < w; x++) row[x] = read_pixel(from, x, y);
        else if (in != 32) mast_row_read((uint8_t *)row, n * 4, a, n * (in == 8 ? 1 : in == 24 ? 3 : 2), in, from->colors ? (uint32_t *)from->table : &nothing, table);
        if (!out) for (int64_t x = 0; x < w; x++) write_pixel(to, x, y, row[x]);
        else if (out == 8) mast_row_match(b, n, row, n, to->colors ? (uint32_t *)to->table : &nothing, to->colors, known, 2 * 1024);
        else if (out != 32) mast_row_write(b, n * (out == 24 ? 3 : 2), (uint8_t *)row, n * 4, out);
        else if (in == 32) memcpy(b, a, n * 4);
    }
    free(between);
    free(known);
}
static uint32_t *row_of(Layout *l, int64_t y) { return (uint32_t *)(l->bits + (uint64_t)(y * l->stride)); }
// 32-bit pixels into a layout, but only those that aren't what is there already. So what wasn't drawn keeps its bits: an index
// of a table that has the same color twice, or a bit that no color uses.
static void convert_changed(Layout *from, Layout *to) {
    int64_t w = from->width < to->width ? from->width : to->width, h = from->height < to->height ? from->height : to->height;
    if (w <= 0 || h <= 0) return;
    uint32_t *was = malloc((size_t)w * 4), seen = to->depth == 32 ? 0xFFFFFFFF : 0xFFFFFF;
    uint32_t bits = (uint32_t)to->depth, colors = bits == 8 && to->colors <= 256 ? (uint32_t)to->colors : 0;
    // The nearest colors of a table are worth keeping from row to row.
    uint32_t *known = colors ? calloc(2 * 1024, 4) : NULL;
    uint8_t *index = colors ? malloc((size_t)w) : NULL;
    if (!was || (colors && (!known || !index))) { free(was); free(known); free(index); return; }
    for (int64_t y = 0; y < h; y++) {
        Layout there = *to, here = { (uint64_t)was, w, 1, w * 4, 32 };
        there.bits = (uint64_t)row_of(to, y);
        there.height = 1;
        convert(&there, &here);
        uint32_t *now = row_of(from, y);
        int64_t first = 0, end = w;
        while (first < end && !((was[first] ^ now[first]) & seen)) first++;
        while (end > first && !((was[end - 1] ^ now[end - 1]) & seen)) end--;
        if (first == end) continue;
        if (colors) {
            size_t n = (size_t)(end - first);
            mast_row_match(index, n, now + first, n, (uint32_t *)to->table, colors, known, 2 * 1024);
            for (int64_t x = first; x < end; x++) if ((was[x] ^ now[x]) & seen) ((uint8_t *)there.bits)[x] = index[x - first];
            continue;
        }
        for (int64_t x = first; x < end;) {
            if (!((was[x] ^ now[x]) & seen)) { x++; continue; }
            int64_t n = 1;
            while (x + n < end && ((was[x + n] ^ now[x + n]) & seen)) n++;
            // Under 8 bits a run may begin inside a byte. Few pixels aren't worth what a row's conversion sets up.
            if (bits < 8 || n < 16) for (int64_t i = x; i < x + n; i++) write_pixel(&there, i, 0, now[i]);
            else {
                Layout run = there, drawn = { (uint64_t)(now + x), n, 1, n * 4, 32 };
                run.bits += (uint64_t)x * (bits / 8);
                run.width = n;
                convert(&drawn, &run);
            }
            x += n;
        }
    }
    free(was);
    free(known);
    free(index);
}

// The part of a target that a call reads or draws on, device coordinates.
typedef struct { int64_t l, t, r, b; } Box;
static Box box_of(double l, double t, double r, double b) {
    // Far outside of any target there is nothing to tell apart.
    #define NEAR(V) ((V) < -1e8 ? -1e8 : (V) > 1e8 ? 1e8 : (V))
    return (Box){ (int64_t)floor(NEAR(l)), (int64_t)floor(NEAR(t)), (int64_t)ceil(NEAR(r)), (int64_t)ceil(NEAR(b)) };
    #undef NEAR
}
static int both_sides(Target *t, const Box *b, Layout *guest, Layout *own) {
    if (b->l >= b->r || b->t >= b->b) return 0;
    *guest = *(Layout *)t->guest;
    guest->bits += (uint64_t)(b->t * guest->stride + b->l * (int64_t)guest->depth / 8);
    guest->width = b->r - b->l;
    guest->height = b->b - b->t;
    *own = (Layout){ (uint64_t)pixel_at(t, b->l, b->t), guest->width, guest->height, (int64_t)t->stride, 32 };
    return 1;
}
// Gets a part of the program's bits into the target's pixels before a call, cut to what the clip lets through; `give` puts
// back what the call has changed there.
static void bring(Target *t, Box *b) {
    if (!t->guest) return;
    Box c = { INT64_MAX, INT64_MAX, INT64_MIN, INT64_MIN };
    const int64_t *r = (const int64_t *)t->clips;
    for (uint64_t i = 0; i < t->clip_count; i++, r += 4) {
        if (r[0] < c.l) c.l = r[0];
        if (r[1] < c.t) c.t = r[1];
        if (r[2] > c.r) c.r = r[2];
        if (r[3] > c.b) c.b = r[3];
    }
    if (c.l < 0) c.l = 0;
    if (c.t < 0) c.t = 0;
    if (c.r > (int64_t)t->width) c.r = (int64_t)t->width;
    if (c.b > (int64_t)t->height) c.b = (int64_t)t->height;
    if (b->l < c.l) b->l = c.l;
    if (b->t < c.t) b->t = c.t;
    if (b->r > c.r) b->r = c.r;
    if (b->b > c.b) b->b = c.b;
    // A part begins at a whole byte.
    if (((Layout *)t->guest)->depth < 8 && b->l > 0) b->l &= ~7ll;
    Layout guest, own;
    if (both_sides(t, b, &guest, &own)) convert(&guest, &own);
}
static void give(Target *t, const Box *b) {
    Layout guest, own;
    if (t->guest && both_sides(t, b, &guest, &own)) convert_changed(&own, &guest);
}
// The same of a source, which is read wherever its own clip is.
static void bring_source(Target *t, Box at) {
    int64_t all[4] = { 0, 0, (int64_t)t->width, (int64_t)t->height };
    Target s = *t;
    s.clip_count = 1;
    s.clips = (uint64_t)all;
    bring(&s, &at);
}
// Where a blit goes, and what it reads: a side may be negative, and one that goes to the left begins with a pixel more.
static Box side_of(int64_t x, int64_t y, int64_t w, int64_t h) {
    return (Box){ w < 0 ? x + w : x, h < 0 ? y + h : y, w < 0 ? x + 1 : x + w, h < 0 ? y + 1 : y + h };
}
static Box path_box(PathAsk *a) {
    const PathPoint *p = (const PathPoint *)a->points;
    double l = 1e9, t = 1e9, r = -1e9, b = -1e9, more = 1;
    for (uint64_t i = 0; i < a->count; i++) { l = fmin(l, p[i].x); t = fmin(t, p[i].y); r = fmax(r, p[i].x); b = fmax(b, p[i].y); }
    Stroke *s = (Stroke *)a->stroke;
    // Half a pen's width, by its point where two lines meet or by a square end's corner.
    if (s && !s->thin) more += s->width / 2 * fmax(s->miter, 1.5) * (hypot(s->m[0], s->m[1]) + hypot(s->m[2], s->m[3]));
    return box_of(l + a->x - more, t + a->y - more, r + a->x + more + 1, b + a->y + more + 1);
}
static Box text_box(Text *tx) {
    Font *ft = font_of(tx->font);
    if (!ft) return (Box){ 0, 0, 0, 0 };
    int64_t total, *ends = ends_of(tx, &total);
    // The line's own box, with room for a glyph that leaves it a little, such as a picture; then each outline's.
    CGFloat room = ft->height / 4 + 2;
    CGRect all = CGRectMake(fmin(0, total), 0, llabs(total), ft->height);
    for (uint64_t i = 0; i < tx->count; i++) {
        int n;
        CGGlyph g[2];
        CTFontRef f = drawn(tx, i, &n, g);
        if (f) {
            CGRect r = CTFontGetBoundingRectsForGlyphs(f, kCTFontOrientationHorizontal, g, NULL, 1);
            if (!CGRectIsNull(r)) all = CGRectUnion(all, CGRectMake((i ? ends[i - 1] : 0) + r.origin.x, ft->ascent - CGRectGetMaxY(r), r.size.width, r.size.height));
            CFRelease(f);
        }
        i += n - 1;
    }
    free(ends);
    all = CGRectApplyAffineTransform(CGRectInset(all, -room, -room), text_matrix(tx));
    if (!tx->matrix && tx->flags & 2) all = CGRectUnion(all, CGRectMake(fmin(tx->l, tx->r), fmin(tx->t, tx->b), llabs(tx->r - tx->l), llabs(tx->b - tx->t)));
    return box_of(CGRectGetMinX(all), CGRectGetMinY(all), CGRectGetMaxX(all), CGRectGetMaxY(all));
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
#ifdef MAST_IOS
        list[count].path = strdup(path); // see G_FONT_ROOT
#else
        list[count].path = strdup(path + 1);
#endif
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
#ifdef MAST_IOS
        // iOS writes these names without their spaces.
        char close[80], *to = close;
        for (const char *c = wanted.name; *c && to < close + sizeof close - 1; c++) if (*c != ' ') *to++ = *c;
        *to = 0;
        wanted.name = close;
        if (!real) real = bsearch(&wanted, list, kept, sizeof *list, by_name);
#endif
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
// What the registry's list of fonts has: the faces of a file and its name in C:\Windows\Fonts, each with an end, one behind the other. A
// file that has one of Windows' names, too, is there by that; one that stands in for a face of Windows' has that face's name besides.
typedef struct { char *face, *file; } FontFace;
static char *font_names;
static size_t font_names_size;
static int by_file(const void *a, const void *b) { const FontFace *x = a, *y = b; int r = strcasecmp(x->file, y->file); return r ? r : strcmp(x->face, y->face); }
static void find_font_names(void *unused) {
    (void)unused;
    know_font_paths();
    CTFontCollectionRef every = CTFontCollectionCreateFromAvailableFonts(NULL);
    CFArrayRef list = every ? CTFontCollectionCreateMatchingFontDescriptors(every) : NULL;
    CFIndex n = list ? CFArrayGetCount(list) : 0, count = 0;
    FontFace *faces = calloc((size_t)n + 1, sizeof *faces);
    for (CFIndex i = 0; faces && i < n; i++) {
        CTFontDescriptorRef d = CFArrayGetValueAtIndex(list, i);
        CFStringRef face = CTFontDescriptorCopyAttribute(d, kCTFontDisplayNameAttribute);
        CFURLRef url = CTFontDescriptorCopyAttribute(d, kCTFontURLAttribute);
        char name[256], path[4096];
        if (face && url && CFStringGetCString(face, name, sizeof name, kCFStringEncodingUTF8) && CFURLGetFileSystemRepresentation(url, true, (UInt8 *)path, sizeof path)) {
            FontPath wanted = { strrchr(path, '/') ? strrchr(path, '/') + 1 : path, NULL };
            FontPath *file = font_path_count && *name && *name != '.' ? bsearch(&wanted, font_paths, font_path_count, sizeof *font_paths, by_name) : NULL;
            if (file && (faces[count].face = strdup(name))) faces[count++].file = file->name;
        }
        if (face) CFRelease(face);
        if (url) CFRelease(url);
    }
    if (list) CFRelease(list);
    if (every) CFRelease(every);
    if (count) qsort(faces, (size_t)count, sizeof *faces, by_file);
    char *to = NULL;
    size_t size = 0;
    FILE *out = open_memstream(&to, &size);
    for (CFIndex i = 0; out && i < count;) {
        const char *file = faces[i].file, *dot = strrchr(file, '.'), *known = NULL;
        const char *kind = !dot ? NULL : !strcasecmp(dot, ".ttf") || !strcasecmp(dot, ".ttc") ? "TrueType" : !strcasecmp(dot, ".otf") || !strcasecmp(dot, ".otc") ? "OpenType" : NULL;
        for (size_t k = 0; k < sizeof windows_names / sizeof *windows_names; k++) if (!strcasecmp(windows_names[k].file, file)) { known = windows_names[k].name; break; }
        CFIndex next = i + 1;
        while (next < count && faces[next].file == file) next++;
        if (kind) {
            for (CFIndex k = i; k < next; k++) fprintf(out, "%s%s", k > i ? " & " : "", faces[k].face);
            fprintf(out, " (%s)%c%s%c", kind, 0, known ? known : file, 0);
            // "Selawik Bold" is "Segoe UI Bold" as well.
            for (size_t k = 0; known && next == i + 1 && k < sizeof substitutes / sizeof *substitutes; k++) {
                size_t part = strlen(substitutes[k][1]);
                if (!strcmp(substitutes[k][0], substitutes[k][1]) || strncmp(faces[i].face, substitutes[k][1], part) || (faces[i].face[part] && faces[i].face[part] != ' ')) continue;
                const char *rest = faces[i].face + part;
                fprintf(out, "%s%s (%s)%c%s%c", substitutes[k][0], strcmp(rest, " Regular") ? rest : "", kind, 0, known, 0);
                break;
            }
        }
        i = next;
    }
    if (out && !fclose(out)) { font_names = to; font_names_size = size; }
    for (CFIndex i = 0; i < count; i++) free(faces[i].face);
    free(faces);
}

uint64_t mast_gdi(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    switch (what) {
    case G_FILL: {
        // a: the target; b: a rectangle (four 64-bit numbers); c: the brush; d: the binary raster operation.
        int64_t *r = (int64_t *)b;
        Box at = { r[0], r[1], r[2], r[3] };
        bring((Target *)a, &at);
        fill((Target *)a, r[0], r[1], r[2], r[3], (Brush *)c, d ? d : 13);
        give((Target *)a, &at);
        return 1;
    }
    case G_BLIT: {
        Blit *q = (Blit *)b;
        Box at = side_of(q->x, q->y, q->w, q->h);
        bring((Target *)a, &at);
        if (q->source) bring_source((Target *)q->source, side_of(q->sx, q->sy, q->sw, q->sh));
        blit((Target *)a, q);
        give((Target *)a, &at);
        return 1;
    }
    // a: a target; b: a rectangle, whose pixels are then what the program's bits say.
    case G_BRING: bring_source((Target *)a, *(Box *)b); return 1;
    case G_CONVERT_CHANGED: convert_changed((Layout *)a, (Layout *)b); return 1;
    case G_OUTLINE: {
        // a: the font; b: a UTF-16 unit, or 0x10000 and a glyph; c: room for d 64-bit numbers. How many the outline takes; 0 if too many.
        Font *ft = (Font *)a;
        if (!ft) return 0;
        UniChar ch = (UniChar)b;
        CGGlyph g[2];
        int own = (b & 0x10000) != 0;
        UniChar other = own ? lent_of(ft, ch) : 0;
        if (other) { own = 0; ch = other; }
        CTFontRef f = own ? (CTFontRef)CFRetain(ft->font) : glyph_of(ft, &ch, 1, g);
        if (own) g[0] = ch < CTFontGetGlyphCount(f) ? ch : 0;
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
        Box at = { p[0] < p[2] ? p[0] : p[2], p[1] < p[3] ? p[1] : p[3], (p[0] < p[2] ? p[2] : p[0]) + 1, (p[1] < p[3] ? p[3] : p[1]) + 1 };
        bring((Target *)a, &at);
        draw_line((Target *)a, p[0], p[1], p[2], p[3], pen, d ? d : 13, (Brush *)e);
        give((Target *)a, &at);
        return 1;
    }
    case G_PATH: {
        Box at = { 0 };
        if (((Target *)a)->guest) { at = path_box((PathAsk *)b); bring((Target *)a, &at); }
        draw_path((Target *)a, (PathAsk *)b);
        give((Target *)a, &at);
        return 1;
    }
    case G_PATH_MAKE: {
        // a: a PathAsk, whose path is widened by its stroke, or without one made of lines only; b: gets where its points are, in
        // memory of malloc's, and how many.
        PathAsk *q = (PathAsk *)a;
        Points p = q->stroke ? widened((PathPoint *)q->points, q->count, q->x, q->y, (Stroke *)q->stroke) : flattened((PathPoint *)q->points, q->count, q->x, q->y);
        ((uint64_t *)b)[0] = (uint64_t)p.at;
        ((uint64_t *)b)[1] = p.n;
        return 1;
    }
    case G_PATH_ROWS: return path_rectangles((PathAsk *)a, (int64_t *)b, (uint64_t *)c);
    case G_ARC: return arc_points((double *)a, b, c != 0, (PathPoint *)d);
    case G_TEXT_PATH: {
        // a: a Text; b as for G_PATH_MAKE.
        Points p = text_path((Text *)a);
        ((uint64_t *)b)[0] = (uint64_t)p.at;
        ((uint64_t *)b)[1] = p.n;
        return 1;
    }
    case G_FONT_ADD: {
        // a: a file's bytes, b of them; c: AddFontResourceEx's flags; d: the file on the Mac as a C string, or 0; e: gets how many
        // fonts there are; f: the name that they are taken away by, UTF-16 with a zero, or 0. The number of the addition, or 0.
        size_t n = 0;
        while (f && ((const UniChar *)f)[n]) n++;
        CFStringRef key = f ? CFStringCreateWithCharacters(NULL, (const UniChar *)f, (CFIndex)n) : NULL;
        uint64_t id = add_font((const void *)a, b, c, (const char *)d, key, (uint64_t *)e);
        if (key) CFRelease(key);
        return id;
    }
    case G_FONT_REMOVE: {
        // a: the number, for fonts of memory; or b: the name, UTF-16 with a zero, and c: the flags. Whether there were such fonts.
        size_t n = 0;
        while (b && ((const UniChar *)b)[n]) n++;
        CFStringRef key = b ? CFStringCreateWithCharacters(NULL, (const UniChar *)b, (CFIndex)n) : NULL;
        int was = remove_font(a, key, c);
        if (key) CFRelease(key);
        return (uint64_t)was;
    }
    case G_FAMILIES: return families((UniChar *)a, b);
    case G_FACES: return faces((const UniChar *)a, b, (FaceAsk *)c, d);
    // a: the font; b: a table's name, its first letter in the low byte, or 0 for a file of all of them; c gets it, in memory
    // of malloc's. Its size, or 0 for a table that the font hasn't got.
    case G_FONT_DATA: return a ? font_data(((Font *)a)->font, (uint32_t)b, (void **)c) : 0;
    case G_PROFILE: {
        // c: gets sRGB's color profile as the Mac makes it, in memory of malloc's; how many bytes it has is the answer.
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CFDataRef data = space ? CGColorSpaceCopyICCData(space) : NULL;
        CGColorSpaceRelease(space);
        if (!data) return 0;
        uint64_t n = (uint64_t)CFDataGetLength(data);
        void *to = malloc(n);
        if (to) memcpy(to, CFDataGetBytePtr(data), n);
        CFRelease(data);
        *(void **)c = to;
        return to ? n : 0;
    }
    case G_KERNING: return a ? kerning_of((Font *)a, (uint64_t **)b) : 0; // b: where they are, until the next font is asked for
    case G_FONT_OUTLINE: if (!a) return 0; font_outline((Font *)a, (int64_t *)b, (UniChar *)c); return 1;
    case G_BLIT_MAPPED: {
        Mapped *q = (Mapped *)b;
        const double *m = q->m;
        Box at = box_of(m[4] + fmin(m[0], 0) + fmin(m[2], 0), m[5] + fmin(m[1], 0) + fmin(m[3], 0), m[4] + fmax(m[0], 0) + fmax(m[2], 0) + 1, m[5] + fmax(m[1], 0) + fmax(m[3], 0) + 1);
        bring((Target *)a, &at);
        if (q->b.source) bring_source((Target *)q->b.source, side_of(q->b.sx, q->b.sy, q->b.sw, q->b.sh));
        blit_mapped((Target *)a, q);
        give((Target *)a, &at);
        return 1;
    }
    case G_FONT_NEW: return font_new((FontAsk *)a);
    case G_FONT_FREE: {
        Font *ft = (Font *)a;
        if (ft && kerning.of == ft) { free(kerning.pairs); memset(&kerning, 0, sizeof kerning); }
        if (ft) { CFRelease(ft->font); for (int i = 0; i < 256; i++) free(ft->widths[i]); free(ft); }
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
        // a: the font; b: UTF-16 or glyphs, c: its length; d: where each unit ends, or 0. The width.
        if (!font_of(a)) return 0;
        return (uint64_t)extent(a, (const UniChar *)b, c, (int64_t *)d);
    }
    case G_TEXT: {
        Box at = { 0 };
        if (((Target *)a)->guest) { at = text_box((Text *)b); bring((Target *)a, &at); }
        draw_text((Target *)a, (Text *)b);
        give((Target *)a, &at);
        return 1;
    }
    case G_GLYPHS: {
        // a: the font; b: UTF-16, c: its length; d: gets the font's glyph of each unit, as its table `cmap` has them, or 0;
        // e: whether one that it lacks gets a number to be drawn by, see `lend`.
        if (!a) return 0;
        CTFontGetGlyphsForCharacters(((Font *)a)->font, (const UniChar *)b, (CGGlyph *)d, (CFIndex)c);
        for (uint64_t i = 0; e && i < c; i++) if (!((CGGlyph *)d)[i]) ((CGGlyph *)d)[i] = lend((Font *)a, ((const UniChar *)b)[i]);
        return 1;
    }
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
    // The faces and files for the registry, into room for b bytes at a, and how many bytes they take.
    case G_FONT_NAMES: {
        static dispatch_once_t once;
        dispatch_once_f(&once, NULL, find_font_names);
        if (font_names_size && font_names_size <= b) memcpy((char *)a, font_names, font_names_size);
        return font_names_size;
    }
    // The folder that those paths are from, one more than its descriptor.
#ifdef MAST_IOS
    // An app may not open the root there. The files' names are whole ones, so that any folder of its own will do.
    case G_FONT_ROOT: return (uint64_t)(open(getenv("HOME") ? getenv("HOME") : ".", O_SEARCH | O_DIRECTORY | O_CLOEXEC) + 1);
#else
    case G_FONT_ROOT: return (uint64_t)(open("/", O_SEARCH | O_DIRECTORY | O_CLOEXEC) + 1);
#endif
    case G_CONVERT: convert((Layout *)a, (Layout *)b); return 1;
    }
    if (what >= PRINT_COUNT && what <= PRINT_LAST) return mast_print(what, a, b, c, d);
    return 0;
}
