// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the test programs have in common: checks, and the server's ports.
#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

inline std::atomic<int> failures, checks;
inline void check(bool good, int line, const char *what) { checks++; if (!good) { failures++; printf("  line %d: %s (error %lu)\n", line, what, GetLastError()); fflush(stdout); } }
inline void is_number(long long a, long long b, int line, const char *what) { checks++; if (a != b) { failures++; printf("  line %d: %s is %lld and not %lld\n", line, what, a, b); fflush(stdout); } }
inline void is_text(const std::string &a, const std::string &b, int line, const char *what) { checks++; if (a != b) { failures++; printf("  line %d: %s is \"%.600s\" and not \"%.600s\"\n", line, what, a.c_str(), b.c_str()); fflush(stdout); } }
#define CHECK(x) check(!!(x), __LINE__, #x)
#define IS(a, b) is_number((long long)(a), (long long)(b), __LINE__, #a)
#define SAYS(a, b) is_text(a, b, __LINE__, #a)
// A call that fails, and with what.
#define FAILS(x, e) do { SetLastError(12345); bool r_ = !!(x); DWORD e_ = GetLastError(); check(!r_, __LINE__, #x " succeeds"); is_number(e_, e, __LINE__, "the error of " #x); } while (0)

inline std::map<std::string, int> ports;
inline bool read_ports(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char name[32]; int port;
    while (fscanf(f, "%31s %d", name, &port) == 2) ports[name] = port;
    fclose(f);
    return true;
}
inline std::string narrow(const wchar_t *t) { std::string s; for (; t && *t; t++) s += (char)*t; return s; }
inline std::wstring widen(const std::string &t) { return std::wstring(t.begin(), t.end()); }
inline bool has(const std::string &a, const std::string &b) { return a.find(b) != std::string::npos; }
inline std::string url(const char *server, const std::string &path) { return (!strcmp(server, "http") ? "http://127.0.0.1:" : "https://127.0.0.1:") + std::to_string(ports[server]) + path; }
inline unsigned char big_byte(uint64_t i) { return (unsigned char)(i * 7 + i / 251); }

// The certificate with a private key that certificates.sh put in a file.
inline PCCERT_CONTEXT own_certificate(const std::string &name) {
    FILE *f = fopen(("server/" + name + ".pfx").c_str(), "rb");
    CHECK(f);
    if (!f) return nullptr;
    static char b[16384];
    CRYPT_DATA_BLOB all = { (DWORD)fread(b, 1, sizeof b, f), (BYTE *)b };
    fclose(f);
    HCERTSTORE s = PFXImportCertStore(&all, L"test", CRYPT_USER_KEYSET);
    CHECK(s);
    PCCERT_CONTEXT c = nullptr;
    DWORD kind;
    BOOL mine;
    HCRYPTPROV_OR_NCRYPT_KEY_HANDLE key;
    while (s && (c = CertEnumCertificatesInStore(s, c)) && !CryptAcquireCertificatePrivateKey(c, CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG, nullptr, &key, &kind, &mine)) {}
    CHECK(c);
    return c;                               // its store stays open, for the authority below the root is there
}

struct Test { const char *name; void (*run)(); };
inline int run_tests(const Test *tests, size_t n, int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3 || !read_ports(argv[2])) { printf("usage: program TEST|all PORTS\n"); return 2; }
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        if (strcmp(argv[1], "all") && strcmp(argv[1], tests[i].name)) continue;
        any = true;
        int before = failures;
        DWORD t = GetTickCount();
        tests[i].run();
        printf("%s: %s, %lu ms\n", tests[i].name, failures == before ? "ok" : "FAILED", GetTickCount() - t);
    }
    printf("done, %d checks, %d failed\n", (int)checks, (int)failures);
    return !any || failures ? 1 : 0;
}
