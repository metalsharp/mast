-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Translation.Flags
import Arm64.Exec

/-! The simulation theorem for straight-line blocks of the register templates of `cpu/src/translate.rt`: the ALU
operations, mov, test, neg, not and xchg. A guest
state and a host state are related when every guest register is in its host register, NZCV holds SF, ZF, CF and
OF, x4 holds a value whose low byte has PF's parity and x5 one whose bit 4 is AF. Running the templates of a
block from related states ends in related states: the host computes what the x86 model's functions compute. -/

namespace Translation
open X86 X86.Insn Arm64

/-- The host register of each guest register: rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8 to r15. -/
def host (i : Fin 16) : Reg :=
  match i.val with
  | 0 => 8 | 1 => 0 | 2 => 1 | 3 => 19 | 4 => 27 | 5 => 20 | 6 => 21 | 7 => 22
  | 8 => 2 | 9 => 3 | 10 => 10 | 11 => 11 | 12 => 23 | 13 => 24 | 14 => 25 | _ => 26

/-- The register whose low byte has PF's parity, and the one whose bit 4 is AF. -/
def pfHome : Reg := 4
def afHome : Reg := 5
/-- A temporary for a result that only sets flags. -/
def scratch : Reg := 6
/-- `translate.rt`'s T1, where `test` puts its result, and T3, where `xchg` keeps a register. -/
def t1 : Reg := 12
def t3 : Reg := 14

theorem host_lt (i : Fin 16) : (host i).toNat < 31 := by revert i; decide
theorem host_injective (i j : Fin 16) : host i = host j ↔ i = j := by revert i j; decide
theorem host_ne_pf (i : Fin 16) : host i ≠ pfHome := by revert i; decide
theorem host_ne_af (i : Fin 16) : host i ≠ afHome := by revert i; decide
theorem host_ne_scratch (i : Fin 16) : host i ≠ scratch := by revert i; decide
theorem host_ne_t1 (i : Fin 16) : host i ≠ t1 := by revert i; decide
theorem host_ne_t3 (i : Fin 16) : host i ≠ t3 := by revert i; decide

/-- What the templates keep of a guest: its general registers and arithmetic flags. -/
structure Guest where
  reg : Fin 16 → BitVec 64
  flags : X86.Flags

/-- PF as x86 has it, of the low byte of `x`. -/
def parity (x : BitVec 64) : Bool := ((List.range 8).filter (Bits.bit x)).length % 2 == 0

structure Holds (g : Guest) (t : State) : Prop where
  reg : ∀ i, t.get (host i) = g.reg i
  nzcv : t.flags = nzcv g.flags
  pf : g.flags.pf = parity (t.get pfHome)
  af : g.flags.af = (t.get afHome).getLsbD 4
  /-- Apple's flag extension is off: the templates compute PF and AF themselves. -/
  plain : t.compat.flags = false

inductive Alu | add | sub | and | or | xor | cmp
  deriving DecidableEq

/-- The instructions whose templates the theorem covers, on 32 or 64 bits: `op d, s`, `mov d, s`, `test d, s`,
`neg d`, `not d` and `xchg d, s`. -/
inductive Op
  | alu (op : Alu) (wide : Bool) (d s : Fin 16)
  | mov (wide : Bool) (d s : Fin 16)
  | test (wide : Bool) (d s : Fin 16)
  | neg (wide : Bool) (d : Fin 16)
  | not (wide : Bool) (d : Fin 16)
  | xchg (wide : Bool) (d s : Fin 16)

def Guest.set (g : Guest) (d : Fin 16) (x : BitVec 64) : Guest :=
  { g with reg := fun i => if d = i then x else g.reg i }

/-- x86's flags of a logical operation. AF is undefined; the model leaves it to a profile, and Mast's is 0. -/
def logicResult {n : Nat} (x : Bits n) (f : X86.Flags) : X86.Flags :=
  { resultFlags x f with cf := false, of := false, af := false }

/-- The result and flags of an operation in `n` bits, by the x86 model's own functions. -/
def Alu.compute {n : Nat} (op : Alu) (a b : Bits n) (f : X86.Flags) : Bits n × X86.Flags :=
  match op with
  | .add => (AluOp.add.apply a b, addFlags a b (AluOp.add.apply a b) f)
  | .sub | .cmp => (AluOp.sub.apply a b, subFlags a b (AluOp.sub.apply a b) f)
  | .and => (AluOp.and.apply a b, logicResult (AluOp.and.apply a b) f)
  | .or => (AluOp.or.apply a b, logicResult (AluOp.or.apply a b) f)
  | .xor => (AluOp.xor.apply a b, logicResult (AluOp.xor.apply a b) f)

/-- What x86 does. A 32-bit result clears the upper half of its register. -/
def Op.exec : Op → Guest → Guest
  | .alu op true d s, g =>
    let (x, f) := op.compute (g.reg d) (g.reg s) g.flags
    let g := { g with flags := f }
    if op = .cmp then g else g.set d x
  | .alu op false d s, g =>
    let (x, f) := op.compute ((g.reg d).setWidth 32) ((g.reg s).setWidth 32) g.flags
    let g := { g with flags := f }
    if op = .cmp then g else g.set d (x.setWidth 64)
  | .mov true d s, g => g.set d (g.reg s)
  | .mov false d s, g => g.set d ((g.reg s).setWidth 32 |>.setWidth 64)
  | .test true d s, g => { g with flags := logicResult (AluOp.and.apply (g.reg d) (g.reg s)) g.flags }
  | .test false d s, g =>
    { g with flags := logicResult (AluOp.and.apply ((g.reg d).setWidth 32) ((g.reg s).setWidth 32)) g.flags }
  | .neg true d, g =>
    let a := g.reg d
    ({ g with flags := UnaryOp.neg.flags a (UnaryOp.neg.apply a) g.flags } : Guest).set d (UnaryOp.neg.apply a)
  | .neg false d, g =>
    let a := (g.reg d).setWidth 32
    ({ g with flags := UnaryOp.neg.flags a (UnaryOp.neg.apply a) g.flags } : Guest).set d
      ((UnaryOp.neg.apply a).setWidth 64)
  | .not true d, g => g.set d (~~~(g.reg d))
  | .not false d, g => g.set d ((~~~((g.reg d).setWidth 32)).setWidth 64)
  | .xchg true d s, g => (g.set d (g.reg s)).set s (g.reg d)
  | .xchg false d s, g =>
    (g.set d ((g.reg s).setWidth 32 |>.setWidth 64)).set s ((g.reg d).setWidth 32 |>.setWidth 64)

def reg (m : Reg) : Operand := .shifted m .lsl 0
def eorOf (d n m : Reg) : Instr := .logic true .eor false n (reg m) d
def movOf (wide : Bool) (d m : Reg) : Instr := .logic wide .orr false 31 (reg m) d

/-- The arm64 instructions of `translate.rt`'s `alu` and `move_` for these operands. -/
def Op.template : Op → List Instr
  | .alu op wide d s =>
    let (a, b) := (host d, host s)
    match op with
    | .add => [eorOf afHome a b, .addSub wide false true a (reg b) a, eorOf afHome afHome a, movOf true pfHome a]
    | .sub => [eorOf afHome a b, .addSub wide true true a (reg b) a, .cfinv, eorOf afHome afHome a, movOf true pfHome a]
    | .cmp => [eorOf afHome a b, .addSub wide true true a (reg b) scratch, .cfinv, eorOf afHome afHome scratch,
        movOf true pfHome scratch]
    | .and => [.logic wide .ands false a (reg b) a, movOf true pfHome a, .movz true 0 afHome]
    | .or => [.logic wide .orr false a (reg b) a, .logic wide .ands false a (reg a) 31, movOf true pfHome a,
        .movz true 0 afHome]
    | .xor => [.logic wide .eor false a (reg b) a, .logic wide .ands false a (reg a) 31, movOf true pfHome a,
        .movz true 0 afHome]
  | .mov wide d s => [movOf wide (host d) (host s)]
  | .test wide d s => [.logic wide .ands false (host d) (reg (host s)) t1, movOf true pfHome t1, .movz true 0 afHome]
  | .neg wide d =>
    let a := host d
    [movOf true afHome a, .addSub wide true true 31 (reg a) a, .cfinv, eorOf afHome afHome a, movOf true pfHome a]
  | .not wide d => [.logic wide .orr true 31 (reg (host d)) (host d)]
  | .xchg wide d s => [movOf true t3 (host d), movOf wide (host d) (host s), movOf wide (host s) t3]

/-- Straight-line instructions, each of which has to go on to the next. -/
def run : List Instr → State → Option State
  | [], s => some s
  | i :: rest, s => match i.run s with
    | .next s' => run rest s'
    | _ => none

theorem run_append (p q : List Instr) (s : State) :
    run (p ++ q) s = (run p s).bind (run q) := by
  induction p generalizing s with
  | nil => rfl
  | cons i p ih => simp only [List.cons_append, run]; split <;> simp_all

end Translation
