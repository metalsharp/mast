// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "windows.hpp"
#include <cstdarg>
#include <cstdio>
#include <mutex>

const mbi_host *host;

void say(mbi_log_level level, const char *format, ...) {
    if (!host->log_wanted(level)) return;
    char text[1024];
    va_list v;
    va_start(v, format);
    vsnprintf(text, sizeof text, format, v);
    va_end(v);
    host->log(level, text);
}

mbi_addr program_function(const char *module, const char *name) { return host->program_export(module, name); }

void *task_memory(size_t size) {
    static mbi_addr allocate;
    static std::once_flag once;
    std::call_once(once, [] { allocate = program_function("ole32.dll", "CoTaskMemAlloc"); });
    if (!allocate) return nullptr;
    uint64_t arguments[] = { size };
    return reinterpret_cast<void *>(host->call_program(allocate, "pZ", arguments));
}
WCHAR *task_text(const std::u16string &text) {
    size_t size = (text.size() + 1) * 2;
    void *at = task_memory(size);
    if (at) memcpy(at, text.c_str(), size);
    return static_cast<WCHAR *>(at);
}

std::u16string widen(const std::string &t) {
    std::u16string out;
    for (size_t i = 0; i < t.size();) {
        auto c = static_cast<uint8_t>(t[i]);
        int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        uint32_t u = more == 0 ? c : more == 1 ? c & 0x1F : more == 2 ? c & 0x0F : c & 7;
        for (i++; more && i < t.size(); more--, i++) u = u << 6 | (static_cast<uint8_t>(t[i]) & 0x3F);
        if (u >= 0x10000) { u -= 0x10000; out += static_cast<char16_t>(0xD800 + (u >> 10)); out += static_cast<char16_t>(0xDC00 + (u & 0x3FF)); }
        else out += static_cast<char16_t>(u);
    }
    return out;
}
std::string narrow(const WCHAR *t) {
    std::string out;
    if (!t) return out;
    for (; *t; t++) {
        uint32_t u = *t;
        if (u >= 0xD800 && u < 0xDC00 && t[1] >= 0xDC00 && t[1] < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (t[1] - 0xDC00u); t++; }
        if (u < 0x80) out += static_cast<char>(u);
        else if (u < 0x800) { out += static_cast<char>(0xC0 | u >> 6); out += static_cast<char>(0x80 | (u & 63)); }
        else if (u < 0x10000) { out += static_cast<char>(0xE0 | u >> 12); out += static_cast<char>(0x80 | (u >> 6 & 63)); out += static_cast<char>(0x80 | (u & 63)); }
        else { out += static_cast<char>(0xF0 | u >> 18); out += static_cast<char>(0x80 | (u >> 12 & 63)); out += static_cast<char>(0x80 | (u >> 6 & 63)); out += static_cast<char>(0x80 | (u & 63)); }
    }
    return out;
}
