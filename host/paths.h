// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/paths.h: gdi32's paths, for host/draw.c. A path is a list of points in a DC's device coordinates, with the kinds
// that GetPath gives. A whole number is the middle of a pixel, as in GDI: a pixel is inside of a shape if its middle is, and
// one whose middle is on an edge belongs to the shape on its right and below. Core Graphics makes what a wide pen draws
// into a path of its own; the pixels are found here, so that regions and drawing have the same ones.

#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { PT_CLOSE = 1, PT_LINE = 2, PT_BEZIER = 4, PT_MOVE = 6 };
typedef struct { uint64_t kind; double x, y; } PathPoint;
typedef struct { PathPoint *at; size_t n, room; } Points;

static void put_point(Points *p, uint64_t kind, double x, double y) {
    if (p->n == p->room) {
        size_t room = p->room ? 2 * p->room : 64;
        PathPoint *more = realloc(p->at, room * sizeof *more);
        if (!more) return;
        p->at = more;
        p->room = room;
    }
    p->at[p->n++] = (PathPoint){ kind, x, y };
}

// What a pen draws with. `thin` is a line of one pixel, whose dashes are counted in pixels; else the width and the dashes
// are the program's units, which `m` makes the device's (x's part of x, x's of y, y's of x, y's of y). `brush` is a Brush,
// or 0 for `color`; `gaps` a Brush for what a thin line leaves out, or 0. Caps: 0 round, 1 square, 2 flat. Joins: 0 round,
// 1 bevel, 2 miter.
typedef struct { uint64_t thin, color, brush, cap, join, dash_count; double width, miter, m[4]; uint64_t gaps, unused; double dashes[16]; } Stroke;
// A record of the operations with paths: the points and how many, what is added to them, the brush of the inside or 0, the
// fill mode (1 alternate, 2 winding), the Stroke or 0, and the binary raster operation.
typedef struct { uint64_t points, count; double x, y; uint64_t brush, mode, stroke, rop; } PathAsk;

static void flat_curve(Points *to, double x0, double y0, double x1, double y1, double x2, double y2, double x3, double y3, double fine) {
    double a = hypot(x0 - 2 * x1 + x2, y0 - 2 * y1 + y2), b = hypot(x1 - 2 * x2 + x3, y1 - 2 * y2 + y3);
    double n = ceil(sqrt(0.75 * (a > b ? a : b) / fine));
    int steps = n < 1 ? 1 : n > 500 ? 500 : (int)n;
    for (int i = 1; i <= steps; i++) {
        double t = (double)i / steps, u = 1 - t, p = u * u * u, q = 3 * u * u * t, r = 3 * u * t * t, s = t * t * t;
        if (i == steps) put_point(to, PT_LINE, x3, y3);
        else put_point(to, PT_LINE, p * x0 + q * x1 + r * x2 + s * x3, p * y0 + q * y1 + r * y2 + s * y3);
    }
}
// The path as lines only.
static Points flattened(const PathPoint *p, size_t n, double dx, double dy) {
    Points out = { 0 };
    double x = 0, y = 0;
    for (size_t i = 0; i < n; i++) {
        uint64_t kind = p[i].kind & ~(uint64_t)PT_CLOSE;
        if (kind == PT_BEZIER && i + 2 < n) {
            flat_curve(&out, x, y, p[i].x + dx, p[i].y + dy, p[i + 1].x + dx, p[i + 1].y + dy, p[i + 2].x + dx, p[i + 2].y + dy, 0.1);
            i += 2;
        } else put_point(&out, kind == PT_MOVE ? PT_MOVE : PT_LINE, p[i].x + dx, p[i].y + dy);
        if (p[i].kind & PT_CLOSE && out.n) out.at[out.n - 1].kind |= PT_CLOSE;
        x = p[i].x + dx; y = p[i].y + dy;
    }
    return out;
}

// The rows of pixels inside of a path of lines, whose figures all count as closed: `f` gets each run of them.
typedef struct { double x1, y1, x2, y2; int way; } Edge;
typedef struct { double x; int way; } Cross;
typedef void (^Row)(int64_t y, int64_t l, int64_t r);
static int edge_order(const void *a, const void *b) { double d = ((const Edge *)a)->y1 - ((const Edge *)b)->y1; return d < 0 ? -1 : d > 0; }
static double on_grid(double v) { v = v < -1e8 ? -1e8 : v > 1e8 ? 1e8 : v == v ? v : 0; return round(v * 1024) / 1024; }
static void path_rows(const PathPoint *p, size_t n, int winding, int64_t top, int64_t bottom, Row f) {
    Edge *edges = malloc((2 * n + 1) * sizeof *edges);
    if (!edges) return;
    size_t count = 0;
    double sx = 0, sy = 0, x = 0, y = 0;
    for (size_t i = 0; i <= n; i++) {
        int ends = i == n || !i || (p[i].kind & ~(uint64_t)PT_CLOSE) == PT_MOVE;
        double nx = ends ? sx : on_grid(p[i].x), ny = ends ? sy : on_grid(p[i].y);
        if (i && ny != y) edges[count++] = ny > y ? (Edge){ x, y, nx, ny, 1 } : (Edge){ nx, ny, x, y, -1 };
        if (ends && i < n) { sx = on_grid(p[i].x); sy = on_grid(p[i].y); nx = sx; ny = sy; }
        x = nx; y = ny;
    }
    if (count) {
        qsort(edges, count, sizeof *edges, edge_order);
        size_t next = 0, live = 0;
        size_t *active = malloc(count * sizeof *active);
        Cross *cross = malloc(count * sizeof *cross);
        double first = ceil(edges[0].y1);
        int64_t row = first > (double)top ? (int64_t)first : top;
        for (; active && cross && row < bottom && (next < count || live); row++) {
            double at = (double)row;
            size_t kept = 0;
            for (size_t i = 0; i < live; i++) if (edges[active[i]].y2 > at) active[kept++] = active[i];
            live = kept;
            for (; next < count && edges[next].y1 <= at; next++) if (edges[next].y2 > at) active[live++] = next;
            size_t c = 0;
            for (size_t i = 0; i < live; i++) {
                Edge *e = &edges[active[i]];
                Cross k = { e->x1 + (at - e->y1) * (e->x2 - e->x1) / (e->y2 - e->y1), e->way };
                size_t j = c++;
                while (j && cross[j - 1].x > k.x) { cross[j] = cross[j - 1]; j--; }
                cross[j] = k;
            }
            int wound = 0;
            int64_t from = 0;
            for (size_t i = 0; i < c; i++) {
                int before = winding ? wound != 0 : wound & 1;
                wound += winding ? cross[i].way : 1;
                int now = winding ? wound != 0 : wound & 1;
                int64_t px = (int64_t)ceil(cross[i].x - 1e-7);
                if (!before && now) from = px;
                else if (before && !now && px > from) f(row, from, px);
            }
        }
        free(active);
        free(cross);
    }
    free(edges);
}

static void add_points(void *info, const CGPathElement *e) {
    Points *p = info;
    const CGPoint *q = e->points;
    switch (e->type) {
    case kCGPathElementMoveToPoint: put_point(p, PT_MOVE, q[0].x, q[0].y); break;
    case kCGPathElementAddLineToPoint: put_point(p, PT_LINE, q[0].x, q[0].y); break;
    case kCGPathElementAddQuadCurveToPoint: {
        CGPoint a = p->n ? CGPointMake(p->at[p->n - 1].x, p->at[p->n - 1].y) : q[0];
        put_point(p, PT_BEZIER, a.x + (q[0].x - a.x) * 2 / 3, a.y + (q[0].y - a.y) * 2 / 3);
        put_point(p, PT_BEZIER, q[1].x + (q[0].x - q[1].x) * 2 / 3, q[1].y + (q[0].y - q[1].y) * 2 / 3);
        put_point(p, PT_BEZIER, q[1].x, q[1].y);
        break;
    }
    case kCGPathElementAddCurveToPoint: for (int i = 0; i < 3; i++) put_point(p, PT_BEZIER, q[i].x, q[i].y); break;
    case kCGPathElementCloseSubpath: if (p->n) p->at[p->n - 1].kind |= PT_CLOSE; break;
    }
}
static CGMutablePathRef core_path(const PathPoint *p, size_t n, double dx, double dy, const CGAffineTransform *m) {
    CGMutablePathRef out = CGPathCreateMutable();
    int open = 0;
    for (size_t i = 0; i < n; i++) {
        uint64_t kind = p[i].kind & ~(uint64_t)PT_CLOSE;
        if (kind == PT_MOVE || !open) { CGPathMoveToPoint(out, m, p[i].x + dx, p[i].y + dy); open = 1; }
        else if (kind == PT_BEZIER && i + 2 < n) {
            CGPathAddCurveToPoint(out, m, p[i].x + dx, p[i].y + dy, p[i + 1].x + dx, p[i + 1].y + dy, p[i + 2].x + dx, p[i + 2].y + dy);
            i += 2;
        } else CGPathAddLineToPoint(out, m, p[i].x + dx, p[i].y + dy);
        if (p[i].kind & PT_CLOSE) { CGPathCloseSubpath(out); open = 0; }
    }
    return out;
}
// The outline of what a wide pen draws along the path, to be filled by the winding rule.
static Points widened(const PathPoint *p, size_t n, double dx, double dy, const Stroke *s) {
    Points out = { 0 };
    CGAffineTransform m = { s->m[0], s->m[1], s->m[2], s->m[3], 0, 0 };
    if (fabs(m.a * m.d - m.b * m.c) < 1e-9) m = CGAffineTransformIdentity;
    CGAffineTransform back = CGAffineTransformInvert(m);
    CGPathRef line = core_path(p, n, dx, dy, &back);
    if (s->dash_count) {
        CGFloat d[16];
        size_t k = s->dash_count > 16 ? 16 : s->dash_count;
        CGFloat sum = 0;
        for (size_t i = 0; i < k; i++) sum += d[i] = s->dashes[i];
        CGPathRef dashed = sum > 0 ? CGPathCreateCopyByDashingPath(line, NULL, 0, d, k) : NULL;
        if (dashed) { CGPathRelease(line); line = dashed; }
    }
    static const CGLineCap caps[] = { kCGLineCapRound, kCGLineCapSquare, kCGLineCapButt };
    static const CGLineJoin joins[] = { kCGLineJoinRound, kCGLineJoinBevel, kCGLineJoinMiter };
    CGPathRef wide = CGPathCreateCopyByStrokingPath(line, NULL, s->width, caps[s->cap % 3], joins[s->join % 3], s->miter < 1 ? 1 : s->miter);
    CGPathRelease(line);
    if (!wide) return out;
    CGPathApply(wide, &out, add_points);
    CGPathRelease(wide);
    for (size_t i = 0; i < out.n; i++) {
        CGPoint q = CGPointApplyAffineTransform(CGPointMake(out.at[i].x, out.at[i].y), m);
        out.at[i].x = q.x; out.at[i].y = q.y;
    }
    return out;
}

// The pixels of a thin line along the path, in order: `f` gets each, and how many came before it in its figure. The last one
// of a figure that isn't closed is left out, as LineTo does.
typedef void (^Dot)(int64_t x, int64_t y, int64_t step);
typedef struct { int64_t x, y; int curve; } Pixel;
static void thin_pixels(const PathPoint *p, size_t n, double dx, double dy, Dot f) {
    Pixel *px = NULL;
    size_t count = 0, room = 0;
    #define PIXEL(X, Y, C) do { \
        if (count == room) { room = room ? 2 * room : 1024; Pixel *more = room < 1 << 26 ? realloc(px, room * sizeof *px) : NULL; if (!more) { free(px); return; } px = more; } \
        px[count++] = (Pixel){ X, Y, C }; } while (0)
    double sx = 0, sy = 0, x = 0, y = 0;
    for (size_t i = 0; i <= n; i++) {
        uint64_t kind = i < n ? p[i].kind & ~(uint64_t)PT_CLOSE : PT_MOVE;
        if (kind == PT_MOVE) {
            // A closed figure has come back to its first pixel, and any other leaves out its last: neither draws it twice.
            for (size_t k = 0; k + 1 < count; k++) f(px[k].x, px[k].y, (int64_t)k);
            count = 0;
            if (i == n) break;
            sx = x = on_grid(p[i].x + dx); sy = y = on_grid(p[i].y + dy);
            PIXEL(llround(x), llround(y), 0);
            continue;
        }
        size_t last = i;
        if (kind == PT_BEZIER && i + 2 < n) {
            Points flat = { 0 };
            flat_curve(&flat, x, y, p[i].x + dx, p[i].y + dy, p[i + 1].x + dx, p[i + 1].y + dy, p[i + 2].x + dx, p[i + 2].y + dy, 0.02);
            size_t begin = count;
            for (size_t k = 0; k < flat.n; k++) {
                double ex = on_grid(flat.at[k].x), ey = on_grid(flat.at[k].y);
                int steps = (int)fmin(ceil(4 * fmax(fabs(ex - x), fabs(ey - y))), 1e6);
                for (int j = 1; j <= steps; j++) {
                    int64_t nx = llround(x + (ex - x) * j / steps), ny = llround(y + (ey - y) * j / steps);
                    if (count && px[count - 1].x == nx && px[count - 1].y == ny) continue;
                    // A corner between two pixels that touch each other is no part of a thin curve.
                    if (count > begin && count >= 2 && llabs(px[count - 2].x - nx) <= 1 && llabs(px[count - 2].y - ny) <= 1) count--;
                    PIXEL(nx, ny, 1);
                }
                x = ex; y = ey;
            }
            free(flat.at);
            last = i + 2;
            i += 2;
        }
        double ends[2][2] = { { on_grid(p[last].x + dx), on_grid(p[last].y + dy) }, { sx, sy } };
        for (int part = 0; part < (p[last].kind & PT_CLOSE ? 2 : 1); part++) {
            int64_t x0 = llround(x), y0 = llround(y), x1 = llround(ends[part][0]), y1 = llround(ends[part][1]);
            int64_t ax = llabs(x1 - x0), ay = -llabs(y1 - y0), stepx = x0 < x1 ? 1 : -1, stepy = y0 < y1 ? 1 : -1, err = ax + ay;
            while (!(x0 == x1 && y0 == y1)) {
                int64_t e2 = 2 * err;
                if (e2 >= ay) { err += ay; x0 += stepx; }
                if (e2 <= ax) { err += ax; y0 += stepy; }
                PIXEL(x0, y0, 0);
            }
            x = ends[part][0]; y = ends[part][1];
        }
    }
    #undef PIXEL
    free(px);
}

// An arc as cubic curves, into `to`, which has room for 13 points: the first has the kind PT_MOVE. `a` has the ellipse's
// middle and radii, then two points on its rays, or with `by_angles` the first angle and the sweep in radians, counterclockwise
// as seen on the screen. `way` 1 goes counterclockwise, 2 clockwise. How many points there are.
static uint64_t arc_points(const double *a, uint64_t way, int by_angles, PathPoint *to) {
    double cx = a[0], cy = a[1], rx = a[2], ry = a[3], from, sweep;
    if (by_angles) { from = a[4]; sweep = a[5]; if (fabs(sweep) > 2 * M_PI) sweep = sweep < 0 ? -2 * M_PI : 2 * M_PI; }
    else {
        double ax = rx ? (a[4] - cx) / rx : 0, ay = ry ? (cy - a[5]) / ry : 0, bx = rx ? (a[6] - cx) / rx : 0, by = ry ? (cy - a[7]) / ry : 0;
        from = atan2(ay, ax);
        sweep = atan2(by, bx) - from;
        if (way == 2) { while (sweep >= -1e-12) sweep -= 2 * M_PI; while (sweep < -2 * M_PI - 1e-9) sweep += 2 * M_PI; }
        else { while (sweep <= 1e-12) sweep += 2 * M_PI; while (sweep > 2 * M_PI + 1e-9) sweep -= 2 * M_PI; }
    }
    int parts = (int)ceil(fabs(sweep) / (M_PI / 2) - 1e-9);
    if (parts < 1) parts = 1;
    if (parts > 4) parts = 4;
    double step = sweep / parts, k = 4.0 / 3 * tan(step / 4), t = from;
    uint64_t n = 0;
    to[n++] = (PathPoint){ PT_MOVE, cx + rx * cos(t), cy - ry * sin(t) };
    for (int i = 0; i < parts; i++) {
        double u = t + step, c0 = cos(t), s0 = sin(t), c1 = cos(u), s1 = sin(u);
        to[n++] = (PathPoint){ PT_BEZIER, cx + rx * (c0 - k * s0), cy - ry * (s0 + k * c0) };
        to[n++] = (PathPoint){ PT_BEZIER, cx + rx * (c1 + k * s1), cy - ry * (s1 - k * c1) };
        to[n++] = (PathPoint){ PT_BEZIER, cx + rx * c1, cy - ry * s1 };
        t = u;
    }
    return n;
}

// The pixels inside of a path as rectangles that don't overlap, rows alike made one: four 64-bit numbers each, in memory of
// malloc's. `bounds` is what they are cut to.
static uint64_t path_rectangles(const PathAsk *a, const int64_t *bounds, uint64_t *out) {
    Points lines = flattened((const PathPoint *)a->points, a->count, a->x, a->y);
    __block int64_t *rects = NULL;
    __block size_t n = 0, room = 0;
    // Where the rows of the band above begin, and the row that is being made.
    __block size_t above = 0, row = 0;
    __block int64_t at = INT64_MIN;
    void (^end_row)(void) = ^{
        size_t was = row - above, now = n - row;
        int same = was && was == now;
        for (size_t i = 0; same && i < now; i++) {
            int64_t *u = rects + 4 * (above + i), *v = rects + 4 * (row + i);
            same = u[0] == v[0] && u[2] == v[2] && u[3] == v[1];
        }
        if (same) { for (size_t i = 0; i < now; i++) rects[4 * (above + i) + 3]++; n = row; }
        else { above = row; row = n; }
    };
    path_rows(lines.at, lines.n, a->mode == 2, bounds[1], bounds[3], ^(int64_t y, int64_t l, int64_t r) {
        if (l < bounds[0]) l = bounds[0];
        if (r > bounds[2]) r = bounds[2];
        if (l >= r) return;
        if (y != at) { if (n > row) end_row(); at = y; }
        if (n > row && rects[4 * (n - 1) + 2] == l) { rects[4 * (n - 1) + 2] = r; return; }
        if (n == room) {
            room = room ? 2 * room : 256;
            int64_t *more = realloc(rects, room * 32);
            if (!more) { room = n; return; }
            rects = more;
        }
        int64_t *q = rects + 4 * n++;
        q[0] = l; q[1] = y; q[2] = r; q[3] = y + 1;
    });
    if (n > row) end_row();
    free(lines.at);
    out[0] = (uint64_t)rects;
    out[1] = n;
    return 1;
}
