// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/tape.c offers the rest of the host, see there.
#pragma once
#include <stdint.h>

#define TAPE_OFF 0
#define TAPE_RECORDS 1
#define TAPE_PLAYS 2
#define TAPE_ENDED 3 // It recorded until something came that a tape can't have.

extern uint32_t mast_tape;
// An engine's function is about to run, which a tape can't have.
void mast_tape_engine(const char *name);
uint64_t mast_tape_event(uint64_t record, uint64_t kind, uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
