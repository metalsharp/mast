// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The state of a processor of the guest, for C and assembly. `src/state.rt` has the same offsets.
#ifndef MAST_CPU_STATE_H
#define MAST_CPU_STATE_H

#define CPU_REGISTERS 0
#define CPU_RIP 0x80
#define CPU_FLAGS 0x88
#define CPU_FS 0x90
#define CPU_GS 0x98
#define CPU_MXCSR 0xA0
#define CPU_FAULT_AT 0xB0
#define CPU_FAULT_KIND 0xB8
#define CPU_PAGES 0xC0
#define CPU_OPCODES 0xC8
#define CPU_FORMS 0xD0
// 1 for a 32-bit program, 0 for a 64-bit one, in every thread as x86_mode was told. The upper halves of the registers
// and of RIP have to be 0 then.
#define CPU_NARROW 0xE0
// 0xE8 to 0x100 are the translator's own.
#define CPU_VECTORS 0x100
#define CPU_X87_CONTROL 0x200
#define CPU_X87_STATUS 0x208
#define CPU_X87_TAGS 0x210
#define CPU_X87 0x220
#define CPU_SHADOW_EPOCH 0x2C0
#define CPU_DIRECT 0x2C8
#define CPU_DIRECT_FRAME 0x2D0
// 0x2D8, 0x2E0 and 0x2E8 are the translator's own.
// The upper halves of ymm0 to ymm15, after the shadow stack that the translator has from 0x800 to 0x1000.
#define CPU_UPPERS 0x1000
// Whether x87's registers may have doubles in the state, within 64-bit code: 0 for a state whose registers are set anew.
#define CPU_X87_FORMS 0x1128
#define CPU_SIZE 0x300

#define STOP_SYSCALL 1
#define STOP_ENOUGH 2
#define STOP_ACCESS 3
#define STOP_ILLEGAL 4
#define STOP_PRIVILEGED 5
#define STOP_DIVIDE 6
#define STOP_BREAKPOINT 7
#define STOP_SINGLE_STEP 8
#define STOP_FLOAT 9
#define STOP_PROTECTION 10
#define STOP_INTERRUPT 11
#define STOP_LACKING 12
#define STOP_X87 13
#define STOP_SAFEPOINT 14
// Of ARM64 code, see host/arm.c: an address or a stack pointer that must be a multiple of 4 or 16, and `brk`.
#define STOP_MISALIGNED 15
#define STOP_ARM_BREAK 16

#define PAGE_READ 1
#define PAGE_WRITE 2
#define PAGE_EXECUTE 4
#define PAGE_GUARD 8
#define PAGE_CLOCKS 16
#define PAGE_CODE 128

#ifndef __ASSEMBLER__
#include <stdint.h>

// Says once, before any other function here, whether the process is a 32-bit program's, 1, or a 64-bit one's, 0, which
// it is without this call.
uint64_t x86_mode(uint64_t narrow);
// Runs the processor of this state until an instruction stops it, or until `count` have run if it isn't 0.
uint64_t x86_run(uint64_t *state, uint64_t count);
// For tests: translates at most `count` instructions from RIP and runs them once. It gives the stop, STOP_ENOUGH if
// there is none, or 0 if the first instruction wasn't translated.
uint64_t x86_translated(uint64_t *state, uint64_t count);
// Translates an image's code ahead of running it, from `count` addresses and what direct branches reach, into
// `out`. How many bytes, or 0. x86_load copies such blocks into the code cache for an image at `low`.
// The first `first` of the addresses are known to be run. `what` has these in this order, and then how many bytes of
// code to make that aren't known to run, and a bit for each byte of the image, set where an address of 8 bytes begins that moves
// with it, or 0.
uint64_t x86_ahead(uint64_t *state, const uint64_t *what);
static inline uint64_t translate_moving(uint64_t *state, const uint64_t *starts, uint64_t count, uint64_t low, uint64_t high,
                                        void *out, uint64_t size, uint64_t first, const uint32_t *places) {
    uint64_t what[] = {(uint64_t)starts, count, first, low, high, (uint64_t)out, size, 32 << 20, (uint64_t)places};
    return x86_ahead(state, what);
}
static inline uint64_t translate_ahead(uint64_t *state, const uint64_t *starts, uint64_t count, uint64_t low, uint64_t high,
                                       void *out, uint64_t size, uint64_t first) {
    return translate_moving(state, starts, count, low, high, out, size, first, 0);
}
uint64_t x86_load(uint64_t *state, const void *at, uint64_t size, uint64_t low, const void *blocks, uint64_t bytes);
// Blocks that have to be translated in the image of `extent` bytes at `low` are noted in the `size` bytes at `at`.
uint64_t x86_learn(uint64_t *state, uint64_t low, uint64_t extent, void *at, uint64_t size);
// All of what x86_ahead wrote.
static inline uint64_t load_all(uint64_t *state, const uint64_t *file, uint64_t low) {
    return x86_load(state, file, file[4], low, (const char *)file + file[4], file[5]);
}
uint64_t x86_version(void);
// Unpacks `packed` bytes at `from` into the `size` at `to` and gives how many came out: for files whose blocks are packed.
extern uint64_t (*x86_unpacker)(uint8_t *to, uint64_t size, const uint8_t *from, uint64_t packed);
// For tests: the arm64 words of the template of the instruction at RIP, at `to`. How many bytes, or 0.
uint64_t x86_template(uint64_t *state, uint32_t *to, uint64_t size);
// Drops the translations of guest code from `address` on, before its pages change or the host writes them.
uint64_t x86_forget(uint64_t *state, uint64_t address, uint64_t size);
uint64_t x86_breaks(uint64_t *state, const uint64_t *list, uint64_t count);
// Has to follow every change of the table of pages from `address` on, but for a new page that nothing reached yet: tells
// translated code what it may go to without a further look.
uint64_t x86_plain(uint64_t *state, uint64_t address, uint64_t size);
// What a handler of SIGSEGV or SIGBUS asks first, with its third argument: 1 if translated code faulted as it may, and goes on.
uint64_t x86_fault(void *context);
extern const uint16_t x86_opcodes[];
extern const uint64_t x86_forms[];
#endif
#endif
