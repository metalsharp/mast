-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Baseline
import X86.Insn.Instr
import X86.Machine.Request
import X86.Chip.Standing

/-! Runs single instructions in the model. A line of the input has, in hexadecimal: the bytes, the sixteen
registers, RFLAGS, MXCSR, the sixteen vector registers, 64 bytes of memory, and of x87 the control word, the status
word, a bit for each register in use, and the eight registers. The answer has why it stopped,
RIP, and the same again, with 192 bytes of memory. It comes twice: the undefined results are all zeros in the
first and all ones in the second, so what differs is undefined.

With the argument 32 the instructions are those of a 32-bit program, below 4 GB, with a table of the segments that
Windows has for one. -/

open X86 X86.Insn X86.Decode

/-- Where the code and the data are. -/
def codeAt (narrow : Bool) : Nat := if narrow then 0x40001000 else 0x800001000
def dataAt (narrow : Bool) : Nat := if narrow then 0x40003000 else 0x800003000
/-- The 192 bytes that an answer shows, of which the test gives the 64 in the middle. -/
def shownAt (narrow : Bool) : Nat := dataAt narrow + 0x800 - 64

/-- The table of segments of a 32-bit program, eight bytes each: its code at 20, data at 28, 64-bit code at 30, and
at 50 the data that FS has. -/
def segmentsAt : Nat := 0xFFFE0000
def segments (a : Nat) : Nat :=
  let entry := match (a - segmentsAt) / 8 with
    | 4 => 0xCFFB000000FFFF
    | 5 => 0xCFF3000000FFFF
    | 6 => 0xAFFB000000FFFF
    | 10 => 0x40CFF3003000FFFF
    | _ => 0
  entry / 256 ^ (a % 8) % 256

/-- As the interpreter estimates: the exact quotient to 12 bits. -/
def estimated (root : Bool) (x : Nat) : Nat :=
  let t := Ieee.single
  let c := Mxcsr.flushing
  let below : Bits 32 := if root then (Ieee.unary t c (Ieee.sqrt t) (Bits.ofNat 32 x)).value else Bits.ofNat 32 x
  let exact : Bits 32 := (Ieee.binary t c (Ieee.div t) (Bits.ofNat 32 0x3F800000) below).value
  (exact.toNat + 0x400) / 0x800 * 0x800 % 2 ^ 32

def processor (ones : Bool) : CpuModel where
  vendor := .intel
  cpuid leaf _ :=
    if leaf = 0 then ⟨1, Vendor.intel.signature, 0, 0⟩
    else if leaf = 1 then ⟨0, 0, 0, 0⟩
    else ⟨0, 0, 0, 0⟩
  result f width inputs := match f, inputs with
    | .rcp, x :: _ => Bits.ofNat width (estimated false x)
    | .rsqrt, x :: _ => Bits.ofNat width (estimated true x)
    | .looseFunctions, _ => 0
    -- How far a partial remainder goes is the processor's choice. This is the interpreter's.
    | .remainderStep, gap :: _ => Bits.ofNat width (gap % 32)
    | _, _ => if ones then Bits.allOnes width else 0
  lacksMsr _ := false
  features f := f ∈ features
  vmx := .absent

def profile : Profile := Vendor.intel.profile

def system (narrow : Bool) : SystemRegs :=
  { ldtr := .empty (.null ring0), tr := ⟨.empty (.null ring0), .b32⟩
    gdtr := ⟨Bits.ofNat 64 (if narrow then segmentsAt else 0), 0x57#16⟩, idtr := ⟨0#64, 0xFFF#16⟩, cpl := ring3
    cr0 := .ofBits 0x80050033#64, cr2 := 0#64, cr3 := ⟨0#12, .ofNat 40 0, false, false⟩
    cr4 := Cr4.ofBits 0x620#64, cr8 := 0#4, xcr0 := (Xcr0.ofBits 1#64).get rfl
    xss := 0#64, xfd := 0#64, xfdErr := 0#64, efer := .known 0xD01#64, debug := .initial
    star := .ofBits 0#64, lstar := 0#64, cstar := 0#64, fmask := 0#64, kernelGsBase := 0#64
    sysenter := ⟨.null ring0, 0#64, 0#64, 0#16⟩, tscAux := 0#32, tscAdjust := 0#64, pat := 6#64
    pkrs := 0#32, pasid := 0#64, userMsrCtl := 0#64
    cet := .initial, fred := .initial, uintr := .initial, virt := .initial }

structure Memory where
  bytes : Array UInt8
  narrow : Bool

def Memory.has (m : Memory) (a : Nat) : Bool :=
  dataAt m.narrow ≤ a && a < dataAt m.narrow + 0x1000 || m.narrow && segmentsAt ≤ a && a < segmentsAt + 0x58

def Memory.get (m : Memory) (a : Nat) : Nat :=
  let shown := shownAt m.narrow
  if shown ≤ a && a < shown + 192 then (m.bytes[a - shown]!).toNat
  else if m.narrow && segmentsAt ≤ a && a < segmentsAt + 0x58 then segments a else 0

def Memory.set (m : Memory) (a v : Nat) : Memory :=
  let shown := shownAt m.narrow
  if shown ≤ a && a < shown + 192 then { m with bytes := m.bytes.set! (a - shown) (UInt8.ofNat v) } else m

def Memory.read (m : Memory) (loc : Loc) : Nat := loc.foldr (fun a n => n * 256 + m.get a) 0
def Memory.write (m : Memory) (bytes : Bytes) : Memory := bytes.foldl (fun m b => m.set b.1 b.2.toNat) m

inductive Ending
  | done | fault (code : Nat) | other (why : String)

deriving instance Inhabited for Ending

structure Situation where
  regs : Regs
  memory : Memory

/-- Carries out what the instruction asks for. Where the model leaves a choice, this takes the usual way. -/
partial def finish [Inhabited Situation] (s : Situation) : Prog Regs → Ending × Situation
  | .ret r => (.done, { s with regs := r })
  | .exit .resume => (.done, s)
  | .exit (.stop _) => (.other "stops", s)
  | .exit (.stuck _) => (.other "stuck", s)
  | .exit (.raise e) => (.fault e.vector.toNat, s)
  | .ask (.any _) k => finish s (k 0)
  | .ask (.choice d) k => finish s (k ((profile d).pick false))
  | .ask (.translate la _) k =>
    finish s (k (if s.memory.has la.toNat then .ok la.toNat else .pageFault .notPresent))
  | .ask (.load loc) k => finish s (k (Bits.ofNat _ (s.memory.read loc)))
  | .ask (.store _ bytes) k => finish { s with memory := s.memory.write bytes } (k ())
  | .ask (.rmw _ loc f) k =>
    let old := Bits.ofNat _ (s.memory.read loc)
    finish { s with memory := s.memory.write (loc.place (f old)) } (k old)
  | .ask (.fence _) k => finish s (k ())
  | .ask (.persist f) k => finish { s with regs := f s.regs } (k ())
  | .ask _ _ => (.other "asks", s)

/-- A repeated string instruction may come back to itself after each element. -/
partial def execute [Inhabited Situation] (cpu : CpuModel) (i : Instr) (length : Nat) (s : Situation) (turns : Nat := 0) :
    Ending × Situation :=
  let entered := { s.regs with rip := s.regs.rip + Bits.ofNat 64 length }
  match finish s ((i.dispatch ⟨cpu, s.regs⟩ entered).bind fun x => .ret x.2) with
  | (.done, t) =>
    if t.regs.rip.toNat == codeAt s.memory.narrow && i matches .string _ && turns < 5000 then execute cpu i length t (turns + 1)
    else (.done, t)
  | x => x

def parseHex (s : String) : Nat :=
  s.foldl (fun n c => n * 16 + if c.isDigit then c.toNat - 48 else c.toNat - 87) 0

def hexDigits (n width : Nat) : String :=
  let digits := Nat.toDigits 16 n
  String.ofList (List.replicate (width - digits.length) '0' ++ digits)

def parseBytes (s : String) : List Nat :=
  let rec go : List Char → List Nat
    | a :: b :: rest => parseHex (String.ofList [a, b]) :: go rest
    | _ => []
  go s.toList

def situation (fields : Array String) (narrow : Bool) : Situation :=
  let number := fun i => parseHex fields[i]!
  let gpr := (List.range 16).foldl (fun (t : Table Gpr (Bits 64)) i => t.set (Gpr.ofNumber i) (Bits.ofNat 64 (number (1 + i)))) (Table.const 0)
  let vec := (List.range 16).foldl (fun (t : Table VReg (Bits 512)) i => t.set (Bits.ofNat 5 i) (Bits.ofNat 512 (number (19 + i)))) (Table.const 0)
  let data := Segment.flatData (.ofBits 0x2B#16) ring3
  let given := (parseBytes fields[35]!).map UInt8.ofNat
  let zeros := List.replicate 64 (0 : UInt8)
  let x87 : X87 :=
    { X87.initial with
      reg := Table.ofFn fun r => Bits.ofNat 80 (number (39 + r.toNat))
      inUse := Table.ofFn fun r => (number 38).testBit r.toNat
      control := X87Control.ofBits (Bits.ofNat 16 (number 36)), status := X87Status.ofBits (Bits.ofNat 16 (number 37)) }
  let user : UserRegs :=
    { gpr := gpr, rip := Bits.ofNat 64 (codeAt narrow), flags := .ofBits (Bits.ofNat 64 (number 17))
      systemFlags := .ofBits (Bits.ofNat 64 (number 17))
      cs := if narrow then .flatCode32 (.ofBits 0x23#16) ring3 else .flatCode64 (.ofBits 0x33#16) ring3
      ss := data, ds := data, es := data
      fs := { data with
        selector := .ofBits (if narrow then 0x53#16 else 0x2B#16)
        base := Bits.ofNat 64 (if narrow then dataAt true else 0x40) }
      gs := { data with base := Bits.ofNat 64 0x20 }
      vec := vec, mask := .const 0#64, x87 := x87, mxcsr := .ofBits (Bits.ofNat 32 (number 18))
      tiles := .initial, pkru := 0#32, ssp := 0#64 }
  ⟨⟨user, system narrow, .initial⟩, ⟨(zeros ++ given ++ zeros).toArray, narrow⟩⟩

def shown (x : Ending × Situation) : String :=
  let why := match x.1 with
    | .done => "done"
    | .fault n => s!"fault{n}"
    | .other s => s
  let r := x.2.regs
  " ".intercalate <| [why, hexDigits r.rip.toNat 16]
    ++ (List.range 16).map (fun i => hexDigits (r.gpr.get (Gpr.ofNumber i)).toNat 16)
    ++ [hexDigits r.rflags.toNat 16, hexDigits r.mxcsr.toBits.toNat 8]
    ++ (List.range 16).map (fun i => hexDigits ((r.vec.get (Bits.ofNat 5 i)).toNat % 2 ^ 128) 32)
    ++ [String.join (x.2.memory.bytes.toList.map fun b => hexDigits b.toNat 2)]
    ++ [hexDigits r.x87.control.toBits.toNat 4, hexDigits r.x87.statusWord.toNat 4, hexDigits r.x87.shortTags.toNat 2]
    ++ (List.range 8).map (fun i => hexDigits (r.x87.reg.get (Bits.ofNat 3 i)).toNat 20)

instance : Inhabited Situation := ⟨situation (Array.replicate 47 "0") false⟩

def answer (narrow : Bool) (line : String) : String :=
  let fields := (line.splitOn " ").toArray
  let bytes := (parseBytes fields[0]!).map (Bits.ofNat 8)
  match decoded bytes narrow with
  | .error e => s!"undecoded {e}"
  | .ok (i, n) =>
    let s := situation fields narrow
    let a := shown (execute (processor false) i n s)
    let b := shown (execute (processor true) i n s)
    if a == b then a else a ++ "|" ++ b

partial def main (arguments : List String) : IO Unit := do
  let input ← IO.getStdin
  let output ← IO.getStdout
  let rec go : IO Unit := do
    let line ← input.getLine
    unless line.isEmpty do
      output.putStrLn (answer (arguments == ["32"]) line.trimAsciiEnd.toString)
      go
  go
