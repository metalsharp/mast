// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The build for Rosetta 2, see docs/rosetta.md: where a thread's records have what the guest's native code needs. The places are
// those of ARM64 programs, see host/arm.h, whose code runs as it is too.
#pragma once
#include "host/state.h"

// How the guest goes on: after a call of the API, with the registers in the records but for those that no call keeps, or with
// all of them, x87's and the upper halves of ymm0 to ymm15 among them.
#define THREAD_HOW 0x7F0
#define HOW_CALLED 0
#define HOW_WHOLE 2

// The host's stack pointer while the guest runs, whether it runs, whether the thread was made ready, the base of the Mac's gs,
// whether a step of the program's was taken while it called, and where the image of FXRSTOR is.
#define I_HOST 0x920
#define I_RUNS 0x928
#define I_READY 0x930
#define I_BASE 0x938
#define I_STEP 0x940
#define I_IMAGE 0x960
// The address of the TEB, see TEB in runtime/src/state.rt.
#define THREAD_TEB 0x308
// The selector of fs, in a 32-bit program.
#define I_FS 0x970
// Whether SIGEMT found it behind a system call that did not run, so that it runs again, see signals.c.
#define I_AGAIN 0x978

// The registers past those of host/state.h.
#define RBX 0x18
#define RBP 0x28
#define RSI 0x30
#define RDI 0x38
#define R8 0x40
#define R9 0x48
#define R11 0x58
#define R12 0x60
#define R13 0x68
#define R14 0x70
#define R15 0x78

// The thread's records, in its TEB past what Windows has there.
#define TEB_SELF 0x30
#define TEB_THREAD 0x18F8

// The page behind KUSER_SHARED_DATA has the ways into the runtime, for the stubs: of an export, and of a system service.
#define ENTRIES 0x7FFE1000
// The next page has code: a service's instruction, and where the stubs of a 32-bit program call into 64-bit code.
#define NARROW_ENTRY 0x7FFE2010
// The descriptor of 32-bit code in the process's table, its selector, and the first of those that threads have for fs.
#define LDT_CODE 64
#define CODE_32 (LDT_CODE << 3 | 7)
#define LDT_THREADS 128

// Behind the image, for a program that runs with the Mac's gs (MAST_INTEL_GS=shared), whose first words are then the TEB's: the Mac's
// own words, what the TEB had when they went there, and how far that is. See `words_in` in dispatch.s.
#define W_OWN 0x200
#define W_GIVEN 0x280
#define W_STATE 0x300
#define WORDS_ON_THE_WAY 1
#define WORDS_IN 2
#define WORDS_LEAVING 3

// The Mac's call that sets the base of gs.
#define SET_GS 0x3000003
