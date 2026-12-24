// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// C++ exceptions as MinGW's compilers make them: their own personality, on RtlUnwindEx and Windows' unwind data.
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

static int alive;
struct Counted { int v; Counted(int v) : v(v) { alive++; } Counted(const Counted &o) : v(o.v) { alive++; } ~Counted() { alive--; } };
static int failed, passed;
#define CHECK(what) do { if (what) passed++; else { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

__attribute__((noinline)) static double deep(int n, double x) {
    Counted c(n);
    double kept = x * 1.5;
    if (!n) throw std::runtime_error("the bottom");
    double r = deep(n - 1, kept);
    return r + kept + c.v;
}
__attribute__((noinline)) static int again(int n) {
    try { deep(n, 1); } catch (std::exception &e) { Counted c(1); throw std::string(e.what()) + "!"; }
    return 0;
}
static int order(const void *a, const void *b) { throw 42; }

int main() {
    double kept = 2.25;
    int sum = 0;
    for (int i = 0; i < 50; i++) {
        try { deep(i, kept); } catch (std::runtime_error &e) { sum += e.what()[0] == 't'; }
        CHECK(alive == 0);
    }
    CHECK(sum == 50 && kept == 2.25);
    try { again(5); CHECK(0); } catch (std::string &s) { CHECK(s == "the bottom!"); }
    CHECK(alive == 0);
    try { try { throw 1; } catch (int) { throw; } } catch (int n) { CHECK(n == 1); }
    try { std::vector<int>().at(3); CHECK(0); } catch (std::out_of_range &) { CHECK(1); }
    // Through a function of the C library's.
    int a[4] = { 4, 3, 2, 1 };
    try { qsort(a, 4, sizeof *a, order); CHECK(0); } catch (int n) { CHECK(n == 42); }
    int seen = 0;
    std::thread t([&] { try { deep(3, 1); } catch (...) { seen = 7; } });
    t.join();
    CHECK(seen == 7);
    printf("%d checks passed, %d failed\n", passed, failed);
    return failed != 0;
}
