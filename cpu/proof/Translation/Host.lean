-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Translation.Block

/-! What each host instruction of the templates does, and how registers, flags and memory read after it. -/

namespace Translation
open X86 X86.Insn Arm64

theorem value_reg (w : Bool) (t : State) (m : Reg) :
    (Operand.shifted m .lsl 0).value w t = narrowed w (t.get m) := by
  cases w <;> simp [Operand.value, shiftedIn, Shift.apply, narrowed]

theorem run_eor (t : State) (d n m : Reg) :
    (eorOf d n m).run t = .next (t.toGeneral true d (t.get n ^^^ t.get m)) := by
  simp [eorOf, reg, Instr.run, value_reg, narrowed, Logic.apply]

theorem run_mov (w : Bool) (t : State) (d m : Reg) :
    (movOf w d m).run t = .next (t.toGeneral w d (narrowed w (t.get m))) := by
  cases w <;> simp [movOf, reg, Instr.run, value_reg, narrowed, Logic.apply, State.get]

theorem run_sum (w sub : Bool) (t : State) (d n m : Reg) :
    (Instr.addSub w sub true n (reg m) d).run t =
      .next ((t.setSum (addWithCarry w sub (t.get n) (narrowed w (t.get m)) sub)).toGeneral w d
        (addWithCarry w sub (t.get n) (narrowed w (t.get m)) sub).value) := by
  simp [Instr.run, value_reg, reg]

theorem run_logic (w : Bool) (op : Logic) (t : State) (d n m : Reg) (h : op ≠ .ands) :
    (Instr.logic w op false n (reg m) d).run t =
      .next (t.toGeneral w d (narrowed w (op.apply (t.get n) (narrowed w (t.get m))))) := by
  cases op <;> simp_all [Instr.run, value_reg, reg]

theorem run_ands (w : Bool) (t : State) (d n m : Reg) :
    (Instr.logic w .ands false n (reg m) d).run t =
      let x := narrowed w (Logic.ands.apply (t.get n) (narrowed w (t.get m)))
      .next ((t.setFlags (flagsOfLogic w x) (pf := evenParity x)).toGeneral w d x) := by
  simp [Instr.run, value_reg, reg]

theorem run_orn (w : Bool) (t : State) (d n m : Reg) :
    (Instr.logic w .orr true n (reg m) d).run t =
      .next (t.toGeneral w d (narrowed w (t.get n ||| ~~~(narrowed w (t.get m))))) := by
  simp [Instr.run, value_reg, reg, Logic.apply]

@[simp] theorem get_zero (t : State) : t.get 31 = 0 := by simp [State.get]

/-- What `cfinv` leaves. -/
def _root_.Arm64.State.flip (t : State) : State := { t with flags := { t.flags with c := !t.flags.c } }.next

theorem run_cfinv (t : State) : Instr.cfinv.run t = .next t.flip := by
  simp [Instr.run, State.flip]

theorem run_movz (t : State) (d : Reg) (v : BitVec 64) : (Instr.movz true v d).run t = .next (t.toGeneral true d v) := by
  simp [Instr.run]

theorem get_set (t : State) (r r' : Reg) (v : BitVec 64) (h : r.toNat < 31) :
    (t.set r v).get r' = if r = r' then v else t.get r' := by
  unfold State.set State.get
  simp only [h, dite_true]
  split
  · next h' =>
    simp only [Vector.getElem_set]
    by_cases e : r = r'
    · subst e; simp
    · simp [e]; intro x; exact absurd (BitVec.eq_of_toNat_eq x) e
  · next h' =>
    by_cases e : r = r'
    · subst e; exact absurd h h'
    · simp [e]

section
variable (t : State) (w : Bool) (d r : Reg) (x : BitVec 64)
theorem get_next : t.next.get r = t.get r := rfl
theorem get_toGeneral (h : d.toNat < 31) : (t.toGeneral w d x).get r = if d = r then narrowed w x else t.get r := by
  simp only [State.toGeneral, get_next, get_set _ _ _ _ h]
theorem get_toGeneral_zero : (t.toGeneral w 31 x).get r = t.get r := by
  simp [State.toGeneral, State.set, State.next]; rfl
@[simp] theorem flags_toGeneral : (t.toGeneral w d x).flags = t.flags := by
  simp only [State.toGeneral, State.next, State.set]; split <;> rfl
@[simp] theorem compat_toGeneral : (t.toGeneral w d x).compat = t.compat := by
  simp only [State.toGeneral, State.next, State.set]; split <;> rfl
@[simp] theorem memory_toGeneral : (t.toGeneral w d x).memory = t.memory := by
  simp only [State.toGeneral, State.next, State.set]; split <;> rfl
@[simp] theorem pc_toGeneral : (t.toGeneral w d x).pc = t.pc + 4 := by
  simp only [State.toGeneral, State.next, State.set]; split <;> rfl
end

section
variable (t : State) (S : Arm64.Sum) (r : Reg)
@[simp] theorem get_setSum : (t.setSum S).get r = t.get r := by simp only [State.setSum]; split <;> rfl
@[simp] theorem flags_setSum : (t.setSum S).flags = S.flags := by simp only [State.setSum]; split <;> rfl
@[simp] theorem compat_setSum : (t.setSum S).compat = t.compat := by simp only [State.setSum]; split <;> rfl
@[simp] theorem memory_setSum : (t.setSum S).memory = t.memory := by simp only [State.setSum]; split <;> rfl
@[simp] theorem pc_setSum : (t.setSum S).pc = t.pc := by simp only [State.setSum]; split <;> rfl
end

@[simp] theorem host_eq (i j : Fin 16) : host i = host j ↔ i = j := host_injective i j
@[simp] theorem host_lt' (i : Fin 16) : (host i).toNat < 31 := host_lt i
@[simp] theorem pf_ne (i : Fin 16) : (pfHome = host i) = False := by simp [Ne.symm (host_ne_pf i)]
@[simp] theorem af_ne (i : Fin 16) : (afHome = host i) = False := by simp [Ne.symm (host_ne_af i)]
@[simp] theorem ne_pf (i : Fin 16) : (host i = pfHome) = False := by simp [host_ne_pf i]
@[simp] theorem ne_af (i : Fin 16) : (host i = afHome) = False := by simp [host_ne_af i]
@[simp] theorem homes : pfHome.toNat < 31 ∧ afHome.toNat < 31 := by decide
@[simp] theorem pf_ne_af : (pfHome = afHome) = False := by decide
@[simp] theorem af_ne_pf : (afHome = pfHome) = False := by decide
@[simp] theorem scratch_ne : (scratch = pfHome) = False ∧ (scratch = afHome) = False ∧ (pfHome = scratch) = False ∧
    (afHome = scratch) = False := by decide
@[simp] theorem scratch_ne_host (i : Fin 16) : (scratch = host i) = False := by simp [Ne.symm (host_ne_scratch i)]
@[simp] theorem t1_ne_host (i : Fin 16) : (t1 = host i) = False := by simp [Ne.symm (host_ne_t1 i)]
@[simp] theorem t3_ne_host (i : Fin 16) : (t3 = host i) = False := by simp [Ne.symm (host_ne_t3 i)]
@[simp] theorem host_ne_t3' (i : Fin 16) : (host i = t3) = False := by simp [host_ne_t3 i]
@[simp] theorem temporaries_ne : (t1 = pfHome) = False ∧ (t1 = afHome) = False ∧ (pfHome = t1) = False ∧
    (afHome = t1) = False ∧ (t3 = pfHome) = False ∧ (t3 = afHome) = False ∧ (pfHome = t3) = False ∧
    (afHome = t3) = False := by decide


section
variable (t : State) (F : Arm64.Flags) (p a : Bool) (r : Reg)
@[simp] theorem get_setFlags : (t.setFlags F p a).get r = t.get r := rfl
@[simp] theorem flags_setFlags : (t.setFlags F p a).flags = F := rfl
@[simp] theorem compat_setFlags : (t.setFlags F p a).compat = t.compat := rfl
@[simp] theorem memory_setFlags : (t.setFlags F p a).memory = t.memory := rfl
@[simp] theorem pc_setFlags : (t.setFlags F p a).pc = t.pc := rfl
@[simp] theorem get_flip : t.flip.get r = t.get r := rfl
@[simp] theorem flags_flip : t.flip.flags = { t.flags with c := !t.flags.c } := rfl
@[simp] theorem compat_flip : t.flip.compat = t.compat := rfl
@[simp] theorem memory_flip : t.flip.memory = t.memory := rfl
@[simp] theorem pc_flip : t.flip.pc = t.pc + 4 := rfl
end

theorem parity_setWidth (x : BitVec 32) :
    parity (x.setWidth 64) = (((List.range 8).filter (Bits.bit x)).length % 2 == 0) := by
  unfold parity
  congr 3

theorem parity_of {n : Nat} (x : BitVec 64) (y : BitVec n) (h : ∀ i, i < 8 → x.getLsbD i = y.getLsbD i) :
    (((List.range 8).filter (Bits.bit y)).length % 2 == 0) = parity x := by
  unfold parity
  have e : List.filter (Bits.bit y) (List.range 8) = List.filter (Bits.bit x) (List.range 8) :=
    List.filter_congr fun i hi => by simp [Bits.bit, h i (List.mem_range.1 hi)]
  rw [e]

theorem zero_setWidth (x : BitVec 32) : (x.setWidth 64 == 0#64) = (x == 0#32) := by
  rw [Bool.eq_iff_iff]; simp only [beq_iff_eq]; constructor <;> intro h <;> bv_decide

end Translation
