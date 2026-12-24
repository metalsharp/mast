// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The threads of asynchronous functions, and what the program is given or called with.
#include <deque>
#include <pthread.h>
#include "handles.hpp"

namespace net {

static std::mutex work_lock;
static std::condition_variable work_came;
static std::deque<std::function<void()>> &work() { static auto *w = new std::deque<std::function<void()>>; return *w; }
static size_t idle;
static std::atomic<bool> leaving;

static void *thread(void *) {
    pthread_setname_np("mast.net");
    std::unique_lock g(work_lock);
    for (;;) {
        if (work().empty()) {
            idle++;
            bool came = work_came.wait_for(g, std::chrono::seconds(15), [] { return !work().empty(); });
            idle--;
            if (!came) break;
        }
        auto what = std::move(work().front());
        work().pop_front();
        g.unlock();
        what();
        what = nullptr;
        g.lock();
    }
    g.unlock();
    host->thread_detach();
    return nullptr;
}
void run(std::function<void()> what) {
    std::lock_guard g(work_lock);
    work().push_back(std::move(what));
    if (idle >= work().size()) { work_came.notify_one(); return; }
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, 1 << 20);
    pthread_t t;
    if (pthread_create(&t, &a, thread, nullptr)) say(MBI_LOG_ERROR, "net: no thread");
    pthread_attr_destroy(&a);
}
void leave_program() { leaving = true; }

void call_status(uint64_t callback, uint64_t id, uint64_t context, DWORD status, const void *info, DWORD n, DWORD size) {
    if (!callback || leaving) return;
    // What a 32-bit program can't reach is lent to it. A buffer of its own it gets as it gave it.
    if (host->narrow && reinterpret_cast<uint64_t>(info) >> 32) {
        uint64_t v[] = { id, context, status, reinterpret_cast<uint64_t>(info), n, };
        char types[40];
        snprintf(types, sizeof types, "vkZI{in:u8*=%u}I", size);
        host->call_program(callback, types, v);
        return;
    }
    uint64_t v[] = { id, context, status, reinterpret_cast<uint64_t>(info), n };
    host->call_program(callback, "vkZIpI", v);
}
void lend_status(uint64_t callback, uint64_t id, uint64_t context, DWORD status, const void *info, DWORD n, DWORD size) {
    if (!callback || leaving) return;
    if (!info) { call_status(callback, id, context, status, nullptr, n, size); return; }
    constexpr DWORD BEHIND = 256;
    std::vector<uint8_t> copy(size + BEHIND);
    memcpy(copy.data(), info, size);
    call_status(callback, id, context, status, copy.data(), n, size + BEHIND);
}
void *program_memory(size_t n) {
    static const mbi_addr f = program_function("kernel32.dll", "GlobalAlloc");
    uint64_t v[] = { 0x40, n };                                 // GPTR
    return f ? reinterpret_cast<void *>(host->call_program(f, "pIZ", v)) : nullptr;
}
void free_program_memory(void *p) {
    static const mbi_addr f = program_function("kernel32.dll", "GlobalFree");
    uint64_t v[] = { reinterpret_cast<uint64_t>(p) };
    if (f && p) host->call_program(f, "pp", v);
}
uint64_t certificate_context(const std::string &der) {
    static const mbi_addr f = program_function("crypt32.dll", "CertCreateCertificateContext");
    uint64_t v[] = { 1, reinterpret_cast<uint64_t>(der.data()), der.size() };   // X509_ASN_ENCODING
    return f && !der.empty() ? host->call_program(f, "pI{in:u8*2}I", v) : 0;
}
// The private key is one of ncrypt.dll's, which gives the Mac's by a property that only Mast has.
ClientCertificate client_certificate(const void *context) {
    static const mbi_addr key_of = program_function("crypt32.dll", "CryptAcquireCertificatePrivateKey"), property = program_function("ncrypt.dll", "NCryptGetProperty"),
        above = program_function("crypt32.dll", "CertGetIssuerCertificateFromStore"), let_go = program_function("crypt32.dll", "CertFreeCertificateContext");
    // CERT_CONTEXT: the encoding, the bytes, their size, the facts and the store.
    auto der = [](const void *c) { DWORD n; memcpy(&n, static_cast<const char *>(c) + 2 * pointer_size(), 4); return std::string(reinterpret_cast<const char *>(get_pointer(c, 1)), n); };
    std::vector<std::string> chain{ der(context) };
    auto *room = static_cast<uint8_t *>(program_memory(32));
    if (!room || !key_of || !property || !above || !let_go) return { nullptr, "", false, true };
    uint64_t r = reinterpret_cast<uint64_t>(room), mac = 0, c = reinterpret_cast<uint64_t>(context);
    uint64_t v[] = { c, 0x40000, 0, r, r + 8, r + 12 };         // CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG
    if (host->call_program(key_of, "ipIpppp", v)) {
        uint64_t w[] = { get_pointer(room), reinterpret_cast<uint64_t>(u"Mast SecKey"), r + 16, 8, r + 24, 0 };
        if (!static_cast<DWORD>(host->call_program(property, "izWpIpI", w))) memcpy(&mac, room + 16, 8);
    }
    for (uint64_t now = c; chain.size() < 8;) {
        memset(room, 0, 4);
        uint64_t w[] = { get_pointer(reinterpret_cast<const void *>(now), 4), now, 0, r };
        uint64_t next = w[0] ? host->call_program(above, "pzppp", w) : 0;
        if (now != c) host->call_program(let_go, "ip", &now);
        if (!(now = next)) break;
        chain.push_back(der(reinterpret_cast<const void *>(now)));
    }
    free_program_memory(room);
    return client_certificate(chain, reinterpret_cast<void *>(mac));
}

} // namespace net
