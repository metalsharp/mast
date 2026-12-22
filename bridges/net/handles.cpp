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

void call_status(uint64_t callback, uint64_t id, uint64_t context, DWORD status, const void *info, DWORD n) {
    if (!callback || leaving) return;
    uint64_t v[] = { id, context, status, reinterpret_cast<uint64_t>(info), n };
    host->call_program(callback, "vLLIpI", v);
}
void *program_memory(size_t n) {
    static const mbi_addr f = program_function("kernel32.dll", "GlobalAlloc");
    uint64_t v[] = { 0x40, n };                                 // GPTR
    return f ? reinterpret_cast<void *>(host->call_program(f, "LIL", v)) : nullptr;
}
uint64_t certificate_context(const std::string &der) {
    static const mbi_addr f = program_function("crypt32.dll", "CertCreateCertificateContext");
    uint64_t v[] = { 1, reinterpret_cast<uint64_t>(der.data()), der.size() };   // X509_ASN_ENCODING
    return f && !der.empty() ? host->call_program(f, "LIpI", v) : 0;
}

} // namespace net
