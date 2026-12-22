// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What a 32-bit program does, for `narrow.c`: each function puts numbers into `out`. It is compiled twice, for i686
// with no library, and for the Mac, whose numbers have to be the same.

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;

#ifdef __i386__
#define STDCALL __attribute__((stdcall))
#define FASTCALL __attribute__((fastcall))
#else
#define STDCALL
#define FASTCALL
#endif
#define APART __attribute__((noinline))

static u32 seed = 12345;
static u32 next(void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }

static u32 STDCALL APART three(u32 a, u16 b, u8 c) { return a * 3 + b - c; }
static u32 FASTCALL APART in_registers(u32 a, u32 b, u32 c) { return (a ^ b) + c; }
static u32 APART count(int n, ...) {
    __builtin_va_list list;
    u32 sum = 0;
    __builtin_va_start(list, n);
    while (n-- > 0) sum = sum * 31 + __builtin_va_arg(list, u32);
    __builtin_va_end(list);
    return sum;
}
static u32 APART depth(u32 n) { return n < 2 ? n : depth(n - 1) + depth(n - 2); }

static int APART order(const u32 *a, const u32 *b) { return *a < *b ? -1 : *a > *b; }
static void APART sort(u32 *v, int low, int high, int (*compare)(const u32 *, const u32 *)) {
    while (low < high) {
        u32 pivot = v[(low + high) / 2];
        int i = low, j = high;
        while (i <= j) {
            while (compare(&v[i], &pivot) < 0) i++;
            while (compare(&v[j], &pivot) > 0) j--;
            if (i <= j) { u32 t = v[i]; v[i++] = v[j]; v[j--] = t; }
        }
        sort(v, low, j, compare);
        low = i;
    }
}

static u32 APART which(u32 n) {
    switch (n % 9) {
    case 0: return 11; case 1: return n * 7; case 2: return n ^ 0x55; case 3: return n >> 3; case 4: return ~n;
    case 5: return n << 5; case 6: return n - 100; case 7: return n / 13; default: return n % 17;
    }
}

static u64 APART divided(u64 a, u64 b) {
    u64 q = 0, r = 0;
    for (int i = 63; i >= 0; i--) { r = r << 1 | (a >> i & 1); if (r >= b) { r -= b; q |= 1ull << i; } }
    return q ^ r << 7;
}

static u8 bytes[600], copy[600];
static u32 numbers[300];
static double a[12][12], b[12][12], c[12][12];

static double APART root(double x) {
    double y = x > 1 ? x / 2 : 1;
    for (int i = 0; i < 30; i++) y = (y + x / y) / 2;
    return y;
}

static void put_double(u32 **out, double x) {
    union { double d; u32 u[2]; } it = {x};
    *(*out)++ = it.u[0];
    *(*out)++ = it.u[1];
}

u32 entry(u32 *out) {
    u32 *first = out;
    seed = 12345;
    for (int i = 0; i < 300; i++) numbers[i] = next();
    sort(numbers, 0, 299, order);
    u32 sum = 0;
    for (int i = 0; i < 300; i++) sum = sum * 33 + numbers[i] + which(numbers[i]);
    *out++ = sum;
    // Compilers differ in which argument they work out first.
    u32 p = next(), q = next(), r = next();
    *out++ = three(p, (u16)q, (u8)r);
    *out++ = in_registers(p, q, r);
    *out++ = count(5, p, 2, q, 4, r);
    *out++ = depth(17);
    // Bytes and halves, copies and checksums.
    for (int i = 0; i < 600; i++) bytes[i] = (u8)next();
    for (int i = 0; i < 600; i++) copy[i] = bytes[599 - i];
    u32 crc = ~0u;
    for (int i = 0; i < 600; i++) { crc ^= copy[i]; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); }
    *out++ = crc;
    __builtin_memcpy(copy + 3, bytes + 100, 256);
    u16 folded = 0;
    for (int i = 0; i < 598; i += 2) folded = (u16)(folded * 5 + *(u16 *)(copy + i));
    *out++ = folded;
    // 64 bits in two registers.
    u64 x = 0x123456789ABCDEFull;
    for (int i = 0; i < 50; i++) { x = x * 6364136223846793005ull + next(); x ^= x >> (i % 40); x -= (u64)next() << 20; }
    *out++ = (u32)x;
    *out++ = (u32)(x >> 32);
    x = divided(x, 1000003);
    *out++ = (u32)x;
    *out++ = (u32)(x >> 32);
    *out++ = (u32)((i64)x < 0) + (u32)(x > 0x8000000000ull);
    int n = (int)next() - 5000000;
    *out++ = (u32)(n / 7 + n % 1000 + (n >> 4));
    // Real numbers.
    for (int i = 0; i < 12; i++) for (int j = 0; j < 12; j++) {
        a[i][j] = (double)(int)(next() % 2000) / 7 - 100;
        b[i][j] = (double)(int)(next() % 2000) * 0.013;
    }
    for (int i = 0; i < 12; i++) for (int j = 0; j < 12; j++) {
        double s = 0;
        for (int k = 0; k < 12; k++) s += a[i][k] * b[k][j];
        c[i][j] = s;
    }
    double t = 0;
    for (int i = 0; i < 12; i++) for (int j = 0; j < 12; j++) t += c[i][j] * (i - j);
    put_double(&out, t);
    put_double(&out, root(2) + root(12345.678) - root(0.001));
    // x87 rounds to a float only as it stores one.
    volatile float f = 0;
    for (int i = 0; i < 100; i++) { volatile float g = (float)c[i / 12][i % 12]; f = f * 0.5f + g; }
    put_double(&out, f);
    *out++ = (u32)(int)t;
    *out++ = (u32)(c[1][2] < c[2][1]) | (u32)(c[3][4] >= c[4][3]) << 1 | (u32)(c[5][5] == c[5][5]) << 2;
    return (u32)(out - first);
}
