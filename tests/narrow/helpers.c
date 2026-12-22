// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What 32-bit programs' compilers call beside the API: whole numbers of 64 bits, real numbers to whole ones, the mathematics with
// arguments in the processor's registers. A 64-bit program does the same itself and prints the same.
#include <windows.h>

static HANDLE out;
static void say(const char *format, ...) {
    char text[512];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
typedef long long wide;
typedef unsigned long long uwide;
static DWORD sum;
static void add(uwide v) { sum = (sum << 5 | sum >> 27) ^ (DWORD)v; sum = sum * 31 + (DWORD)(v >> 32); }

#ifdef __i386__
static FARPROC of(const char *name) {
    FARPROC f = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), name);
    if (!f) f = GetProcAddress(LoadLibraryW(L"msvcrt.dll"), name);
    if (!f) say("no %s\r\n", name);
    return f;
}
typedef uwide(__stdcall *Two)(uwide, uwide);
#define TWO(name) static uwide name(uwide a, uwide b) { static Two f; if (!f) f = (Two)of("_" #name); return f(a, b); }
TWO(allmul) TWO(alldiv) TWO(allrem) TWO(aulldiv) TWO(aullrem)
// The quotient in edx:eax, the rest in ebx:ecx.
static uwide both(FARPROC f, uwide a, uwide b, uwide *rest) {
    DWORD low, high, l, h;
    __asm__ volatile("pushl %%ebx\n\tpushl 4(%%edx)\n\tpushl (%%edx)\n\tpushl 4(%%ecx)\n\tpushl (%%ecx)\n\tcall *%%esi\n\tmovl %%ebx, %%edi\n\tpopl %%ebx"
                     : "=a"(low), "=d"(high), "=c"(l), "=D"(h), "+S"(f) : "1"(&b), "2"(&a), "m"(a), "m"(b) : "memory", "cc");
    *rest = (uwide)h << 32 | l;
    return (uwide)high << 32 | low;
}
static uwide alldvrm(uwide a, uwide b, uwide *rest) { return both(of("_alldvrm"), a, b, rest); }
static uwide aulldvrm(uwide a, uwide b, uwide *rest) { return both(of("_aulldvrm"), a, b, rest); }
static uwide moved(FARPROC f, uwide a, int n) {
    DWORD low = (DWORD)a, high = (DWORD)(a >> 32);
    __asm__ volatile("call *%2" : "+a"(low), "+d"(high) : "r"(f), "c"(n) : "cc");
    return (uwide)high << 32 | low;
}
static uwide allshl(uwide a, int n) { return moved(of("_allshl"), a, n); }
static uwide allshr(uwide a, int n) { return moved(of("_allshr"), a, n); }
static uwide aullshr(uwide a, int n) { return moved(of("_aullshr"), a, n); }
static uwide ftol(const char *name, double v) {
    DWORD low, high;
    FARPROC f = of(name);
    __asm__ volatile("fldl %2\n\tcall *%3" : "=a"(low), "=d"(high) : "m"(v), "r"(f) : "ecx", "cc", "st");
    return (uwide)high << 32 | low;
}
static double one(const char *name, double v) {
    char text[32];
    FARPROC f;
    double r;
    wsprintfA(text, "_CI%s", name);
    f = of(text);
    __asm__ volatile("fldl %1\n\tcall *%2\n\tfstpl %0" : "=m"(r) : "m"(v), "r"(f) : "eax", "ecx", "edx", "cc", "memory");
    return r;
}
static double pair(const char *name, double x, double y) {
    char text[32];
    FARPROC f;
    double r;
    wsprintfA(text, "_CI%s", name);
    f = of(text);
    __asm__ volatile("fldl %1\n\tfldl %2\n\tcall *%3\n\tfstpl %0" : "=m"(r) : "m"(x), "m"(y), "r"(f) : "eax", "ecx", "edx", "cc", "memory");
    return r;
}
static double vector(const char *name, double x, double y) {
    char text[48];
    FARPROC f;
    double r;
    wsprintfA(text, "_libm_sse2_%s_precise", name);
    f = of(text);
    __asm__ volatile("movsd %1, %%xmm0\n\tmovsd %2, %%xmm1\n\tcall *%3\n\tmovsd %%xmm0, %0" : "=m"(r) : "m"(x), "m"(y), "r"(f) : "eax", "ecx", "edx", "cc", "memory");
    return r;
}
#else
static uwide allmul(uwide a, uwide b) { return a * b; }
static uwide alldiv(uwide a, uwide b) { return (uwide)((wide)a / (wide)b); }
static uwide allrem(uwide a, uwide b) { return (uwide)((wide)a % (wide)b); }
static uwide aulldiv(uwide a, uwide b) { return a / b; }
static uwide aullrem(uwide a, uwide b) { return a % b; }
static uwide alldvrm(uwide a, uwide b, uwide *rest) { *rest = allrem(a, b); return alldiv(a, b); }
static uwide aulldvrm(uwide a, uwide b, uwide *rest) { *rest = a % b; return a / b; }
static uwide allshl(uwide a, int n) { return n > 63 ? 0 : a << n; }
static uwide allshr(uwide a, int n) { return (uwide)((wide)a >> (n > 63 ? 63 : n)); }
static uwide aullshr(uwide a, int n) { return n > 63 ? 0 : a >> n; }
static uwide ftol(const char *name, double v) { (void)name; return (uwide)(wide)v; }
static double plain(const char *name, double x, double y) {
    double (*f)(double, double) = (void *)GetProcAddress(LoadLibraryW(L"msvcrt.dll"), name);
    return f(x, y);
}
static double one(const char *name, double v) { return plain(name, v, 0); }
static double pair(const char *name, double x, double y) { return plain(name, x, y); }
static double vector(const char *name, double x, double y) { return plain(name, x, y); }
#endif

static void show(const char *what, double v) {
    union { double v; DWORD half[2]; } u = {v};
    say("%s %08X%08X\r\n", what, u.half[1], u.half[0]);
}

void start(void) {
    static const uwide some[] = {1, 2, 3, 7, 10, 255, 65536, 1000000007, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x100000000, 0x100000001, 0x123456789ABCDEF0,
                                 0x7FFFFFFFFFFFFFFF, 0x8000000000000001, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFF9, 0xFFFFFFFF00000000, 0xFEDCBA9876543210};
    enum { MOST = sizeof some / sizeof *some };
    out = GetStdHandle(STD_OUTPUT_HANDLE);
#define EACH(name, expression) do { sum = 0; for (int i = 0; i < MOST; i++) for (int j = 0; j < MOST; j++) { uwide a = some[i], b = some[j], rest = 0; add(expression); add(rest); } say(name " %08X\r\n", sum); } while (0)
    EACH("allmul", allmul(a, b));
    EACH("alldiv", alldiv(a, b));
    EACH("allrem", allrem(a, b));
    EACH("aulldiv", aulldiv(a, b));
    EACH("aullrem", aullrem(a, b));
    EACH("alldvrm", alldvrm(a, b, &rest));
    EACH("aulldvrm", aulldvrm(a, b, &rest));
#define SHIFTS(name) do { sum = 0; for (int i = 0; i < MOST; i++) for (int n = 0; n < 70; n += i % 3 + 1) add(name(some[i], n)); say(#name " %08X\r\n", sum); } while (0)
    SHIFTS(allshl);
    SHIFTS(allshr);
    SHIFTS(aullshr);
    static const double reals[] = {0, 0.5, -0.5, 1.999, -1.999, 2147483648.5, -4294967296.75, 1e15, -9e18};
    static const char *const names[] = {"_ftol", "_ftol2", "_ftol2_sse"};
    for (int k = 0; k < 3; k++) {
        sum = 0;
        for (int i = 0; i < 9; i++) add(ftol(names[k], reals[i]));
        say("%s %08X\r\n", names[k] + 1, sum);
    }
    show("sin", one("sin", 0.7));
    show("cos", one("cos", 0.7));
    show("tan", one("tan", 0.7));
    show("sqrt", one("sqrt", 2));
    show("exp", one("exp", 1.5));
    show("log", one("log", 10));
    show("log10", one("log10", 1000));
    show("atan", one("atan", 3));
    show("atan2", pair("atan2", 1, -2));
    show("pow", pair("pow", 2, 0.5));
    show("fmod", pair("fmod", 10.25, 3));
    show("vector sin", vector("sin", 0.7, 0));
    show("vector exp", vector("exp", 1.5, 0));
    show("vector pow", vector("pow", 3, 4.5));
    ExitProcess(0);
}
