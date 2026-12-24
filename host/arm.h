// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// An ARM64 program's registers in its thread's records, where the translator has its shadow stack for others.
// `runtime/src/state.rt` has the same offsets.
#pragma once

// 1 in every thread of an ARM64 program.
#define THREAD_ARM 0x7E8
// How the guest goes on, one of ARM_.
#define THREAD_ARM_HOW 0x7F0
// x0 to x30.
#define A_X 0x800
#define A_SP 0x8F8
#define A_PC 0x900
#define A_FLAGS 0x908
#define A_FPCR 0x910
#define A_FPSR 0x918
// The host's stack pointer while the guest runs, whether it runs, whether the thread was made ready, and the instruction or
// the syndrome that an exception came with.
#define A_HOST 0x920
#define A_RUNS 0x928
#define A_READY 0x930
#define A_WHAT 0x938
#define A_LATER 0x940
#define A_V 0xA00

// The call that the guest made is done, or is being made: it returns with RAX or XMM0.
#define ARM_CALLED 0
// The guest's function at RIP begins, with the arguments and the frame of x64.
#define ARM_BEGINS 1
// Everything is in the registers above.
#define ARM_WHOLE 2
// The same after a system service that the program called with an instruction of its own.
#define ARM_SERVED 3

// In the TEB, past what Windows has there: the runtime's entry, for the stubs, and the thread's records.
#define TEB_ENTRY 0x1F00
#define TEB_THREAD 0x1F08

// What a call leaves below the guest's stack pointer: the frame of x64 for the functions of the API, see arm.s.
#define FRAME_BELOW 72

#ifndef __ASSEMBLER__
#include <signal.h>
// Whether a signal was about the code of an ARM64 program, and what follows from it is done.
int mast_arm_signal(int number, siginfo_t *info, void *context);
#endif
