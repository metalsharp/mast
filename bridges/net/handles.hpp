// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// HINTERNETs, and the threads on which asynchronous functions run.
#pragma once
#include <cstring>
#include "net.hpp"

namespace net {

// The object of a handle. A function uses it between `enter` and `leave`; a closed one can't be entered. `gone` is
// called once, after the handle was closed and the last function left: nothing is told of the handle after that.
class Handle : public std::enable_shared_from_this<Handle> {
public:
    uint64_t id = 0;
    std::shared_ptr<Handle> parent;
    std::mutex lock;                                            // of what the program may set while an operation runs
    std::atomic<uint64_t> callback{0}, context{0};
    virtual ~Handle() = default;
    virtual void stop() {}
    virtual void gone() {}
    bool enter() { std::lock_guard g(count); if (closed) return false; uses++; return true; }
    void leave() { { std::lock_guard g(count); if (--uses || !closed || told) return; told = true; } gone(); }
    void close() {
        bool now;
        { std::lock_guard g(count); if (closed) return; closed = true; now = !uses; told = now; }
        stop();
        if (now) gone();
    }
    bool is_closed() { std::lock_guard g(count); return closed; }
private:
    std::mutex count;
    int uses = 0;
    bool closed = false, told = false;
};
template <class T> class Use {
    std::shared_ptr<T> h;
public:
    Use() = default;
    explicit Use(std::shared_ptr<T> t) { if (t && t->enter()) h = std::move(t); }
    Use(const Use &) = delete;
    Use(Use &&o) noexcept : h(std::move(o.h)) {}
    Use &operator=(Use &&o) noexcept { if (h) h->leave(); h = std::move(o.h); return *this; }
    ~Use() { if (h) h->leave(); }
    T *operator->() const { return h.get(); }
    T &operator*() const { return *h; }
    explicit operator bool() const { return h != nullptr; }
    const std::shared_ptr<T> &shared() const { return h; }
};
class Table {
    std::mutex lock;
    std::map<uint64_t, std::shared_ptr<Handle>> all;
    uint64_t next;
public:
    explicit Table(uint64_t first) : next(first) {}
    uint64_t add(const std::shared_ptr<Handle> &h) { std::lock_guard g(lock); next += 4; h->id = next; all[next] = h; return next; }
    std::shared_ptr<Handle> get(uint64_t id) { std::lock_guard g(lock); auto i = all.find(id); return i == all.end() ? nullptr : i->second; }
    std::shared_ptr<Handle> take(uint64_t id) { std::lock_guard g(lock); auto i = all.find(id); if (i == all.end()) return nullptr; auto h = i->second; all.erase(i); return h; }
    std::vector<uint64_t> children(const Handle *of) { std::lock_guard g(lock); std::vector<uint64_t> v; for (auto &[id, h] : all) if (h->parent.get() == of) v.push_back(id); return v; }
    // The object of a type; `error` says why there is none.
    template <class T> Use<T> use(uint64_t id, DWORD &error) {
        auto h = get(id);
        error = h ? static_cast<DWORD>(WRONG_TYPE) : BAD_HANDLE;
        Use<T> u(std::dynamic_pointer_cast<T>(h));
        if (u) error = OK; else if (h && std::dynamic_pointer_cast<T>(h)) error = BAD_HANDLE;
        return u;
    }
};

// Runs something on a thread of its own, which later serves others.
void run(std::function<void()> what);
// Ends all calls into the program, as the process ends.
void leave_program();
// `n` is what the program is told of the size of `info`, which is so many bytes.
void call_status(uint64_t callback, uint64_t id, uint64_t context, DWORD status, const void *info, DWORD n, DWORD size);
// The same with something of Mast's own, which the program gets a copy of, with room behind it: a program was seen to write 12 bytes behind
// the four that it gets with REQUEST_SENT, and in the place of a variable of Mast's that is a return address.
void lend_status(uint64_t callback, uint64_t id, uint64_t context, DWORD status, const void *info, DWORD n, DWORD size);

// What a program has with pointers in it, where only its size says what it is: options, and what a callback is told.
constexpr DWORD POINTER = 8;
inline DWORD pointer_size() { return host->narrow ? 4 : POINTER; }
inline uint64_t get_pointer(const void *from, size_t index = 0) { uint64_t v = 0; memcpy(&v, static_cast<const uint8_t *>(from) + index * pointer_size(), pointer_size()); return v; }
inline void put_pointer(uint64_t v, void *to) { memcpy(to, &v, pointer_size()); }
// The structure's size in this program; `narrow` is that in a 32-bit one.
template <class T> DWORD size_in_program(DWORD narrow) { return host->narrow ? narrow : static_cast<DWORD>(sizeof(T)); }
template <class T> void put_structures(const T *from, void *to, size_t n = 1) { if (host->narrow) host->structures_to_program(mbi::structure_name<T>, from, reinterpret_cast<mbi_addr>(to), n); else memcpy(to, from, n * sizeof(T)); }

// Memory that the program frees with GlobalFree or LocalFree, which are one.
void *program_memory(size_t n);
void free_program_memory(void *p);
template <class C> C *program_text(const std::string &t) {
    auto w = as<C>(t);
    auto *p = static_cast<C *>(program_memory((w.size() + 1) * sizeof(C)));
    if (p) memcpy(p, w.c_str(), (w.size() + 1) * sizeof(C));
    return p;
}
uint64_t certificate_context(const std::string &der);           // a PCCERT_CONTEXT of crypt32.dll, or 0

// What INTERNET_OPTION_CLIENT_CERT_CONTEXT and WinHTTP's own take: a PCCERT_CONTEXT whose private key is in Mast's stores.
ClientCertificate client_certificate(const void *context);

std::vector<mbi_export> wininet_exports();
std::vector<mbi_export> cache_exports();
std::vector<mbi_export> winhttp_exports();
std::vector<mbi_structure> wininet_structures();
std::vector<mbi_structure> winhttp_structures();
bool of_wininet(uint64_t handle);

} // namespace net
