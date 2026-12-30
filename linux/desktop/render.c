// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The RENDER extension, version 0.10: pictures over each other with transparency, letters with soft edges, gradients, and cursors in color.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "x11.h"

enum { A8 = 0x30, A1, RGB24, ARGB32, A4, FORMATS = 5 };
static const struct { uint8_t depth, shift[4], bits[4]; } formats[FORMATS] = {
    {8, {0, 0, 0, 0}, {0, 0, 0, 8}}, {1, {0, 0, 0, 0}, {0, 0, 0, 1}}, {24, {16, 8, 0, 0}, {8, 8, 8, 0}}, {32, {16, 8, 0, 24}, {8, 8, 8, 8}}, {4, {0, 0, 0, 0}, {0, 0, 0, 4}},
};

struct picture {
    struct thing thing;
    uint32_t window;                // it is of this window, or of `pixmap`, or a color or a gradient
    struct drawable *pixmap, *mask;
    int format, repeat, clip_x, clip_y, clips;
    bool clipped, each_color, smooth, turned;
    CGRect *clip;
    double matrix[9];
    enum { OF_PIXELS, OF_COLOR, OF_LINE, OF_CIRCLES, OF_ANGLE } kind;
    uint32_t color;
    double from[3], to[3];          // of a gradient
    int stops;
    struct { double at, color[4]; } *stop;
};
struct glyphs { struct thing thing; int format, refs; size_t room; struct glyph { uint32_t id; int width, height, x, y, dx, dy; uint32_t *bits; struct glyph *next; } *all[256]; };

struct drawable *hold(struct drawable *d) { if (d) d->refs++; return d; }
void drop(struct drawable **d) {
    struct drawable *was = *d;
    *d = NULL;
    if (was && !--was->refs) { drawable_free(was); free(was); }
}
static void glyphs_drop(struct glyphs *g) {
    if (--g->refs) return;
    for (int i = 0; i < 256; i++) for (struct glyph *x = g->all[i], *n; x; x = n) n = x->next, free(x->bits), free(x);
    free(g);
}
void free_drawing(struct thing *t) {
    switch (t->kind) {
    case PIXMAP: { struct drawable *d = (struct drawable *)t; drop(&d); return; }
    case GC: { struct gc *g = (struct gc *)t; drop(&g->tile), drop(&g->stipple), drop(&g->mask); free(g->clip); break; }
    case FONT: free_font(t); break;
    case CURSOR: free(((struct cursor *)t)->look); break;
    case PICTURE: { struct picture *p = (struct picture *)t; drop(&p->pixmap), drop(&p->mask); free(p->clip); free(p->stop); break; }
    case GLYPHS: glyphs_drop(*(struct glyphs **)(void *)(t + 1)); break;
    default: break;
    }
    free(t);
}

static struct drawable *pixels(const struct picture *p) { return p->window ? drawable(p->window) : p->pixmap; }

// == What color a picture has at a place: alpha, red, green and blue in 8 bits each, already times alpha ==

static uint32_t mul(uint32_t v, uint32_t a) {
    uint32_t x = (v & 0xFF00FF) * a + 0x800080, y = (v >> 8 & 0xFF00FF) * a + 0x800080;
    x = (x + (x >> 8 & 0xFF00FF)) >> 8 & 0xFF00FF, y = (y + (y >> 8 & 0xFF00FF)) & 0xFF00FF00;
    return x | y;
}
static uint32_t in_format(int format, uint32_t v) {
    switch (format) {
    case A8: return v << 24;
    case A1: return v & 1 ? 0xFF000000 : 0;
    case A4: return (v & 15) * 0x11u << 24;
    case RGB24: return v | 0xFF000000;
    default: return v;
    }
}
static int around(int v, int n, int repeat) {
    if (repeat == 1) { v %= n; return v < 0 ? v + n : v; }
    if (repeat == 2) return v < 0 ? 0 : v >= n ? n - 1 : v;
    if (repeat == 3) { v %= 2 * n; if (v < 0) v += 2 * n; return v < n ? v : 2 * n - 1 - v; }
    return v < 0 || v >= n ? -1 : v;
}
static uint32_t one(const struct picture *p, const struct drawable *d, int x, int y) {
    x = around(x, d->width, p->repeat), y = around(y, d->height, p->repeat);
    return x < 0 || y < 0 ? 0 : in_format(p->format, d->bits[(size_t)y * (size_t)d->width + (size_t)x]);
}
static uint32_t gradient(const struct picture *p, double x, double y) {
    double t = 0;
    if (p->kind == OF_LINE) {
        double dx = p->to[0] - p->from[0], dy = p->to[1] - p->from[1], l = dx * dx + dy * dy;
        t = l ? ((x - p->from[0]) * dx + (y - p->from[1]) * dy) / l : 0;
    } else if (p->kind == OF_ANGLE) {
        t = (atan2(y - p->from[1], x - p->from[0]) / (2 * M_PI)) + p->from[2] / 360;
        t -= floor(t);
    } else {
        // The larger t whose circle goes through the point and has a radius.
        double cx = p->to[0] - p->from[0], cy = p->to[1] - p->from[1], r = p->to[2] - p->from[2], px = x - p->from[0], py = y - p->from[1];
        double a = cx * cx + cy * cy - r * r, b = px * cx + py * cy + p->from[2] * r, c = px * px + py * py - p->from[2] * p->from[2];
        double q = b * b - a * c;
        if (fabs(a) < 1e-9) { if (!b) return 0; t = c / (2 * b); }
        else { if (q < 0) return 0; t = (b + sqrt(q)) / a; double u = (b - sqrt(q)) / a; if (u > t) { double s = u; u = t; t = s; } if (p->from[2] + t * r < 0) t = u; }
        if (p->from[2] + t * r < 0) return 0;
    }
    if (p->repeat == 1) t -= floor(t);
    else if (p->repeat == 3) t = fabs(t - 2 * floor(t / 2 + .5));
    else if (!p->repeat && (t < 0 || t > 1)) return 0;
    int i = 0;
    while (i < p->stops && p->stop[i].at <= t) i++;
    const double *a = p->stop[i ? i - 1 : 0].color, *b = p->stop[i < p->stops ? i : p->stops - 1].color;
    double w = i && i < p->stops ? (t - p->stop[i - 1].at) / (p->stop[i].at - p->stop[i - 1].at) : 0, v[4];
    for (int k = 0; k < 4; k++) v[k] = a[k] + (b[k] - a[k]) * w;
    return (uint32_t)(v[3] * 255 + .5) << 24 | (uint32_t)(v[0] * v[3] * 255 + .5) << 16 | (uint32_t)(v[1] * v[3] * 255 + .5) << 8 | (uint32_t)(v[2] * v[3] * 255 + .5);
}
static uint32_t color(const struct picture *p, const struct drawable *d, int x, int y) {
    if (p->kind == OF_COLOR) return p->color;
    if (!p->turned && p->kind == OF_PIXELS) return one(p, d, x, y);
    double fx = x + .5, fy = y + .5;
    if (p->turned) {
        const double *m = p->matrix;
        double w = m[6] * fx + m[7] * fy + m[8], u = m[0] * fx + m[1] * fy + m[2], v = m[3] * fx + m[4] * fy + m[5];
        if (!w) return 0;
        fx = u / w, fy = v / w;
    }
    if (p->kind != OF_PIXELS) return gradient(p, fx, fy);
    if (!p->smooth) return one(p, d, (int)floor(fx - 1e-6), (int)floor(fy - 1e-6));
    fx -= .5, fy -= .5;
    int x0 = (int)floor(fx), y0 = (int)floor(fy);
    uint32_t wx = (uint32_t)((fx - x0) * 255 + .5), wy = (uint32_t)((fy - y0) * 255 + .5);
    uint32_t top = mul(one(p, d, x0, y0), 255 - wx) + mul(one(p, d, x0 + 1, y0), wx), low = wy ? mul(one(p, d, x0, y0 + 1), 255 - wx) + mul(one(p, d, x0 + 1, y0 + 1), wx) : 0;
    return mul(top, 255 - wy) + mul(low, wy);
}

// == One over another ==

static uint32_t share(uint32_t v, uint32_t by) { v = v * by + 128; return (v + (v >> 8)) >> 8; }
static uint32_t joined(int op, uint32_t s, uint32_t m, uint32_t d) {
    // `m` is the mask's alpha for each color, all four the same unless it has its own for each.
    uint32_t out = 0, da = d >> 24, sa = s >> 24;
    for (int k = 0; k < 32; k += 8) {
        uint32_t by = m >> k & 0xFF, c = share(s >> k & 0xFF, by), a = share(sa, by), under = d >> k & 0xFF, fa, fb;
        switch (op) {
        case 0: fa = 0, fb = 0; break;
        case 1: fa = 255, fb = 0; break;
        case 2: fa = 0, fb = 255; break;
        case 3: fa = 255, fb = 255 - a; break;
        case 4: fa = 255 - da, fb = 255; break;
        case 5: fa = da, fb = 0; break;
        case 6: fa = 0, fb = a; break;
        case 7: fa = 255 - da, fb = 0; break;
        case 8: fa = 0, fb = 255 - a; break;
        case 9: fa = da, fb = 255 - a; break;
        case 10: fa = 255 - da, fb = a; break;
        case 11: fa = 255 - da, fb = 255 - a; break;
        case 12: fa = 255, fb = 255; break;
        default: fa = a && 255 - da < a ? (255 - da) * 255 / a : 255, fb = 255; break;
        }
        uint32_t v = share(c, fa) + share(under, fb);
        out |= (v > 255 ? 255 : v) << k;
    }
    return out;
}
static uint32_t out_format(int format, uint32_t v) {
    switch (format) {
    case A8: return v >> 24;
    case A1: return v >> 31;
    case A4: return v >> 28;
    case RGB24: return v & 0xFFFFFF;
    default: return v;
    }
}
// Coverage that isn't a picture: of letters and shapes. Words as `one` gives them.
struct cover { const uint32_t *bits; int width; bool each_color; };
static void paint(int op, const struct picture *s, const struct picture *m, const struct cover *k, struct picture *to, int sx, int sy, int mx, int my, int x, int y, int width, int height) {
    struct drawable *d = pixels(to), *sd = s->kind == OF_PIXELS ? pixels(s) : NULL, *md = m && m->kind == OF_PIXELS ? pixels(m) : NULL;
    if (!d || !d->bits || (s->kind == OF_PIXELS && (!sd || !sd->bits)) || (m && m->kind == OF_PIXELS && (!md || !md->bits))) return;
    struct within in = {0, 0, d->width, d->height, to->clipped ? to->clips : -1, to->clip_x, to->clip_y, to->clip, to->mask};
    int x1 = x < 0 ? -x : 0, y1 = y < 0 ? -y : 0, x2 = width < d->width - x ? width : d->width - x, y2 = height < d->height - y ? height : d->height - y;
    if (x1 >= x2 || y1 >= y2) return;
    // A picture onto itself is read before it is written.
    uint32_t *before = NULL;
    struct drawable same;
    if (sd == d) { before = malloc((size_t)d->width * (size_t)d->height * 4); memcpy(before, d->bits, (size_t)d->width * (size_t)d->height * 4); same = *d, same.bits = before, sd = &same; }
    bool open = !in.mask && in.count < 0, plain = open && !m && !k && s->kind == OF_PIXELS && !s->turned && !s->repeat && to->format == s->format && op == 1;
    // One rectangle as the clip is only smaller.
    if (!in.mask && in.count == 1) {
        CGRect c = in.clip[0];
        int l = (int)c.origin.x + in.dx - x, t = (int)c.origin.y + in.dy - y;
        if (l > x1) x1 = l;
        if (t > y1) y1 = t;
        if (l + (int)c.size.width < x2) x2 = l + (int)c.size.width;
        if (t + (int)c.size.height < y2) y2 = t + (int)c.size.height;
        open = true;
    }
    for (int j = y1; j < y2; j++) {
        uint32_t *line = d->bits + (size_t)(y + j) * (size_t)d->width + x;
        if (plain && sy + j >= 0 && sy + j < sd->height && sx + x1 >= 0 && sx + x2 <= sd->width) {
            memcpy(line + x1, sd->bits + (size_t)(sy + j) * (size_t)sd->width + sx + x1, (size_t)(x2 - x1) * 4);
            continue;
        }
        for (int i = x1; i < x2; i++) {
            if (!open && !inside(&in, x + i, y + j)) continue;
            uint32_t by = ~0u;
            if (k) by = k->bits[(size_t)j * (size_t)k->width + (size_t)i];
            else if (m) by = color(m, md, mx + i, my + j);
            if (!(k ? k->each_color : m && m->each_color)) by = (by >> 24) * 0x1010101;
            if (!by && (op == 3 || op == 12)) continue;
            uint32_t from = color(s, sd, sx + i, sy + j);
            line[i] = out_format(to->format, by == ~0u && (op == 1 || (op == 3 && from >> 24 == 255)) ? from : joined(op, from, by, in_format(to->format, line[i])));
        }
    }
    free(before);
    if (to->window) damaged((struct window *)d);
}

// == Shapes ==

static double fixed(const uint8_t *at) { return (int32_t)get32(at) / 65536.0; }
typedef struct { double x1, y1, x2, y2; } Edge;
static double edge_at(const Edge *e, double y) { return e->y2 == e->y1 ? e->x1 : e->x1 + (y - e->y1) * (e->x2 - e->x1) / (e->y2 - e->y1); }
struct area { int x, y, width, height; float *part; };
static void area_add(struct area *a, double top, double bottom, const Edge *l, const Edge *r) {
    enum { LINES = 5 };
    for (int y = (int)fmax(floor(top), a->y); y < a->y + a->height && y < bottom; y++) for (int i = 0; i < LINES; i++) {
        double at = y + (i + .5) / LINES;
        if (at < top || at >= bottom) continue;
        double from = fmax(edge_at(l, at), a->x), to = fmin(edge_at(r, at), a->x + a->width);
        float *line = a->part + (size_t)(y - a->y) * (size_t)a->width;
        for (int x = (int)floor(from); x < to; x++) line[x - a->x] += (float)((fmin(to, x + 1) - fmax(from, x)) / LINES);
    }
}
static void area_paint(struct area *a, int op, const struct picture *s, struct picture *to, int sx, int sy, bool hard) {
    size_t n = (size_t)a->width * (size_t)a->height;
    uint32_t *bits = malloc(n * 4 + 4);
    for (size_t i = 0; i < n; i++) bits[i] = (uint32_t)((hard ? a->part[i] >= .5f : a->part[i] > 1 ? 1 : a->part[i]) * 255 + .5f) << 24;
    paint(op, s, NULL, &(struct cover){bits, a->width, false}, to, sx + a->x, sy + a->y, 0, 0, a->x, a->y, a->width, a->height);
    free(bits), free(a->part);
}
static bool area_of(struct area *a, const struct picture *to, double left, double top, double right, double bottom) {
    const struct drawable *d = pixels(to);
    if (!d) return false;
    a->x = (int)fmax(0, floor(left)), a->y = (int)fmax(0, floor(top));
    a->width = (int)fmin(d->width, ceil(right)) - a->x, a->height = (int)fmin(d->height, ceil(bottom)) - a->y;
    if (a->width <= 0 || a->height <= 0) return false;
    a->part = calloc((size_t)a->width * (size_t)a->height, sizeof(float));
    return true;
}
static void triangle(struct area *a, const double *x, const double *y) {
    int i[3] = {0, 1, 2};
    for (int k = 0; k < 3; k++) for (int j = 0; j < 2; j++) if (y[i[j]] > y[i[j + 1]]) { int t = i[j]; i[j] = i[j + 1]; i[j + 1] = t; }
    Edge all = {x[i[0]], y[i[0]], x[i[2]], y[i[2]]}, first = {x[i[0]], y[i[0]], x[i[1]], y[i[1]]}, second = {x[i[1]], y[i[1]], x[i[2]], y[i[2]]};
    bool right = edge_at(&all, y[i[1]]) < x[i[1]];
    area_add(a, y[i[0]], y[i[1]], right ? &all : &first, right ? &first : &all);
    area_add(a, y[i[1]], y[i[2]], right ? &all : &second, right ? &second : &all);
}

// == Requests ==

enum { BadPictFormat = ERROR_RENDER, BadPicture, BadPictOp, BadGlyphSet, BadGlyph };
#define NEED(n) do { if (size < (size_t)(n)) return BadLength; } while (0)
#define PICTURE_AT(o) ({ struct picture *p_ = thing(get32(r + (o)), PICTURE); if (!p_) return BadPicture; p_; })

static int picture_values(struct picture *p, uint32_t mask, const uint8_t *v, const uint8_t *end) {
    for (int bit = 0; bit < 13; bit++) {
        if (!(mask & 1u << bit)) continue;
        if (v + 4 > end) return BadLength;
        uint32_t n = get32(v);
        v += 4;
        switch (bit) {
        case 0: p->repeat = (int)n; break;
        case 4: p->clip_x = (int16_t)n; break;
        case 5: p->clip_y = (int16_t)n; break;
        case 6: {
            struct drawable *d = n ? thing(n, PIXMAP) : NULL;
            if (n && !d) return BadPixmap;
            drop(&p->mask);
            p->mask = hold(d), p->clipped = false;
            break;
        }
        case 12: p->each_color = n; break;
        default: break;         // other alphas, exposures and dithering
        }
    }
    return 0;
}
static struct picture *new_picture(uint32_t id, struct client *c) {
    struct picture *p = calloc(1, sizeof *p);
    add_thing(&p->thing, id, PICTURE, c);
    p->format = ARGB32;
    return p;
}
static uint32_t color8(const uint8_t *at) { return (uint32_t)get16(at + 6) >> 8 << 24 | (uint32_t)get16(at) >> 8 << 16 | (uint32_t)get16(at + 2) >> 8 << 8 | (uint32_t)get16(at + 4) >> 8; }

static void query_formats(struct client *c) {
    uint8_t a[32] = {0}, more[FORMATS * 28 + 8 + 5 * 8 + 2 * 8 + 4] = {0}, *at = more;
    set32(a + 8, FORMATS), set32(a + 12, 1), set32(a + 16, 5), set32(a + 20, 2), set32(a + 24, 1);
    for (int i = 0; i < FORMATS; i++, at += 28) {
        set32(at, A8 + (uint32_t)i), at[4] = 1, at[5] = formats[i].depth;
        for (int k = 0; k < 4; k++) set16(at + 8 + k * 4, formats[i].shift[k]), set16(at + 10 + k * 4, (1u << formats[i].bits[k]) - 1);
    }
    set32(at, 5), set32(at + 4, RGB24), at += 8;
    static const uint8_t depths[] = {1, 4, 8, 24, 32};
    for (int i = 0; i < 5; i++) {
        at[0] = depths[i], set16(at + 2, depths[i] >= 24), at += 8;
        if (depths[i] >= 24) set32(at, depths[i] == 32 ? VISUAL_ALPHA : VISUAL), set32(at + 4, depths[i] == 32 ? ARGB32 : RGB24), at += 8;
    }
    at += 4;                    // how the screen's colors lie in a pixel: not known
    answer(c, a, more, sizeof more);
}

static struct glyphs *glyph_set(uint32_t id) { struct thing *t = thing(id, GLYPHS); return t ? *(struct glyphs **)(void *)(t + 1) : NULL; }
static void name_glyphs(struct glyphs *g, uint32_t id, struct client *c) {
    struct thing *t = calloc(1, sizeof *t + sizeof g);
    *(struct glyphs **)(void *)(t + 1) = g;
    g->refs++;
    add_thing(t, id, GLYPHS, c);
}
static size_t glyph_row(int depth, int width) { return depth == 1 ? ((size_t)width + 31) / 32 * 4 : depth == 32 ? (size_t)width * 4 : ((size_t)width + 3) / 4 * 4; }

static int add_glyphs(uint8_t *r, size_t size) {
    NEED(12);
    struct glyphs *g = glyph_set(get32(r + 4));
    if (!g) return BadGlyphSet;
    size_t n = get32(r + 8);
    if (n > size / 16) return BadLength;
    const uint8_t *ids = r + 12, *about = ids + n * 4, *data = about + n * 12, *end = r + size;
    if (data > end) return BadLength;
    int depth = formats[g->format - A8].depth;
    for (size_t i = 0; i < n; i++, about += 12) {
        int width = get16(about), height = get16(about + 2);
        size_t row = glyph_row(depth, width);
        if ((size_t)(end - data) < row * (size_t)height) return BadLength;
        uint32_t id = get32(ids + i * 4);
        struct glyph **p = &g->all[id & 255];
        while (*p && (*p)->id != id) p = &(*p)->next;
        if (!*p) *p = calloc(1, sizeof **p); else free((*p)->bits);
        struct glyph *x = *p;
        *x = (struct glyph){id, width, height, get16s(about + 4), get16s(about + 6), get16s(about + 8), get16s(about + 10), malloc((size_t)width * (size_t)height * 4 + 4), x->next};
        for (int j = 0; j < height; j++, data += row) for (int k = 0; k < width; k++)
            x->bits[j * width + k] = in_format(g->format, depth == 1 ? data[k >> 3] >> (k & 7) & 1 : depth == 32 ? get32(data + k * 4) : data[k]);
    }
    return 0;
}
static int draw_glyphs(uint8_t *r, size_t size) {
    NEED(28);
    int op = r[4], bytes = r[1] == 23 ? 1 : r[1] == 24 ? 2 : 4;
    struct picture *s = PICTURE_AT(8), *to = PICTURE_AT(12);
    struct glyphs *g = glyph_set(get32(r + 20));
    if (!g) return BadGlyphSet;
    if (op > 13) return BadPictOp;
    int sx = get16s(r + 24), sy = get16s(r + 26), x = 0, y = 0;
    bool first = true;
    for (const uint8_t *at = r + 28, *end = r + size; at + 8 <= end;) {
        size_t n = at[0];
        if (n == 255) { g = glyph_set(get32(at + 4)); if (!g) return BadGlyphSet; at += 8; continue; }
        x += get16s(at + 4), y += get16s(at + 6), at += 8;
        if (first) sx -= x, sy -= y, first = false;
        if (at + n * (size_t)bytes > end) return BadLength;
        for (size_t i = 0; i < n; i++, at += bytes) {
            uint32_t id = bytes == 1 ? *at : bytes == 2 ? get16(at) : get32(at);
            const struct glyph *k = g->all[id & 255];
            while (k && k->id != id) k = k->next;
            if (!k) { bad_value = id; return BadGlyph; }
            if (k->width && k->height) paint(op, s, NULL, &(struct cover){k->bits, k->width, g->format == ARGB32}, to, sx + x - k->x, sy + y - k->y, 0, 0, x - k->x, y - k->y, k->width, k->height);
            x += k->dx, y += k->dy;
        }
        at += (4 - (n * (size_t)bytes & 3)) & 3;
    }
    return 0;
}

static int fill_picture(struct client *c, uint8_t *r, size_t size) {
    static const size_t before[] = {16, 36, 40, 24};
    if (r[1] == 33) { NEED(16); struct picture *p = new_picture(get32(r + 4), c); p->kind = OF_COLOR, p->color = color8(r + 8); return 0; }
    int kind = r[1] - 33;
    size_t head = kind == 1 ? 28 : before[kind];
    NEED(head);
    size_t n = get32(r + head - 4);
    if (n > size / 12 || !n) return BadValue;
    NEED(head + n * 12);
    struct picture *p = new_picture(get32(r + 4), c);
    p->kind = kind == 1 ? OF_LINE : kind == 2 ? OF_CIRCLES : OF_ANGLE;
    p->from[0] = fixed(r + 8), p->from[1] = fixed(r + 12);
    if (kind == 1) p->to[0] = fixed(r + 16), p->to[1] = fixed(r + 20);
    if (kind == 2) p->to[0] = fixed(r + 16), p->to[1] = fixed(r + 20), p->from[2] = fixed(r + 24), p->to[2] = fixed(r + 28);
    if (kind == 3) p->from[2] = fixed(r + 16);
    p->stops = (int)n, p->stop = calloc(n, sizeof *p->stop);
    for (size_t i = 0; i < n; i++) {
        p->stop[i].at = fixed(r + head + i * 4);
        for (int k = 0; k < 4; k++) p->stop[i].color[k] = get16(r + head + n * 4 + i * 8 + (size_t)k * 2) / 65535.0;
    }
    return 0;
}

int render_request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    switch (r[1]) {
    case 0: set32(a + 8, 0), set32(a + 12, 10); answer(c, a, NULL, 0); return 0;
    case 1: query_formats(c); return 0;
    case 2: answer(c, a, NULL, 0); return 0;
    case 4: {
        NEED(20);
        struct drawable *d = drawable(get32(r + 8));
        uint32_t format = get32(r + 12);
        if (!d) return BadDrawable;
        if (format < A8 || format >= A8 + FORMATS) { bad_value = format; return BadPictFormat; }
        if (formats[format - A8].depth != d->depth) return BadMatch;
        struct picture *p = new_picture(get32(r + 4), c);
        p->format = (int)format;
        if (d->thing.kind == WINDOW) p->window = d->thing.id; else p->pixmap = hold(d);
        return picture_values(p, get32(r + 16), r + 20, r + size);
    }
    case 5: NEED(12); return picture_values(PICTURE_AT(4), get32(r + 8), r + 12, r + size);
    case 6: {
        NEED(12);
        struct picture *p = PICTURE_AT(4);
        size_t n = (size - 12) / 8;
        free(p->clip);
        drop(&p->mask);
        p->clip = malloc(n * sizeof(CGRect) + 1), p->clips = (int)n, p->clipped = true, p->clip_x = get16s(r + 8), p->clip_y = get16s(r + 10);
        for (size_t i = 0; i < n; i++) p->clip[i] = CGRectMake(get16s(r + 12 + i * 8), get16s(r + 14 + i * 8), get16(r + 16 + i * 8), get16(r + 18 + i * 8));
        return 0;
    }
    case 7: { NEED(8); struct picture *p = PICTURE_AT(4); remove_thing(&p->thing); free_drawing(&p->thing); return 0; }
    case 8: {
        NEED(36);
        if (r[4] > 13) return BadPictOp;
        struct picture *s = PICTURE_AT(8), *m = get32(r + 12) ? PICTURE_AT(12) : NULL, *to = PICTURE_AT(16);
        paint(r[4], s, m, NULL, to, get16s(r + 20), get16s(r + 22), get16s(r + 24), get16s(r + 26), get16s(r + 28), get16s(r + 30), get16(r + 32), get16(r + 34));
        return 0;
    }
    case 10: {
        NEED(24);
        if (r[4] > 13) return BadPictOp;
        struct picture *s = PICTURE_AT(8), *to = PICTURE_AT(12);
        size_t n = (size - 24) / 40;
        double left = INFINITY, top = INFINITY, right = -INFINITY, bottom = -INFINITY;
        for (size_t i = 0; i < n; i++) {
            const uint8_t *t = r + 24 + i * 40;
            double y1 = fixed(t), y2 = fixed(t + 4);
            Edge l = {fixed(t + 8), fixed(t + 12), fixed(t + 16), fixed(t + 20)}, k = {fixed(t + 24), fixed(t + 28), fixed(t + 32), fixed(t + 36)};
            top = fmin(top, y1), bottom = fmax(bottom, y2);
            left = fmin(left, fmin(edge_at(&l, y1), edge_at(&l, y2))), right = fmax(right, fmax(edge_at(&k, y1), edge_at(&k, y2)));
        }
        struct area area;
        if (!n || !area_of(&area, to, left, top, right, bottom)) return 0;
        for (size_t i = 0; i < n; i++) {
            const uint8_t *t = r + 24 + i * 40;
            Edge l = {fixed(t + 8), fixed(t + 12), fixed(t + 16), fixed(t + 20)}, k = {fixed(t + 24), fixed(t + 28), fixed(t + 32), fixed(t + 36)};
            area_add(&area, fixed(t), fixed(t + 4), &l, &k);
        }
        area_paint(&area, r[4], s, to, get16s(r + 20) - (int)floor(fixed(r + 32)), get16s(r + 22) - (int)floor(fixed(r + 36)), get32(r + 16) == A1);
        return 0;
    }
    case 11: case 12: case 13: {
        NEED(24);
        if (r[4] > 13) return BadPictOp;
        struct picture *s = PICTURE_AT(8), *to = PICTURE_AT(12);
        size_t n = (size - 24) / 8;
        const uint8_t *p = r + 24;
        double left = INFINITY, top = INFINITY, right = -INFINITY, bottom = -INFINITY;
        for (size_t i = 0; i < n; i++) left = fmin(left, fixed(p + i * 8)), right = fmax(right, fixed(p + i * 8)), top = fmin(top, fixed(p + i * 8 + 4)), bottom = fmax(bottom, fixed(p + i * 8 + 4));
        struct area area;
        if (n < 3 || !area_of(&area, to, left, top, right, bottom)) return 0;
        for (size_t i = 0; i + 3 <= n; i += r[1] == 11 ? 3 : 1) {
            double x[3], y[3];
            for (size_t k = 0; k < 3; k++) { size_t at = r[1] == 13 && !k ? 0 : i + k; x[k] = fixed(p + at * 8), y[k] = fixed(p + at * 8 + 4); }
            triangle(&area, x, y);
        }
        area_paint(&area, r[4], s, to, get16s(r + 20) - (int)floor(fixed(p)), get16s(r + 22) - (int)floor(fixed(p + 4)), get32(r + 16) == A1);
        return 0;
    }
    case 17: {
        NEED(12);
        uint32_t format = get32(r + 8);
        if (format < A8 || format >= A8 + FORMATS) { bad_value = format; return BadPictFormat; }
        struct glyphs *g = calloc(1, sizeof *g);
        g->format = (int)format;
        name_glyphs(g, get32(r + 4), c);
        return 0;
    }
    case 18: { NEED(12); struct glyphs *g = glyph_set(get32(r + 8)); if (!g) return BadGlyphSet; name_glyphs(g, get32(r + 4), c); return 0; }
    case 19: { NEED(8); struct thing *t = thing(get32(r + 4), GLYPHS); if (!t) return BadGlyphSet; remove_thing(t); free_drawing(t); return 0; }
    case 20: return add_glyphs(r, size);
    case 22: {
        NEED(8);
        struct glyphs *g = glyph_set(get32(r + 4));
        if (!g) return BadGlyphSet;
        for (size_t i = 8; i + 4 <= size; i += 4) for (struct glyph **p = &g->all[r[i]]; *p; p = &(*p)->next) if ((*p)->id == get32(r + i)) { struct glyph *x = *p; *p = x->next; free(x->bits); free(x); break; }
        return 0;
    }
    case 23: case 24: case 25: return draw_glyphs(r, size);
    case 26: {
        NEED(20);
        if (r[4] > 13) return BadPictOp;
        struct picture *to = PICTURE_AT(8), s = {.kind = OF_COLOR, .color = color8(r + 12), .format = ARGB32};
        for (size_t i = 20; i + 8 <= size; i += 8) paint(r[4], &s, NULL, NULL, to, 0, 0, 0, 0, get16s(r + i), get16s(r + i + 2), get16(r + i + 4), get16(r + i + 6));
        return 0;
    }
    case 27: {
        NEED(16);
        struct picture *s = PICTURE_AT(8);
        struct drawable *d = pixels(s);
        if (!d) return BadMatch;
        struct cursor *k = calloc(1, sizeof *k);
        cursor_shape(&k->look, CURSOR_PICTURE, d->width, d->height, get16(r + 12), get16(r + 14));
        uint32_t any = 0;
        for (int i = 0; i < d->width * d->height; i++) any |= k->look->pixels[i] = in_format(s->format, d->bits[i]);
        if (!(any >> 24)) k->look->kind = CURSOR_NONE;
        add_thing(&k->thing, get32(r + 4), CURSOR, c);
        return 0;
    }
    case 28: {
        NEED(44);
        struct picture *p = PICTURE_AT(4);
        static const double same[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        for (size_t i = 0; i < 9; i++) p->matrix[i] = fixed(r + 8 + i * 4);
        p->turned = memcmp(p->matrix, same, sizeof same) != 0;
        return 0;
    }
    case 29: {
        static const char names[] = "\7nearest\10bilinear\4fast\4good\4best";
        set32(a + 8, 0), set32(a + 12, 5);
        answer(c, a, names, sizeof names - 1);
        return 0;
    }
    case 30: {
        NEED(12);
        size_t n = get16(r + 8);
        NEED(12 + n);
        PICTURE_AT(4)->smooth = n && (r[12] == 'b' || r[12] == 'g');
        return 0;
    }
    case 31: {
        NEED(16);
        // The first of its pictures stands for all of them.
        struct cursor *of = thing(get32(r + 8), CURSOR), *k;
        if (!of) return BadCursor;
        size_t bytes = sizeof *of->look + (of->look->kind == CURSOR_PICTURE ? (size_t)of->look->width * (size_t)of->look->height * 4 : 0);
        k = calloc(1, sizeof *k);
        k->look = memcpy(malloc(bytes), of->look, bytes);
        add_thing(&k->thing, get32(r + 4), CURSOR, c);
        return 0;
    }
    case 33: case 34: case 35: case 36: return fill_picture(c, r, size);
    }
    return BadRequest;
}
