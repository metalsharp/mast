// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// M0's exit test of the API layer: assembly calls a Rattle function in a dylib, which reads and writes guest
// memory through a handler. The guest's memory is in the low 4 GB, and the handler is given its bounds.

#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

uint64_t mast_test_call(void *function, const uint64_t arguments[8], uint64_t *broken);
uint64_t mast_test_call_on_stack(void *function, const uint64_t arguments[8], uint64_t *broken, void *top);

enum { PAGES = 1 << 20, STACK = 1 << 20, CALLS = 20000, THREADS = 8 };

static void *direct, *limited;
static uint8_t *guest;
static _Atomic int failures;

#define CHECK(condition, ...) \
  do { \
    if (!(condition)) { \
      failures++; \
      printf("FAILED at line %d: ", __LINE__); \
      printf(__VA_ARGS__); \
      printf("\n"); \
    } \
  } while (0)

struct unicode_string {
  uint16_t length, maximum;
  uint32_t padding;
  uint64_t buffer;
};

static uint64_t call(void *function, void *stack, uint64_t target, uint64_t source, uint64_t left) {
  uint64_t broken = ~0ull;
  const uint64_t arguments[8] = { (uint64_t)guest, 0x1000, PAGES, target, source, left, 0xDEAD, 0xBEEF };
  uint64_t status = stack ? mast_test_call_on_stack(function, arguments, &broken, stack)
                          : mast_test_call(function, arguments, &broken);
  CHECK(broken == 0, "the function broke preserved registers %llx", broken);
  return status & 0xFFFFFFFF;
}

static void put_string(uint64_t at, unsigned length) {
  for (unsigned i = 0; i < length; i++) memcpy(guest + at + 2 * i, &(uint16_t){ 'A' + i % 26 }, 2);
  memset(guest + at + 2 * length, 0, 2);
}

// Every thread has its own 32 KB of the guest's memory, from `base`.
static void exercise(uint64_t base, void *stack, unsigned seed, int calls) {
  for (int i = 0; i < calls; i++) {
    unsigned length = rand_r(&seed) % 60;
    uint64_t source = base + 0x100 + rand_r(&seed) % 64, target = base + 0x2000 + 8 * (rand_r(&seed) % 16);
    put_string(source, length);
    memset(guest + target, 0x77, 24);
    uint64_t status = call(direct, stack, target, source, 0);
    struct unicode_string it;
    memcpy(&it, guest + target, sizeof it);
    CHECK(status == 0 && it.length == 2 * length && it.maximum == 2 * length + 2 && it.buffer == source,
          "status %llx, length %u of %u, buffer %llx", status, it.length, 2 * length, it.buffer);
    CHECK(it.padding == 0x77777777, "it wrote to the padding");

    // Reads the string and its end, and then writes three fields.
    unsigned needed = length + 4, left = rand_r(&seed) % (needed + 3);
    status = call(limited, stack, target, source, left);
    CHECK(status == (left < needed ? 0xC0000005 : 0), "%u of %u accesses gave %llx", left, needed, status);
  }
}

static void *on_thread(void *number) {
  exercise(0x10000 + 0x8000 * (uintptr_t)number, NULL, (unsigned)(uintptr_t)number + 1, CALLS);
  return NULL;
}

static void *on_guest_stack(void *number) {
  void *stack = mmap(NULL, STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  exercise(0x80000 + 0x8000 * (uintptr_t)number, (char *)stack + STACK, (unsigned)(uintptr_t)number + 99, CALLS);
  munmap(stack, STACK);
  return NULL;
}

int main(int count, char **arguments) {
  void *library = dlopen(count > 1 ? arguments[1] : "libmast-m0.dylib", RTLD_NOW);
  if (!library) return puts(dlerror()), 2;
  direct = dlsym(library, "mast_m0_init_unicode_string");
  limited = dlsym(library, "mast_m0_init_unicode_string_limited");
  if (!direct || !limited) return puts("the library lacks a function"), 2;
  guest = mmap(NULL, PAGES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

  // Whatever the guest passes, the handler refuses what is outside, and nothing is touched there.
  put_string(0x2000, 5);
  memset(guest + PAGES - 64, 0x41, 64);  // a string without an end
  CHECK(call(direct, NULL, 0x3000, 0x2000, 0) == 0, "a plain call");
  CHECK(call(direct, NULL, 0x3000, 0, 0) == 0 && *(uint32_t *)(guest + 0x3000) == 0, "no string");
  CHECK(call(direct, NULL, 0x3000, PAGES - 64, 0) == 0xC0000005, "a string past the end");
  CHECK(call(direct, NULL, 0x3000, 0xFFFFFFFFFFFFFFFF, 0) == 0xC0000005, "a string at the last address");
  CHECK(call(direct, NULL, 0x800, 0x2000, 0) == 0xC0000005, "a target below the window");
  CHECK(call(direct, NULL, PAGES - 12, 0x2000, 0) == 0xC0000005, "a target across the end");
  CHECK(call(direct, NULL, 0x7FFFFFFFFFF0, 0x2000, 0) == 0xC0000005, "a target far away");
  memset(guest + 0x20000, 0x42, 0x20000);
  CHECK(call(direct, NULL, 0x3000, 0x20001, 0) == 0 && *(uint32_t *)(guest + 0x3000) == 0xFFFEFFFC,
        "a string that is too long gives %x", *(uint32_t *)(guest + 0x3000));
  exercise(0x8000, NULL, 7, CALLS);

  pthread_t threads[2 * THREADS];
  for (uintptr_t i = 0; i < THREADS; i++) {
    pthread_create(&threads[i], NULL, on_thread, (void *)i);
    pthread_create(&threads[THREADS + i], NULL, on_guest_stack, (void *)i);
  }
  for (int i = 0; i < 2 * THREADS; i++) pthread_join(threads[i], NULL);
  printf("%s: %d calls from assembly, on %d threads\n", failures ? "FAILED" : "passed",
         2 * CALLS * (2 * THREADS + 1) + 8, 2 * THREADS + 1);
  return failures != 0;
}
