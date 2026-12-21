-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Translation.Block
import Arm64.Decode

/-! Reads the lines `cpu/test/templates.c` prints, the words that the translator puts for each register form the
theorem covers, and checks that the arm64 model decodes them to the instructions of `Op.template`. So the
theorem is about the bytes that Mast runs. -/

open Translation Arm64

def hex (s : String) : Option Nat :=
  s.foldl (fun n c => n.bind fun n =>
    if '0' ≤ c ∧ c ≤ '9' then some (16 * n + (c.toNat - '0'.toNat))
    else if 'a' ≤ c ∧ c ≤ 'f' then some (16 * n + (c.toNat - 'a'.toNat + 10)) else none) (some 0)

def operation : String → Option (Bool → Fin 16 → Fin 16 → Op)
  | "add" => some (.alu .add) | "or" => some (.alu .or) | "and" => some (.alu .and)
  | "sub" => some (.alu .sub) | "xor" => some (.alu .xor) | "cmp" => some (.alu .cmp)
  | "mov" => some .mov | "test" => some .test | "xchg" => some .xchg
  | "neg" => some fun w d _ => .neg w d | "not" => some fun w d _ => .not w d | _ => none

/-- An empty string if the line agrees, or what is wrong. -/
def check (line : String) : String :=
  match line.splitOn " " with
  | name :: wide :: d :: s :: words =>
    match operation name, d.toNat?, s.toNat? with
    | some op, some d, some s =>
      if h : d < 16 ∧ s < 16 then
        let op := op (wide == "1") ⟨d, h.1⟩ ⟨s, h.2⟩
        let decoded := words.map fun w => (hex w).bind fun w => decode (BitVec.ofNat 32 w)
        let wanted := op.template.map some
        if reprStr decoded == reprStr wanted then ""
        else s!"{line}: decoded {reprStr decoded}, the theorem has {reprStr wanted}"
      else s!"{line}: no such register"
    | _, _, _ => s!"{line}: not understood"
  | _ => s!"{line}: not understood"

def main : IO UInt32 := do
  let stdin ← IO.getStdin
  let mut count := 0
  let mut wrong := 0
  repeat
    let line ← stdin.getLine
    if line.isEmpty then break
    let line := line.trimRight
    if line.isEmpty then continue
    count := count + 1
    let problem := check line
    if !problem.isEmpty then
      wrong := wrong + 1
      if wrong ≤ 10 then IO.eprintln problem
  IO.println s!"templates: {count} forms, {count - wrong} as the theorem has them, {wrong} differ"
  return if wrong == 0 && count > 0 then 0 else 1
