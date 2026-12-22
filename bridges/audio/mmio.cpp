// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// winmm's mmio functions: buffered files, memory and the program's own I/O procedures, and RIFF chunks.

#include "winmm.hpp"
#include <algorithm>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma pack(push, 1)
struct MMIOINFO { DWORD dwFlags, fccIOProc; uintptr_t pIOProc; UINT wErrorRet; HANDLE htask; LONG cchBuffer; BYTE *pchBuffer, *pchNext, *pchEndRead, *pchEndWrite; LONG lBufOffset, lDiskOffset; DWORD adwInfo[3], dwReserved1, dwReserved2; HANDLE_MM hmmio; };
struct MMCKINFO { DWORD ckid, cksize, fccType, dwDataOffset, dwFlags; };
#pragma pack(pop)
MBI_STRUCTURE(MMIOINFO, "pack=1 dwFlags:u32 fccIOProc:u32 pIOProc:size wErrorRet:u32 htask:handle cchBuffer:i32 pchBuffer:ptr pchNext:ptr pchEndRead:ptr pchEndWrite:ptr lBufOffset:i32 lDiskOffset:i32 adwInfo:u32*3 dwReserved1:u32 dwReserved2:u32 hmmio:handle")
static_assert(sizeof(MMIOINFO) == 100 && sizeof(MMCKINFO) == 20);
std::vector<mbi_structure> mmio_structures() { return { mbi::structure<MMIOINFO> }; }

namespace {

constexpr DWORD FOURCC_DOS = 0x20534F44, FOURCC_MEM = 0x204D454D, FOURCC_RIFF = 0x46464952, FOURCC_LIST = 0x5453494C;
constexpr DWORD MMIO_WRITE = 1, MMIO_READWRITE = 2, MMIO_CREATE = 0x1000, MMIO_PARSE = 0x100, MMIO_DELETE = 0x200, MMIO_EXIST = 0x4000, MMIO_ALLOCBUF = 0x10000, MMIO_DIRTY = 0x10000000;
constexpr MMRESULT CANNOTOPEN = 259, CANNOTREAD = 261, CANNOTWRITE = 262, CANNOTSEEK = 263, CHUNKNOTFOUND = 265, UNBUFFERED = 266;
constexpr UINT IOM_READ = 0, IOM_WRITE = 1, IOM_SEEK = 2, IOM_OPEN = 3, IOM_CLOSE = 4;

struct Mmio {
    MMIOINFO i = {};
    int file = -1;
    Reachable own;              // the buffer that this made
    ~Mmio() { if (file >= 0) ::close(file); }
    bool memory() const { return i.fccIOProc == FOURCC_MEM; }
    LONG program(UINT message, uint64_t a, uint64_t b) {
        uint64_t v[] = { reinterpret_cast<uint64_t>(&i), message, a, b };
        return static_cast<LONG>(host->call_program(i.pIOProc, "z{io:MMIOINFO}Izz", v));
    }
    // The program's procedure gets the address of memory as a number, so it has to be memory that it reaches.
    static bool far(const void *p) { return host->narrow && reinterpret_cast<uintptr_t>(p) >> 32; }
    LONG read_raw(BYTE *to, LONG n) {
        if (i.pIOProc) {
            if (!far(to)) return program(IOM_READ, reinterpret_cast<uint64_t>(to), static_cast<uint64_t>(n));
            Reachable near(static_cast<size_t>(n));
            if (!near.data()) return -1;
            LONG r = program(IOM_READ, reinterpret_cast<uint64_t>(near.data()), static_cast<uint64_t>(n));
            if (r > 0) memcpy(to, near.data(), static_cast<size_t>(std::min(r, n)));
            return r;
        }
        auto r = ::pread(file, to, static_cast<size_t>(n), i.lDiskOffset); if (r > 0) i.lDiskOffset += static_cast<LONG>(r); return static_cast<LONG>(r); }
    LONG write_raw(const BYTE *from, LONG n) {
        if (i.pIOProc) {
            if (!far(from)) return program(IOM_WRITE, reinterpret_cast<uint64_t>(from), static_cast<uint64_t>(n));
            Reachable near(static_cast<size_t>(n));
            if (!near.data()) return -1;
            memcpy(near.data(), from, static_cast<size_t>(n));
            return program(IOM_WRITE, reinterpret_cast<uint64_t>(near.data()), static_cast<uint64_t>(n));
        }
        auto r = ::pwrite(file, from, static_cast<size_t>(n), i.lDiskOffset); if (r > 0) i.lDiskOffset += static_cast<LONG>(r); return static_cast<LONG>(r); }
    LONG seek_raw(LONG to, int from) {
        if (i.pIOProc) return program(IOM_SEEK, static_cast<uint64_t>(static_cast<int64_t>(to)), static_cast<uint64_t>(from));
        struct stat s = {};
        if (from == 2) ::fstat(file, &s);
        int64_t at = from == 0 ? to : from == 1 ? i.lDiskOffset + to : s.st_size + to;
        return at < 0 ? -1 : i.lDiskOffset = static_cast<LONG>(at);
    }
    LONG at() const { return i.pchBuffer ? i.lBufOffset + static_cast<LONG>(i.pchNext - i.pchBuffer) : i.lDiskOffset; }
    MMRESULT flush() {
        if (memory() || !i.pchBuffer) return NOERROR;
        if (i.dwFlags & MMIO_DIRTY) {
            // What was written: from the buffer's begin to the farthest that is there.
            LONG n = static_cast<LONG>(std::max(i.pchNext, std::min(i.pchEndRead, i.pchEndWrite)) - i.pchBuffer);
            if (n) { if (i.lDiskOffset != i.lBufOffset && seek_raw(i.lBufOffset, 0) < 0) return CANNOTSEEK; if (write_raw(i.pchBuffer, n) != n) return CANNOTWRITE; }
            i.dwFlags &= ~MMIO_DIRTY;
        }
        return NOERROR;
    }
    // Empties the buffer, and begins a new one at `to`. Reading fills it.
    MMRESULT turn(LONG to, bool fill) {
        if (MMRESULT r = flush()) return r;
        i.lBufOffset = to;
        i.pchNext = i.pchEndRead = i.pchBuffer;
        i.pchEndWrite = i.dwFlags & 3 ? i.pchBuffer + i.cchBuffer : i.pchBuffer;
        if (fill) {
            if (i.lDiskOffset != to && seek_raw(to, 0) < 0) return CANNOTSEEK;
            LONG n = read_raw(i.pchBuffer, i.cchBuffer);
            if (n < 0) return CANNOTREAD;
            i.pchEndRead = i.pchBuffer + n;
        }
        return NOERROR;
    }
    LONG read(BYTE *to, LONG n) {
        if (!i.pchBuffer) return read_raw(to, n);
        LONG done = 0;
        while (done < n) {
            LONG k = static_cast<LONG>(std::min<int64_t>(i.pchEndRead - i.pchNext, n - done));
            if (k > 0) { memcpy(to + done, i.pchNext, static_cast<size_t>(k)); i.pchNext += k; done += k; continue; }
            if (memory() || turn(at(), true) || i.pchEndRead == i.pchBuffer) break;
        }
        return done;
    }
    LONG write(const BYTE *from, LONG n) {
        if (!i.pchBuffer) return write_raw(from, n);
        LONG done = 0;
        while (done < n) {
            LONG k = static_cast<LONG>(std::min<int64_t>(i.pchEndWrite - i.pchNext, n - done));
            if (k > 0) { memcpy(i.pchNext, from + done, static_cast<size_t>(k)); i.pchNext += k; done += k; i.dwFlags |= MMIO_DIRTY; i.pchEndRead = std::max(i.pchEndRead, i.pchNext); continue; }
            if (memory()) { if (!grow()) return -1; continue; }
            if (turn(at(), false)) return -1;
        }
        return done;
    }
    bool grow() {
        if (own.empty() || i.adwInfo[0] == 0) return false;
        auto next = i.pchNext - i.pchBuffer, end = i.pchEndRead - i.pchBuffer;
        if (!own.resize(own.size() + i.adwInfo[0])) return false;
        i.pchBuffer = own.data();
        i.pchNext = i.pchBuffer + next;
        i.pchEndRead = i.pchBuffer + end;
        i.pchEndWrite = i.pchBuffer + own.size();
        i.cchBuffer = static_cast<LONG>(own.size());
        return true;
    }
    LONG seek(LONG to, int from) {
        if (!i.pchBuffer) return seek_raw(to, from);
        int64_t where = from == 0 ? to : from == 1 ? at() + to : 0;
        if (from == 2) {
            if (memory()) where = i.pchEndRead - i.pchBuffer + to;
            else { if (flush()) return -1; LONG end = seek_raw(0, 2); if (end < 0) return -1; where = end + to; }
        }
        if (where < 0) return -1;
        if (where >= i.lBufOffset && where <= i.lBufOffset + (i.pchEndRead - i.pchBuffer)) { i.pchNext = i.pchBuffer + (where - i.lBufOffset); return static_cast<LONG>(where); }
        if (memory() || turn(static_cast<LONG>(where), false)) return -1;
        return static_cast<LONG>(where);
    }
};
Handles<Mmio> files(0x30000);
std::mutex procs_lock;
std::map<DWORD, uintptr_t> procs;

template <class Text> HANDLE_MM open(Text *name, MMIOINFO *info, DWORD flags) {
    auto m = std::make_shared<Mmio>();
    if (info) { m->i.fccIOProc = info->fccIOProc; m->i.pIOProc = info->pIOProc; m->i.cchBuffer = info->cchBuffer; m->i.pchBuffer = info->pchBuffer; memcpy(m->i.adwInfo, info->adwInfo, 12); info->wErrorRet = NOERROR; }
    auto fail = [&](MMRESULT e) -> HANDLE_MM { if (info) info->wErrorRet = e; return 0; };
    std::string path = text_of(name);
    if (!m->i.fccIOProc && !m->i.pIOProc) {
        // name.ext+part is for the procedure that is installed for the extension.
        size_t plus = path.find('+'), dot = path.rfind('.', plus);
        m->i.fccIOProc = name || !info || !info->pchBuffer ? FOURCC_DOS : FOURCC_MEM;
        if (plus != std::string::npos && dot != std::string::npos) { DWORD c = 0x20202020; for (size_t k = 0; k < 4 && dot + 1 + k < plus; k++) reinterpret_cast<char *>(&c)[k] = static_cast<char>(toupper(path[dot + 1 + k])); std::lock_guard g(procs_lock); if (procs.count(c)) m->i.fccIOProc = c; }
    }
    if (!m->i.pIOProc) { std::lock_guard g(procs_lock); auto p = procs.find(m->i.fccIOProc); if (p != procs.end()) m->i.pIOProc = p->second; }
    m->i.dwFlags = flags & ~MMIO_ALLOCBUF;
    if (m->memory() && !m->i.pIOProc) {
        if (!m->i.pchBuffer) { m->own.resize(static_cast<size_t>(std::max(m->i.cchBuffer, 0)) + (m->i.cchBuffer ? 0 : 8192)); m->i.pchBuffer = m->own.data(); m->i.cchBuffer = static_cast<LONG>(m->own.size()); if (!m->i.adwInfo[0]) m->i.adwInfo[0] = 8192; }
        m->i.pchNext = m->i.pchBuffer;
        m->i.pchEndRead = flags & MMIO_CREATE ? m->i.pchBuffer : m->i.pchBuffer + m->i.cchBuffer;
        m->i.pchEndWrite = m->i.pchBuffer + m->i.cchBuffer;
    } else if (m->i.pIOProc) {
        if (LONG r = m->program(IOM_OPEN, reinterpret_cast<uint64_t>(name), 0)) return fail(static_cast<MMRESULT>(r));
    } else {
        std::string mac = mac_path(path);
        if (flags & MMIO_DELETE) return ::unlink(mac.c_str()) == 0;
        if (flags & MMIO_EXIST) return ::access(mac.c_str(), F_OK) == 0;
        if (flags & MMIO_PARSE) return !mac.empty();
        int how = flags & MMIO_WRITE ? O_WRONLY : flags & MMIO_READWRITE ? O_RDWR : O_RDONLY;
        if (flags & MMIO_CREATE) how = O_RDWR | O_CREAT | O_TRUNC;
        m->file = ::open(mac.c_str(), how | O_CLOEXEC, 0644);
        if (m->file < 0) return fail(CANNOTOPEN);
    }
    if (!m->i.pchBuffer && (flags & MMIO_ALLOCBUF || m->i.cchBuffer)) { m->own.resize(static_cast<size_t>(m->i.cchBuffer > 0 ? m->i.cchBuffer : 8192)); m->i.pchBuffer = m->own.data(); m->i.cchBuffer = static_cast<LONG>(m->own.size()); }
    if (m->i.pchBuffer && !(m->memory() && !m->i.pIOProc)) { m->i.pchNext = m->i.pchEndRead = m->i.pchBuffer; m->i.pchEndWrite = flags & 3 ? m->i.pchBuffer + m->i.cchBuffer : m->i.pchBuffer; }
    return m->i.hmmio = files.add(m);
}
#define FILE_OF(h) auto m = files.get(h); if (!m) return static_cast<decltype(ret)>(MMSYSERR_INVALHANDLE)
HANDLE_MM mmioOpenA(char *n, mbi::io<MMIOINFO> i, DWORD f) { return open(n, i.to, f); }
HANDLE_MM mmioOpenW(WCHAR *n, mbi::io<MMIOINFO> i, DWORD f) { return open(n, i.to, f); }
MMRESULT mmioClose(HANDLE_MM h, UINT f) { MMRESULT ret; FILE_OF(h); ret = m->flush(); if (m->i.pIOProc) { LONG r = m->program(IOM_CLOSE, f, 0); if (r) ret = static_cast<MMRESULT>(r); } files.remove(h); return ret; }
LONG mmioRead(HANDLE_MM h, BYTE *to, LONG n) { auto m = files.get(h); return !m || !to || n < 0 ? -1 : m->read(to, n); }
LONG mmioWrite(HANDLE_MM h, const BYTE *from, LONG n) { auto m = files.get(h); return !m || !from || n < 0 ? -1 : m->write(from, n); }
LONG mmioSeek(HANDLE_MM h, LONG to, int32_t from) { auto m = files.get(h); return m ? m->seek(to, from) : -1; }
MMRESULT mmioGetInfo(HANDLE_MM h, mbi::out<MMIOINFO> i, UINT) { MMRESULT ret; FILE_OF(h); if (!i) return MMSYSERR_INVALPARAM; *i = m->i; return ret = NOERROR; }
MMRESULT mmioSetInfo(HANDLE_MM h, const MMIOINFO *i, UINT) { MMRESULT ret; FILE_OF(h); if (!i) return MMSYSERR_INVALPARAM; m->i.pchNext = i->pchNext; m->i.pchEndRead = i->pchEndRead; m->i.pchEndWrite = i->pchEndWrite; m->i.dwFlags |= i->dwFlags & MMIO_DIRTY; return ret = NOERROR; }
MMRESULT mmioAdvance(HANDLE_MM h, mbi::io<MMIOINFO> i, UINT f) {
    MMRESULT ret;
    FILE_OF(h);
    if (!m->i.pchBuffer) return UNBUFFERED;
    if (i) mmioSetInfo(h, i, 0);
    if (m->memory()) ret = f == 1 && m->grow() ? NOERROR : CANNOTREAD;
    else ret = m->turn(m->at(), f == 0);
    if (i) *i = m->i;
    return ret;
}
MMRESULT mmioFlush(HANDLE_MM h, UINT) { MMRESULT ret; FILE_OF(h); return ret = m->flush(); }
MMRESULT mmioSetBuffer(HANDLE_MM h, BYTE *b, LONG n, UINT) {
    MMRESULT ret;
    FILE_OF(h);
    LONG at = m->at();
    if ((ret = m->flush())) return ret;
    m->own.clear();
    if (!b && n > 0) { m->own.resize(static_cast<size_t>(n)); b = m->own.data(); }
    m->i.pchBuffer = m->i.pchNext = m->i.pchEndRead = b;
    m->i.pchEndWrite = b && m->i.dwFlags & 3 ? b + n : b;
    m->i.cchBuffer = n;
    m->i.lBufOffset = at;
    if (!b) m->seek_raw(at, 0);
    return NOERROR;
}
MMRESULT mmioDescend(HANDLE_MM h, MMCKINFO *c, const MMCKINFO *parent, UINT f) {
    MMRESULT ret;
    FILE_OF(h);
    if (!c) return MMSYSERR_INVALPARAM;
    DWORD id = c->ckid, type = c->fccType;
    if (f & 0x20) id = FOURCC_RIFF;         // MMIO_FINDRIFF
    if (f & 0x40) id = FOURCC_LIST;         // MMIO_FINDLIST
    LONG end = parent ? static_cast<LONG>(parent->dwDataOffset + parent->cksize) : 0x7FFFFFFF;
    for (;;) {
        LONG at = m->at();
        DWORD k[2];
        if (at + 8 > end || m->read(reinterpret_cast<BYTE *>(k), 8) != 8) return CHUNKNOTFOUND;
        *c = { k[0], k[1], 0, static_cast<DWORD>(at) + 8, 0 };
        if (k[0] == FOURCC_RIFF || k[0] == FOURCC_LIST) { if (m->read(reinterpret_cast<BYTE *>(&c->fccType), 4) != 4) return CHUNKNOTFOUND; }
        if (!(f & 0x70)) return ret = NOERROR;
        if (c->ckid == id && (!(f & 0x60) || c->fccType == type)) return NOERROR;
        if (m->seek(static_cast<LONG>(c->dwDataOffset + ((c->cksize + 1) & ~1u)), 0) < 0) return CANNOTSEEK;
    }
}
MMRESULT mmioAscend(HANDLE_MM h, MMCKINFO *c, UINT) {
    MMRESULT ret;
    FILE_OF(h);
    if (!c) return MMSYSERR_INVALPARAM;
    LONG at = m->at();
    if (c->dwFlags & MMIO_DIRTY) {          // it was made here: its size goes into its header, and it ends even
        DWORD n = static_cast<DWORD>(at) - c->dwDataOffset;
        if (n & 1) { BYTE zero = 0; if (m->write(&zero, 1) != 1) return CANNOTWRITE; at++; }
        if (n != c->cksize) { c->cksize = n; if (m->seek(static_cast<LONG>(c->dwDataOffset) - 4, 0) < 0 || m->write(reinterpret_cast<BYTE *>(&n), 4) != 4) return CANNOTWRITE; }
        c->dwFlags = 0;
        return ret = m->seek(at, 0) < 0 ? CANNOTSEEK : NOERROR;
    }
    return ret = m->seek(static_cast<LONG>(c->dwDataOffset + ((c->cksize + 1) & ~1u)), 0) < 0 ? CANNOTSEEK : NOERROR;
}
MMRESULT mmioCreateChunk(HANDLE_MM h, MMCKINFO *c, UINT f) {
    MMRESULT ret;
    FILE_OF(h);
    if (!c) return MMSYSERR_INVALPARAM;
    if (f & 0x20) c->ckid = FOURCC_RIFF;
    if (f & 0x40) c->ckid = FOURCC_LIST;
    DWORD k[3] = { c->ckid, c->cksize, c->fccType };
    LONG n = c->ckid == FOURCC_RIFF || c->ckid == FOURCC_LIST ? 12 : 8;
    c->dwDataOffset = static_cast<DWORD>(m->at()) + 8;
    c->dwFlags = MMIO_DIRTY;
    return ret = m->write(reinterpret_cast<BYTE *>(k), n) == n ? NOERROR : CANNOTWRITE;
}
template <class Text> DWORD fourcc(const Text *s, UINT f) { DWORD c = 0x20202020; for (int i = 0; s && i < 4 && s[i]; i++) reinterpret_cast<char *>(&c)[i] = static_cast<char>(f & 0x10 ? toupper(static_cast<int>(s[i]) & 0xFF) : s[i]); return c; }
uintptr_t mmioInstallIOProc(DWORD c, uintptr_t p, DWORD f) {
    std::lock_guard g(procs_lock);
    if (f & 0x10000) { procs[c] = p; return p; }                    // MMIO_INSTALLPROC
    auto i = procs.find(c);
    uintptr_t was = i == procs.end() ? 0 : i->second;
    if (f & 0x20000 && was) procs.erase(i);                         // MMIO_REMOVEPROC
    return was;
}
intptr_t mmioSendMessage(HANDLE_MM h, UINT msg, intptr_t a, intptr_t b) { auto m = files.get(h); return m && m->i.pIOProc ? m->program(msg, static_cast<uint64_t>(a), static_cast<uint64_t>(b)) : 0; }
template <class Text> MMRESULT rename_file(const Text *a, const Text *b, const MMIOINFO *, DWORD) { return a && b && !::rename(mac_path(text_of(a)).c_str(), mac_path(text_of(b)).c_str()) ? NOERROR : CANNOTOPEN; }

} // namespace

std::vector<mbi_export> mmio_exports() {
    return {
        MBI_EXPORT(mmioOpenA, mmioOpenA), MBI_EXPORT(mmioOpenW, mmioOpenW), MBI_EXPORT(mmioClose, mmioClose), MBI_EXPORT(mmioRead, mmioRead), MBI_EXPORT(mmioWrite, mmioWrite), MBI_EXPORT(mmioSeek, mmioSeek), MBI_EXPORT(mmioGetInfo, mmioGetInfo),
        MBI_EXPORT(mmioSetInfo, mmioSetInfo), MBI_EXPORT(mmioAdvance, mmioAdvance), MBI_EXPORT(mmioFlush, mmioFlush), MBI_EXPORT(mmioSetBuffer, mmioSetBuffer), MBI_EXPORT(mmioDescend, mmioDescend), MBI_EXPORT(mmioAscend, mmioAscend),
        MBI_EXPORT(mmioCreateChunk, mmioCreateChunk), MBI_EXPORT(mmioStringToFOURCCA, fourcc<char>), MBI_EXPORT(mmioStringToFOURCCW, fourcc<WCHAR>), MBI_EXPORT(mmioInstallIOProcA, mmioInstallIOProc), MBI_EXPORT(mmioInstallIOProcW, mmioInstallIOProc),
        MBI_EXPORT(mmioSendMessage, mmioSendMessage), MBI_EXPORT(mmioRenameA, rename_file<char>), MBI_EXPORT(mmioRenameW, rename_file<WCHAR>),
    };
}
