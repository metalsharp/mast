// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Reading and writing the little-endian structures of files and metafiles, and the objects of [MS-EMFPLUS].
#pragma once
#include "gdiplus.hpp"

struct Reader {
    const uint8_t *p, *end;
    bool ok = true;
    Reader(const uint8_t *p, size_t n) : p(p), end(p + n) {}
    size_t left() const { return size_t(end - p); }
    template <class T> T get() { T v{}; if (left() < sizeof(T)) { ok = false; p = end; return v; } memcpy(&v, p, sizeof(T)); p += sizeof(T); return v; }
    const uint8_t *take(size_t n) { if (left() < n) { ok = false; p = end; return nullptr; } auto *q = p; p += n; return q; }
    template <class T> bool array(std::vector<T> &out, size_t n) { if (n > left() / sizeof(T)) { ok = false; return false; } out.resize(n); if (n) memcpy(out.data(), p, n * sizeof(T)); p += n * sizeof(T); return true; }
};
struct Writer {
    Bytes b;
    template <class T> void put(const T &v) { auto *q = reinterpret_cast<const uint8_t *>(&v); b.insert(b.end(), q, q + sizeof(T)); }
    void put(const void *q, size_t n) { auto *u = static_cast<const uint8_t *>(q); b.insert(b.end(), u, u + n); }
    template <class T> void array(const std::vector<T> &v) { put(v.data(), v.size() * sizeof(T)); }
    void pad() { while (b.size() & 3) b.push_back(0); }
    template <class T> void set(size_t at, T v) { memcpy(b.data() + at, &v, sizeof(T)); }
};
constexpr uint32_t GRAPHICS_VERSION = 0xDBC01002;

int relative(Reader &r);
void write_matrix(Writer &w, const Xform &m);
Xform read_matrix(Reader &r);
void write_path(Writer &w, const Path &p);
bool read_path(Reader &r, Path &p);
void write_region(Writer &w, const Region &r);
bool read_region(Reader &r, Region &out);
