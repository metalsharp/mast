-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import X86.Decode.Decoder
import X86.Encode.Portable
import X86.Proofs.Instances

/-! The processor that Mast reports to a program at M1: x86-64 with SSE to SSE4.2, POPCNT and CMPXCHG16B. A 32-bit
program has it in compatibility mode. -/

open X86 X86.Decode

def features : List Feature :=
  [.fpu, .tsc, .cmpxchg8b, .cmov, .clflush, .mmx, .fxsave, .sse, .sse2, .sse3, .ssse3, .sse41, .sse42,
   .popcnt, .cmpxchg16b, .lahf]

def modeOf (narrow : Bool) : Mode := if narrow then .compat32 else .long64

def dialect (narrow : Bool) : Dialect := Encode.baseline (modeOf narrow) features

/-- The instruction, and how many bytes it has. Where processors differ, it goes on as those that accept it. -/
partial def read {α : Type} (bytes : List Byte) (count : Nat := 0) : Parser α → Except String (α × Nat)
  | .ret a => .ok (a, count)
  | .invalid => .error "invalid"
  | .tooLong => .error "too long"
  | .unmodelled => .error "unmodelled"
  | .mayReject _ rest => read bytes count rest
  | .reserved _ rest => read bytes count rest
  | .next k => match bytes with
    | [] => .error "more"
    | b :: rest => read rest (count + 1) (k b)

def decoded (bytes : List Byte) (narrow : Bool := false) : Except String (Instr × Nat) :=
  read bytes 0 (decode (dialect narrow))
