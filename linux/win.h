// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/win.h: Windows programs on Mast's Linux engine, see docs/windows-on-linux.md.
#pragma once
#include <stdint.h>

struct thread;

// The syscall number that mast-win-starter (linux/windows/starter.c) calls: x86-64's own, in a place no Linux number or
// graphics library's is.
#define MAST_WIN_BEGIN 0x4D200000u

// The first milestone's own numbers, for what tests/linux/win.py asks of the engine and not of Windows: 0x4D300001 prints
// a line and 0x4D300002 prints the task's Linux maps, see linux/windows/win.c.
#define MAST_WIN_TEST 0x4D300000u

// linux/windows/win.c: maps the PE that is at the guest's path into the task's memory and puts its thread at its entry.
// 0, or -errno. Answers the first milestone's API numbers: 1 if it was one of them, 0 if not.
int win_load(struct thread *t, uint64_t path_at);
int win_call(struct thread *t);
