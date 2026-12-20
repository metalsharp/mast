-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Translation.Host

/-! The simulation theorem: from related states, the templates of a block end in a state related to the one the
x86 model's functions give, with memory untouched. -/

namespace Translation
open X86 X86.Insn Arm64

/-- What one template does, against what x86 does. -/
theorem Op.simulates (op : Op) (g : Guest) (t : State) (h : Holds g t) :
    ∃ t', run op.template t = some t' ∧ Holds (op.exec g) t' ∧ t'.memory = t.memory := by
  have hp := get_toGeneral (d := pfHome) (h := homes.1)
  have ha := get_toGeneral (d := afHome) (h := homes.2)
  have hr := fun i => get_toGeneral (d := host i) (h := host_lt' i)
  have hs := get_toGeneral (d := scratch) (h := by decide)
  rcases op with ⟨op, wide, d, s⟩ | ⟨wide, d, s⟩
  · cases op <;> cases wide <;>
    simp only [Op.template, run, run_eor, run_sum, run_mov, run_cfinv, run_movz, run_ands,
      run_logic (op := .orr) (h := by decide), run_logic (op := .eor) (h := by decide)] <;>
    refine ⟨_, rfl, ⟨?_, ?_, ?_, ?_, ?_⟩, ?_⟩ <;>
    simp only [hp, ha, hr, hs, get_toGeneral_zero, get_setSum, get_setFlags, get_flip, pf_ne_af, af_ne_pf, scratch_ne, scratch_ne_host,
      flags_toGeneral, flags_setSum, flags_setFlags, flags_flip, compat_toGeneral, compat_setSum,
      compat_setFlags, compat_flip, memory_toGeneral, memory_setSum, memory_setFlags, memory_flip,
      pf_ne, af_ne, ne_pf, ne_af, host_eq, ↓reduceIte, Bool.false_eq_true, h.reg, narrowed, h.plain,
      (adds_64 _ _ g.flags).1, (adds_64 _ _ g.flags).2, (subs_64 _ _ g.flags).1, (subs_64 _ _ g.flags).2,
      (adds_32 _ _ g.flags).1, (adds_32 _ _ g.flags).2, (subs_32 _ _ g.flags).1, (subs_32 _ _ g.flags).2] <;>
    (try intro i) <;>
    simp [Op.exec, Alu.compute, Guest.set, AluOp.apply, logicResult, addFlags, subFlags, resultFlags, nzcv,
      flagsOfLogic, Logic.apply, Bits.msb, Bits.bit, widthOf, BitVec.getLsbD_xor, BitVec.getLsbD_setWidth,
      parity_setWidth, zero_setWidth] <;>
    first
    | (apply parity_of; intro i hi
       have : i < 32 := by omega
       have : i < 64 := by omega
       simp [*, BitVec.getLsbD_setWidth, BitVec.getLsbD_and, BitVec.getLsbD_or, BitVec.getLsbD_xor]; done)
    | (apply parity_of; intro i hi; congr 1; bv_decide)
    | (simp only [← BitVec.setWidth_or, ← BitVec.setWidth_and, ← BitVec.setWidth_xor, zero_setWidth]; done)
    | (rw [Bool.eq_iff_iff]; simp only [beq_iff_eq]; constructor <;> intro e <;> bv_decide)
  · cases wide <;> simp only [Op.template, run, run_mov] <;>
    refine ⟨_, rfl, ⟨?_, ?_, ?_, ?_, ?_⟩, ?_⟩ <;>
    simp only [hp, ha, hr, flags_toGeneral, compat_toGeneral, memory_toGeneral, ne_pf, ne_af, host_eq,
      ↓reduceIte, Bool.false_eq_true, h.reg, narrowed, h.plain] <;>
    (try intro i) <;>
    simp [Op.exec, Guest.set, h.nzcv, h.pf, h.af, Holds.reg h]

/-- A block of these instructions: running the concatenated templates ends related to running the instructions
one after another in the x86 model, with memory untouched. -/
theorem block (ops : List Op) (g : Guest) (t : State) (h : Holds g t) :
    ∃ t', run (ops.flatMap Op.template) t = some t' ∧ Holds (ops.foldl (fun g op => op.exec g) g) t' ∧
      t'.memory = t.memory := by
  induction ops generalizing g t with
  | nil => exact ⟨t, rfl, h, rfl⟩
  | cons op ops ih =>
    obtain ⟨t₁, r₁, h₁, m₁⟩ := op.simulates g t h
    obtain ⟨t₂, r₂, h₂, m₂⟩ := ih (op.exec g) t₁ h₁
    refine ⟨t₂, ?_, h₂, m₂.trans m₁⟩
    rw [List.flatMap_cons, run_append, r₁, Option.bind_some, r₂]

end Translation
