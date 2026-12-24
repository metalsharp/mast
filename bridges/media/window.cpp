// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pictures into a window by GDI. The bridge scales them, so that GDI only copies.
#include <algorithm>
#include <cmath>
#include <map>
#include "player.hpp"

struct BitmapHeader { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image; LONG x, y; DWORD used, important; };

bool media::paint(const Frame &f, const NormalizedRect &part, int width, int height, bool shaped, uint32_t border, AVPixelFormat format, uint8_t *p) {
    Part cut = { static_cast<int>(part.left * static_cast<float>(f->width)), static_cast<int>(part.top * static_cast<float>(f->height)), 0, 0 };
    cut.width = std::clamp(static_cast<int>(std::lround(part.right * static_cast<float>(f->width))) - cut.x, 1, f->width);
    cut.height = std::clamp(static_cast<int>(std::lround(part.bottom * static_cast<float>(f->height))) - cut.y, 1, f->height);
    int across = width, down = height;
    if (shaped) {
        double aspect = static_cast<double>(cut.width) / cut.height;
        if (f->sample_aspect_ratio.num > 0 && f->sample_aspect_ratio.den > 0) aspect *= static_cast<double>(f->sample_aspect_ratio.num) / f->sample_aspect_ratio.den;
        if (width > height * aspect) across = std::max(1, static_cast<int>(std::lround(height * aspect))); else down = std::max(1, static_cast<int>(std::lround(width / aspect)));
    }
    size_t line = static_cast<size_t>(width) * 4;
    if (across != width || down != height) {
        if (format == AV_PIX_FMT_RGBA) border = (border & 0xFF00FF00) | (border & 0xFF) << 16 | (border >> 16 & 0xFF);
        auto *q = reinterpret_cast<uint32_t *>(p);
        std::fill(q, q + static_cast<size_t>(width) * static_cast<size_t>(height), border);
    }
    size_t start = static_cast<size_t>((height - down) / 2) * line + static_cast<size_t>((width - across) / 2) * 4;
    bool all = cut.x == 0 && cut.y == 0 && cut.width == f->width && cut.height == f->height;
    // Kept for the next picture, which is most often of the same size.
    static thread_local Scaler scaler;
    return scaler.convert(f.get(), { format, false, across, down, static_cast<int>(line) }, p + start, static_cast<int>(line), all ? nullptr : &cut);
}
bool media::paint(const Frame &f, const NormalizedRect &part, int width, int height, bool shaped, uint32_t border, AVPixelFormat format, std::vector<uint8_t> &out) {
    out.resize(static_cast<size_t>(width) * 4 * static_cast<size_t>(height));
    return paint(f, part, width, height, shaped, border, format, out.data());
}
void Screen::window(HWND w) { std::lock_guard hold(lock); to = w; }
HWND Screen::window() { std::lock_guard hold(lock); return to; }
void Screen::place(const NormalizedRect *f, const RECT *t) { { std::lock_guard hold(lock); if (f) from = *f; if (t) { where = *t; whole = false; } } repaint(); }
void Screen::placed(NormalizedRect &f, RECT &t) {
    std::lock_guard hold(lock);
    f = from;
    t = where;
    if (whole && to) user("GetClientRect", "ikp", to.value, &t);
}
void Screen::fill() { { std::lock_guard hold(lock); whole = true; } repaint(); }
bool Screen::fills() { std::lock_guard hold(lock); return whole; }
void Screen::keep_shape(bool on) { { std::lock_guard hold(lock); shaped = on; } repaint(); }
void Screen::border(DWORD color) { std::lock_guard hold(lock); edge = color; }
media::Frame Screen::picture() { std::lock_guard hold(lock); return last; }
SIZE Screen::size(SIZE *shape) {
    auto f = picture();
    SIZE s = f ? SIZE{ f->width, f->height } : SIZE{};
    if (shape) {
        *shape = s;
        if (f && f->sample_aspect_ratio.num > 0 && f->sample_aspect_ratio.den > 0) shape->cx = static_cast<LONG>(std::lround(static_cast<double>(s.cx) * f->sample_aspect_ratio.num / f->sample_aspect_ratio.den));
    }
    return s;
}
void Screen::take(const media::Frame &f) { { std::lock_guard hold(lock); last = f; } draw(f); }
void Screen::repaint() { if (auto f = picture()) draw(f); }
void Screen::clear() { std::lock_guard hold(lock); last = nullptr; }
void Screen::draw(const media::Frame &f) {
    HWND w;
    RECT t{};
    NormalizedRect part;
    bool shape;
    DWORD color;
    { std::lock_guard hold(lock); w = to; part = from; shape = shaped; color = edge; }
    if (!w) return;
    placed(part, t);
    int width = t.width(), height = t.height();
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return;
    std::lock_guard hold(drawing);
    if (!pixels.resize(sizeof(BitmapHeader) + static_cast<size_t>(width) * 4 * static_cast<size_t>(height))) return;
    auto *h = reinterpret_cast<BitmapHeader *>(pixels.data());
    *h = { sizeof *h, width, -height, 1, 32, 0, 0, 0, 0, 0, 0 };
    auto *p = pixels.data() + sizeof *h;
    uint32_t edges = (color & 0xFF) << 16 | (color & 0xFF00) | (color >> 16 & 0xFF);        // a COLORREF is the other way round
    if (!media::paint(f, part, width, height, shape, edges, AV_PIX_FMT_BGR0, p)) return;
    uint64_t dc = user("GetDC", "kk", w.value);
    if (!dc) return;
    gdi("SetDIBitsToDevice", "ikiiIIiiIIppI", dc, t.left, t.top, width, height, 0, 0, 0, height, p, h, 0);
    user("ReleaseDC", "ikk", w.value, dc);
}
uint8_t *dib_of(const media::Frame &f, DWORD &size) {
    if (!f) return nullptr;
    int line = f->width * 4;
    size_t image = static_cast<size_t>(line) * static_cast<size_t>(f->height);
    auto *all = static_cast<uint8_t *>(task_memory(sizeof(BitmapHeader) + image));
    if (!all) return nullptr;
    auto *h = reinterpret_cast<BitmapHeader *>(all);
    *h = { sizeof *h, f->width, f->height, 1, 32, 0, static_cast<DWORD>(image), 0, 0, 0, 0 };
    media::Scaler s;
    if (!s.convert(f.get(), { AV_PIX_FMT_BGR0, false, f->width, f->height, line }, all + sizeof *h, -line)) { task_free(all); return nullptr; }
    size = static_cast<DWORD>(sizeof *h + image);
    return all;
}

// Windows of the bridge's own.

static std::mutex &windows_lock() { static auto &l = *new std::mutex; return l; }
static std::map<uint64_t, std::shared_ptr<OwnWindow::Handler>> &windows() { static auto &w = *new std::map<uint64_t, std::shared_ptr<OwnWindow::Handler>>; return w; }
static intptr_t own_procedure(HWND w, UINT message, uintptr_t a, intptr_t b) {
    std::shared_ptr<OwnWindow::Handler> h;
    { std::lock_guard hold(windows_lock()); if (auto i = windows().find(w.value); i != windows().end()) h = i->second; }
    intptr_t answer = 0;
    if (h && (*h)(w, message, a, b, answer)) return answer;
    return static_cast<intptr_t>(user("DefWindowProcW", "zkIZz", w.value, message, a, b));
}
OwnWindow::OwnWindow(const char16_t *title, DWORD style, HWND parent, Handler h) {
    // Of a class that is there, whose procedure is replaced.
    static const mbi_addr procedure = host->function_for_program(reinterpret_cast<void *>(own_procedure), "zkIZz", nullptr);
    is = user("CreateWindowExW", "kIWWIiiiikkkp", 0, u"Static", title, style, INT32_MIN, 0, INT32_MIN, 0, parent.value, 0, 0, nullptr);
    if (!is) return;
    { std::lock_guard hold(windows_lock()); windows()[is.value] = std::make_shared<Handler>(std::move(h)); }
    if (host->narrow) user("SetWindowLongW", "ikiI", is.value, -4, procedure); else user("SetWindowLongPtrW", "zkiz", is.value, -4, procedure);
}
OwnWindow::~OwnWindow() {
    if (!is) return;
    { std::lock_guard hold(windows_lock()); windows().erase(is.value); }
    // Only its own thread can destroy it.
    if (user("GetWindowThreadProcessId", "Ikp", is.value, nullptr) == kernel("GetCurrentThreadId", "I")) user("DestroyWindow", "ik", is.value);
    else user("PostMessageW", "ikIZz", is.value, 0x10, 0, 0);
}
void OwnWindow::post(UINT message, uintptr_t a, intptr_t b) const { user("PostMessageW", "ikIZz", is.value, message, a, b); }
