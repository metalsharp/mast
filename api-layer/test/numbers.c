// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Compares what the arm64 backend made of `numbers` with the same in C.

#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint64_t u64;
typedef int64_t i64;
typedef unsigned __int128 u128;

static u64 rol(u64 a, unsigned n) { return n ? a << n | a >> (64 - n) : a; }
static u64 fib(u64 n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

#define EACH(X) \
  X(add, a + b) X(sub, a - b) X(mul, a * b) X(div, a / b) X(rem, a % b) \
  X(div_i64, (u64)((i64)a / (i64)b)) \
  X(rem_i32, (uint32_t)((int32_t)a % (int32_t)b)) \
  X(mul_high, (u64)((u128)a * b >> 64)) \
  X(wide_add_high, (u64)(((u128)a + b) >> 64)) \
  X(wide_div, (u64)((((u128)a << 37) | b) / (((u128)b << 13) | 5))) \
  X(wide_rem, (u64)((((u128)a << 37) | b) % (((u128)b << 13) | 5))) \
  X(and_or_xor, ((a & b) | (a ^ 0x00FF00FF00FF00FF)) ^ ~b) \
  X(shifts, (a << b % 64) ^ (a >> b % 64)) \
  X(shift_i64, (u64)((i64)a >> (b & 63))) \
  X(shift_u8, (uint8_t)((uint8_t)a << (b & 7)) ^ ((uint8_t)a >> (b & 7))) \
  X(rotate, rol(a, b % 64)) \
  X(bits, (a ? __builtin_clzll(a) : 64) | (u64)(b ? __builtin_ctzll(b) : 64) << 8 | (u64)__builtin_popcountll(a) << 16) \
  X(narrow, (u64)(uint8_t)a + (u64)(i64)(int8_t)a + (uint16_t)b + (u64)(i64)(int32_t)b) \
  X(compare_u64, (a < b) | (a <= b) << 1 | (a == b) << 2 | (a > b) << 3) \
  X(compare_i64, ((i64)a < (i64)b) | ((i64)a <= (i64)b) << 1 | (a != b) << 2 | ((i64)a >= (i64)b) << 3) \
  X(checked, a + b < a ? 0xBAD : a + b) \
  X(choose, a % 7 == 0 ? b : a % 7 < 3 ? a : a % 7 == 3 ? a ^ b : a % 7 == 4 ? 0x123456789ABCDEF0 : b * 3) \
  X(loops, loops(a, b)) X(recursion, fib(a % 16) ^ b) \
  X(many_arguments, ((((a - b) * (a ^ 1) - (b ^ 2)) * (a ^ 3) - (b ^ 4)) * (a ^ 5) - (b ^ 6)) * (a ^ 7)) \
  X(arrays, arrays(a, b)) \
  X(f64_add, same(f(a) + f(b))) X(f64_sub, same(f(a) - f(b))) X(f64_mul, same(f(a) * f(b))) \
  X(f64_div, same(f(a) / f(b))) X(f64_sqrt, same(sqrt(f(a ^ (b & 1))))) \
  X(f64_fused, same(fma(f(a), f(b), f(a ^ b)))) X(f64_negate, same(-f(a ^ (b & 1)))) \
  X(f64_compare, (f(a) < f(b)) | (f(a) <= f(b)) << 1 | (f(a) == f(b)) << 2 | (f(a) > f(b)) << 3 \
    | (f(a) >= f(b)) << 4 | (f(a) != f(b)) << 5) \
  X(f64_to_i64, (u64)to_i64(f(a ^ (b & 1)))) X(f64_to_u32, to_u32(f(a ^ (b & 1)))) \
  X(i64_to_f64, same((double)(i64)(a + b))) \
  X(f32_fused, same32(fmaf(g(a), g(b), g(a ^ b)))) X(f32_sqrt, same32(sqrtf(g(a ^ (b & 1))))) \
  X(f32_to_i32, (uint32_t)to_i32(g(a ^ (b & 1)))) X(u64_to_f32, same32((float)(a + b))) \
  X(f64_to_f32, same32((float)f(a ^ (b & 1)))) X(f32_to_f64, same((double)g(a ^ (b & 1))))

static double f(u64 bits) { double x; memcpy(&x, &bits, 8); return x; }
static float g(u64 bits) { float x; memcpy(&x, &bits, 4); return x; }

// The bits, or one number for every NaN.
static u64 same(double x) { u64 bits; memcpy(&bits, &x, 8); return x == x ? bits : 0x7FF8; }
static u64 same32(float x) { uint32_t bits; memcpy(&bits, &x, 4); return x == x ? bits : 0x7FF8; }

static int32_t to_i32(float x) {
  return x != x ? 0 : x >= 0x1p31f ? INT32_MAX : x < -0x1p31f ? INT32_MIN : (int32_t)x;
}
static i64 to_i64(double x) {
  return x != x ? 0 : x >= 0x1p63 ? INT64_MAX : x < -0x1p63 ? INT64_MIN : (i64)x;
}
static uint32_t to_u32(double x) { return !(x > -1) ? 0 : x >= 0x1p32 ? UINT32_MAX : (uint32_t)(i64)x; }

static u64 loops(u64 a, u64 b) {
  for (u64 i = 0; i < a % 100; i++) if (i % 3) b = b * 31 + i;
  return b;
}

static u64 arrays(u64 a, u64 b) {
  u64 sum = 0;
  for (u64 i = 0; i < 40; i++) sum = rol(sum, 5) ^ (i % 3 ? a : a * b + i);
  return sum;
}

#define DECLARE(name, value) u64 n_##name(u64 a, u64 b);
EACH(DECLARE)
u64 n_pointer_swap(u64 *a, u64 *b);
u64 n_atomic_add(u64 *, u64);
uint8_t n_atomic_add_u8(uint8_t *, uint8_t);
u64 n_atomic_swap(u64 *, u64);
u64 n_atomic_max(u64 *, u64);
void n_lock(uint32_t *);
void n_unlock(uint32_t *);

enum { THREADS = 8, TURNS = 200000 };
static u64 sum, most, plain, baton;
static uint8_t small;
static uint32_t locked;
static _Atomic u64 batons;

static void *shares(void *number) {
  u64 me = (u64)number, carried = 0;
  for (u64 i = 0; i < TURNS; i++) {
    n_atomic_add(&sum, me + i);
    n_atomic_add_u8(&small, 3);
    n_atomic_max(&most, (i * 2654435761u) ^ me);
    carried = n_atomic_swap(&baton, carried + 1);
    n_lock(&locked);
    plain++;
    n_unlock(&locked);
  }
  batons += carried;
  return NULL;
}

static u64 state = 88172645463325252;
static u64 next(void) {
  state ^= state << 13, state ^= state >> 7, state ^= state << 17;
  // Often a small or an extreme number.
  switch (state >> 60) {
    case 0: return state % 8;
    case 1: return -(state % 8);
    case 2: return 1ull << (state >> 20) % 64;
    case 3: return (1ull << (state >> 20) % 64) - 1;
    case 4: return (uint32_t)state;
    case 5: return (u64)(i64)(int32_t)state;
    default: return state * 0x2545F4914F6CDD1D;
  }
}

// C leaves the rest of a register undefined for a small result.
static u64 used(const char *name) {
  return !strcmp(name, "rem_i32") ? 0xFFFFFFFF : !strcmp(name, "shift_u8") ? 0xFF : ~0ull;
}

static u64 un(double x) { u64 bits; memcpy(&bits, &x, 8); return bits; }
static double un_f(u64 bits) { double x; memcpy(&x, &bits, 8); return x; }

// Ten arguments of three kinds, from C and, through Rattle, to C.
double n_mixed(u64, double, float, u64, u64, double, u64, u64, u64, u64);
double n_through(u64, double, float, u64, u64, double, u64, u64, u64, u64);
static double own_mixed(u64 a, double b, float c, u64 d, u64 e, double f, u64 g, u64 h, u64 i, u64 j) {
  uint32_t bits;
  memcpy(&bits, &c, 4);
  double sum = (b - f * (double)(i64)(h & 0xFFFF))
      + (double)(i64)(a ^ (d << 3) ^ (e << 7) ^ (g << 11) ^ (i << 13) ^ (j << 17));
  return un_f(un(sum) ^ ((u64)bits << 32));
}
double c_mixed(u64 a, double b, float c, u64 d, u64 e, double f, u64 g, u64 h, u64 i, u64 j) {
  return own_mixed(a, b, c, d, e, f, g, h, i, j);
}
u64 c_small(double a, u64 b) { return un(a) * 3 + b; }

int main(void) {
  long failures = 0, checks = 0;
  for (int i = 0; i < 200000; i++) {
    u64 a = next(), b = next();
    if (!(uint32_t)b) b = 1;  // Dividing by zero, and the least number by -1, are the caller's mistake.
    if ((i64)b == -1 || (int32_t)b == -1) b = 3;
#define COMPARE(name, value) { \
      u64 want = (value), got = n_##name(a, b) & used(#name); checks++; \
      if (!strncmp(#name, "f64", 3) && want == 0x7FF8 && f(got) != f(got)) got = want; \
      if (!strncmp(#name, "f32", 3) && want == 0x7FF8 && g(got) != g(got)) got = want; \
      if (want != got && failures++ < 20) printf("FAILED %s(%#llx, %#llx): %#llx, not %#llx\n", #name, a, b, got, want); }
    EACH(COMPARE)
    u64 x = a, y = b;
    checks++;
    if (n_pointer_swap(&x, &y) != (a ^ b) || x != b || y != a) failures++;
  }
  for (int i = 0; i < 200000; i++) {
    u64 v[8];
    for (int k = 0; k < 8; k++) v[k] = next();
    double b = (double)(i64)next() / 7, f = (double)(int32_t)next();
    float c = (float)(i64)v[2];
    u64 want = un(own_mixed(v[0], b, c, v[1], v[2], f, v[3], v[4], v[5], v[6]));
    u64 through = want + (un(b) * 3 + v[0]);
    checks += 2;
    if (un(n_mixed(v[0], b, c, v[1], v[2], f, v[3], v[4], v[5], v[6])) != want) failures++;
    if (un(n_through(v[0], b, c, v[1], v[2], f, v[3], v[4], v[5], v[6])) != through) failures++;
  }
  pthread_t threads[THREADS];
  for (u64 i = 0; i < THREADS; i++) pthread_create(&threads[i], NULL, shares, (void *)i);
  for (int i = 0; i < THREADS; i++) pthread_join(threads[i], NULL);
  u64 best = 0, all = THREADS * (u64)TURNS;
  for (u64 t = 0; t < THREADS; t++) for (u64 i = 0; i < TURNS; i++)
    if (best < ((i * 2654435761u) ^ t)) best = (i * 2654435761u) ^ t;
#define SHARED(it, want) if ((it) != (want)) failures++, printf("FAILED %s: %llu, not %llu\n", #it, (u64)(it), (u64)(want));
  SHARED(sum, THREADS * ((u64)TURNS * (TURNS - 1) / 2) + TURNS * (u64)(THREADS * (THREADS - 1) / 2));
  SHARED(small, (uint8_t)(3 * all));
  SHARED(most, best);
  SHARED(batons + baton, all);  // Each swap adds one to what it carries, so none may get lost.
  SHARED(plain, all);

  printf("%s: %ld comparisons with C, %ld differ\n", failures ? "FAILED" : "passed", checks, failures);
  return failures != 0;
}
