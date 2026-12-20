-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import X86.Decode.Decoder
import X86.Encode.Portable
import X86.Proofs.Instances

/-! The processor that Mast reports to a program at M1: x86-64 with SSE to SSE4.2, POPCNT and CMPXCHG16B. -/

open X86 X86.Decode

def features : List Feature :=
  [.fpu, .tsc, .cmpxchg8b, .cmov, .clflush, .mmx, .fxsave, .sse, .sse2, .sse3, .ssse3, .sse41, .sse42,
   .popcnt, .cmpxchg16b, .lahf]

def dialect : Dialect := Encode.baseline .long64 features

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

def decoded (bytes : List Byte) : Except String (Instr × Nat) := read bytes 0 (decode dialect)
