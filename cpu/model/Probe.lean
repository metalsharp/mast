-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Baseline

/-! Asks the model's decoder for every opcode of the legacy maps, under each prefix, value of the ModRM byte's
`reg` field, kind of operand and W. `tables.py` makes the interpreter's tables of the answers.

A line has the map, the opcode, the prefixes (none, 66, F3, F2, 66 F3 or 66 F2), `reg`, whether `rm` is a
register, W, whether LOCK is allowed, the length and the instruction.

With the argument 32 it asks for the code of 32-bit programs, which has no REX prefix. -/

open X86 X86.Decode

/-- The bytes are such that each field shows: `reg` is r8 to r15, `rm` is r10 or r11, and no two bytes of an
immediate are alike. Without `extended`, `reg` is rax to rdi and `rm` is rdx or rbx. -/
def bytesOf (map opcode pfx digit : Nat) (register w extended lock : Bool) : List Byte :=
  let pfxs := [[], [0x66], [0xF3], [0xF2], [0x66, 0xF3], [0x66, 0xF2]].getD pfx []
  let rex := if w then [if extended then 0x4D else 0x48] else if extended then [0x45] else []
  let escape := [[], [0x0F], [0x0F, 0x38], [0x0F, 0x3A]].getD map []
  let modrm := (if register then 0xC0 else 0) + digit * 8 + (if digit == 2 then 3 else 2)
  ((if lock then [0xF0] else []) ++ pfxs ++ rex ++ escape ++ [opcode, modrm, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x08, 0x99]).map
    (Bits.ofNat 8)

def isPrefix (narrow : Bool) (opcode : Nat) : Bool :=
  [0x0F, 0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3].contains opcode
    || !narrow && ([0x62, 0xC4, 0xC5, 0xD5].contains opcode || (0x40 ≤ opcode && opcode < 0x50))

def oneLine (s : String) : String :=
  " ".intercalate (((s.map fun c => if c.isWhitespace then ' ' else c).splitOn " ").filter (· ≠ ""))

def main (arguments : List String) : IO Unit := do
  let narrow := arguments == ["32"]
  let out ← IO.getStdout
  for map in [0, 1, 2, 3] do
    for opcode in List.range 256 do
      if map == 0 && isPrefix narrow opcode then continue
      if map == 1 && (opcode == 0x38 || opcode == 0x3A) then continue
      for pfx in List.range 6 do
        for digit in List.range 8 do
          for register in [false, true] do
            for w in if narrow then [false] else [false, true] do
              let of := fun extended lock => decoded (bytesOf map opcode pfx digit register w (extended && !narrow) lock) narrow
              let mark := fun
                | .ok _ => "L"
                | .error _ => "-"
              let answer := match of true false with
                | .ok (i, n) => s!"{mark (of true true)} {n} {oneLine (reprStr i)}"
                | .error e => s!"- - {e}"
              out.putStrLn s!"{map} {opcode} {pfx} {digit} {if register then 1 else 0} {if w then 1 else 0} {answer}"
