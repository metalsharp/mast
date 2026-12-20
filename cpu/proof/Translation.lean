-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Translation.Flags
import Translation.Block
import Translation.Host
import Translation.Simulation

/-! The axioms the theorems rest on: Lean's own three, and `Lean.ofReduceBool` where `bv_decide` checked a
bit-blasted formula with its compiled checker. -/
#print axioms Translation.block
