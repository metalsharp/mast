// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Where assembly finds a thread's records. `runtime/src/state.rt` has the same offsets.
#pragma once
#include "cpu/state.h"

#define RAX 0
#define RCX 8
#define RDX 0x10
#define RSP 0x20
#define R10 0x50
#define RIP CPU_RIP
#define XMM0 0x100

#define THREAD_PROCESS 0x300
#define THREAD_FRAME 0x310
#define THREAD_RETURN 0x318
#define THREAD_SAFEPOINT 0x320
// The lowest address of the stack that the thread is on, a fiber's if one runs, and at 0x338 the one above it.
#define THREAD_STACK 0x330
#define THREAD_EXPORT 0x340
#define THREAD_SCRATCH 0x350
#define THREAD_IN_GUEST 0x3E8
#define THREAD_GATE 0x7B8
// Dr7 among the thread's debug registers, see `take_debug` in runtime/src/exception.rt.
#define THREAD_DR7 0x1F28

// Not 0 in a 32-bit program's process.
#define PROCESS_NARROW 0x4D8
#define PROCESS_TRACE 0x110
