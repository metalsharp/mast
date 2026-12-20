-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import X86.Arith.Scalar
import Arm64.Integer
import Std.Tactic.BVDecide

/-! The flags of arm64's sums and differences are those of x86's, with C as x86 has it after `cfinv` for a
difference. The facts are for the two widths that the templates use, 32 and 64 bits. -/

namespace Translation
open X86 X86.Insn

/-- x86's sign, zero, carry and overflow flags as NZCV. -/
def nzcv (f : X86.Flags) : Arm64.Flags := ⟨f.sf, f.zf, f.cf, f.of⟩

theorem ofNat_add {w : Nat} (a b : BitVec w) : BitVec.ofNat w (a.toNat + b.toNat) = a + b := by
  apply BitVec.eq_of_toNat_eq; simp

theorem ofNat_sub {w : Nat} (a b : BitVec w) : BitVec.ofNat w (a.toNat + (~~~b).toNat + 1) = a - b := by
  apply BitVec.eq_of_toNat_eq
  simp only [BitVec.toNat_ofNat, BitVec.toNat_not, BitVec.toNat_sub]
  have := b.isLt
  congr 1
  omega

theorem carry_add {w : Nat} (a b : BitVec w) : decide (2 ^ w ≤ a.toNat + b.toNat) = a.uaddOverflow b := by
  simp [BitVec.uaddOverflow]

theorem carry_sub {w : Nat} (a b : BitVec w) :
    decide (2 ^ w ≤ a.toNat + (~~~b).toNat + 1) = !decide (a < b) := by
  have := b.isLt
  simp only [BitVec.toNat_not, BitVec.lt_def]
  by_cases h : a.toNat < b.toNat <;> simp [h] <;> omega

theorem sum_differs_64 (a b : BitVec 64) : (a.toInt + b.toInt != (a + b).toInt) = a.saddOverflow b := by
  have := BitVec.le_two_mul_toInt (x := a); have := BitVec.two_mul_toInt_lt (x := a)
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  simp only [BitVec.toInt_add, BitVec.saddOverflow, Int.bmod_def]
  rw [Bool.eq_iff_iff]
  simp only [bne_iff_ne, ne_eq, Bool.or_eq_true, decide_eq_true_eq]
  split <;> omega

theorem toInt_not_64 (b : BitVec 64) : (~~~b).toInt = -b.toInt - 1 := by
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  have := BitVec.le_two_mul_toInt (x := ~~~b); have := BitVec.two_mul_toInt_lt (x := ~~~b)
  have h : ~~~b + b = -1 := by bv_decide
  have := congrArg BitVec.toInt h
  have one : (-1 : BitVec 64).toInt = -1 := by decide
  rw [one, BitVec.toInt_add, Int.bmod_def] at this
  split at this <;> omega

theorem difference_differs_64 (a b : BitVec 64) :
    (a.toInt + (~~~b).toInt + 1 != (a - b).toInt) = a.ssubOverflow b := by
  have := BitVec.le_two_mul_toInt (x := a); have := BitVec.two_mul_toInt_lt (x := a)
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  rw [toInt_not_64]
  simp only [BitVec.toInt_sub, BitVec.ssubOverflow, Int.bmod_def]
  rw [Bool.eq_iff_iff]
  simp only [bne_iff_ne, ne_eq, Bool.or_eq_true, decide_eq_true_eq]
  split <;> omega

/-- x86's flags of a sum, from arm64's. -/
theorem add_flags_64 (a b : BitVec 64) (f : X86.Flags) :
    (⟨(a + b).msb, a + b == 0, decide (2 ^ 64 ≤ a.toNat + b.toNat), a.toInt + b.toInt != (a + b).toInt⟩ :
      Arm64.Flags) = nzcv (addFlags a b (a + b) f) := by
  rw [carry_add, sum_differs_64, BitVec.uaddOverflow_eq, BitVec.saddOverflow_eq]
  simp only [nzcv, addFlags, resultFlags, Bits.msb, Bits.bit, Arm64.Flags.mk.injEq, Nat.reduceSub]
  refine ⟨?_, ?_, ?_, ?_⟩ <;> (try unfold Bits) <;> bv_decide

/-- x86's flags of a difference, from arm64's, but for C. -/
theorem sub_flags_64 (a b : BitVec 64) (f : X86.Flags) :
    (⟨(a - b).msb, a - b == 0, !decide (2 ^ 64 ≤ a.toNat + (~~~b).toNat + 1),
      a.toInt + (~~~b).toInt + 1 != (a - b).toInt⟩ : Arm64.Flags) = nzcv (subFlags a b (a - b) f) := by
  rw [carry_sub, difference_differs_64, BitVec.ssubOverflow_eq]
  simp only [nzcv, subFlags, resultFlags, Bits.msb, Bits.bit, Arm64.Flags.mk.injEq, Bool.not_not, Nat.reduceSub]
  refine ⟨?_, ?_, ?_, ?_⟩ <;> (try unfold Bits) <;> bv_decide

theorem sum_differs_32 (a b : BitVec 32) : (a.toInt + b.toInt != (a + b).toInt) = a.saddOverflow b := by
  have := BitVec.le_two_mul_toInt (x := a); have := BitVec.two_mul_toInt_lt (x := a)
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  simp only [BitVec.toInt_add, BitVec.saddOverflow, Int.bmod_def]
  rw [Bool.eq_iff_iff]
  simp only [bne_iff_ne, ne_eq, Bool.or_eq_true, decide_eq_true_eq]
  split <;> omega

theorem toInt_not_32 (b : BitVec 32) : (~~~b).toInt = -b.toInt - 1 := by
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  have := BitVec.le_two_mul_toInt (x := ~~~b); have := BitVec.two_mul_toInt_lt (x := ~~~b)
  have h : ~~~b + b = -1 := by bv_decide
  have := congrArg BitVec.toInt h
  have one : (-1 : BitVec 32).toInt = -1 := by decide
  rw [one, BitVec.toInt_add, Int.bmod_def] at this
  split at this <;> omega

theorem difference_differs_32 (a b : BitVec 32) :
    (a.toInt + (~~~b).toInt + 1 != (a - b).toInt) = a.ssubOverflow b := by
  have := BitVec.le_two_mul_toInt (x := a); have := BitVec.two_mul_toInt_lt (x := a)
  have := BitVec.le_two_mul_toInt (x := b); have := BitVec.two_mul_toInt_lt (x := b)
  rw [toInt_not_32]
  simp only [BitVec.toInt_sub, BitVec.ssubOverflow, Int.bmod_def]
  rw [Bool.eq_iff_iff]
  simp only [bne_iff_ne, ne_eq, Bool.or_eq_true, decide_eq_true_eq]
  split <;> omega

/-- x86's flags of a sum, from arm64's. -/
theorem add_flags_32 (a b : BitVec 32) (f : X86.Flags) :
    (⟨(a + b).msb, a + b == 0, decide (2 ^ 32 ≤ a.toNat + b.toNat), a.toInt + b.toInt != (a + b).toInt⟩ :
      Arm64.Flags) = nzcv (addFlags a b (a + b) f) := by
  rw [carry_add, sum_differs_32, BitVec.uaddOverflow_eq, BitVec.saddOverflow_eq]
  simp only [nzcv, addFlags, resultFlags, Bits.msb, Bits.bit, Arm64.Flags.mk.injEq, Nat.reduceSub]
  refine ⟨?_, ?_, ?_, ?_⟩ <;> (try unfold Bits) <;> bv_decide

/-- x86's flags of a difference, from arm64's, but for C. -/
theorem sub_flags_32 (a b : BitVec 32) (f : X86.Flags) :
    (⟨(a - b).msb, a - b == 0, !decide (2 ^ 32 ≤ a.toNat + (~~~b).toNat + 1),
      a.toInt + (~~~b).toInt + 1 != (a - b).toInt⟩ : Arm64.Flags) = nzcv (subFlags a b (a - b) f) := by
  rw [carry_sub, difference_differs_32, BitVec.ssubOverflow_eq]
  simp only [nzcv, subFlags, resultFlags, Bits.msb, Bits.bit, Arm64.Flags.mk.injEq, Bool.not_not, Nat.reduceSub]
  refine ⟨?_, ?_, ?_, ?_⟩ <;> (try unfold Bits) <;> bv_decide

/-! arm64's `adds` and `subs` in each width. -/

theorem adds_64 (a b : BitVec 64) (f : X86.Flags) :
    (Arm64.addWithCarry true false a b false).value = a + b ∧
    (Arm64.addWithCarry true false a b false).flags = nzcv (addFlags a b (a + b) f) := by
  simp only [Arm64.addWithCarry, if_true, Bool.false_eq_true, ite_false, Bool.toNat_false, Nat.add_zero,
    Int.natCast_zero, Int.add_zero, ofNat_add, BitVec.setWidth_eq]
  exact ⟨trivial, add_flags_64 a b f⟩

theorem subs_64 (a b : BitVec 64) (f : X86.Flags) :
    (Arm64.addWithCarry true true a b true).value = a - b ∧
    (Arm64.addWithCarry true true a b true).flags =
      { nzcv (subFlags a b (a - b) f) with c := !(subFlags a b (a - b) f).cf } := by
  simp only [Arm64.addWithCarry, if_true, Bool.toNat_true, ofNat_sub, BitVec.setWidth_eq, Int.natCast_one]
  refine ⟨trivial, ?_⟩
  have := sub_flags_64 a b f
  simp only [nzcv, Arm64.Flags.mk.injEq] at this ⊢
  obtain ⟨h1, h2, h3, h4⟩ := this
  refine ⟨h1, h2, ?_, h4⟩
  rw [← h3]; simp

theorem adds_32 (a b : BitVec 64) (f : X86.Flags) :
    (Arm64.addWithCarry false false a b false).value = (a.setWidth 32 + b.setWidth 32).setWidth 64 ∧
    (Arm64.addWithCarry false false a b false).flags =
      nzcv (addFlags (a.setWidth 32) (b.setWidth 32) (a.setWidth 32 + b.setWidth 32) f) := by
  simp only [Arm64.addWithCarry, Bool.false_eq_true, ite_false, Bool.toNat_false, Nat.add_zero,
    Int.natCast_zero, Int.add_zero, ofNat_add]
  exact ⟨trivial, add_flags_32 _ _ f⟩

theorem subs_32 (a b : BitVec 64) (f : X86.Flags) :
    (Arm64.addWithCarry false true a b true).value = (a.setWidth 32 - b.setWidth 32).setWidth 64 ∧
    (Arm64.addWithCarry false true a b true).flags =
      { nzcv (subFlags (a.setWidth 32) (b.setWidth 32) (a.setWidth 32 - b.setWidth 32) f) with
        c := !(subFlags (a.setWidth 32) (b.setWidth 32) (a.setWidth 32 - b.setWidth 32) f).cf } := by
  simp only [Arm64.addWithCarry, Bool.false_eq_true, ite_false, if_true, Bool.toNat_true, ofNat_sub,
    Int.natCast_one]
  refine ⟨trivial, ?_⟩
  have := sub_flags_32 (a.setWidth 32) (b.setWidth 32) f
  simp only [nzcv, Arm64.Flags.mk.injEq] at this ⊢
  obtain ⟨h1, h2, h3, h4⟩ := this
  refine ⟨h1, h2, ?_, h4⟩
  rw [← h3]; simp

end Translation
