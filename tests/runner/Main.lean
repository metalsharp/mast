-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
import Lean.Data.Json

/-! Runs the conformance tests and compares what each export did with what its page says.

`conformance ROOT [NAME …]` runs the programs that `tests/conformance/build.sh` made, or those named, each in a
container of its own. A program writes a line for each field: the export, another page than the table's, the case, the
line of the source, the field, what came, and what the page says, with tabs between. The last line is `end`.

A difference is a failure, unless `signatures/deviations` has it with a reason. The report has a row for each export
of the signature table: its status, how many fields were compared, and its page. -/

open Lean System

structure Field where
  program : String
  name : String
  page : String
  case : String
  line : String
  field : String
  got : String
  wanted : String

structure Export where
  status : String
  doc : String
  libraries : List String

def parse (program line : String) : Option Field :=
  match line.splitOn "\t" with
  | [name, page, case, number, field, got, wanted] => some { program, name, page, case, line := number, field, got, wanted }
  | _ => none

/-- What a program compared, and why it didn't come to its end if it didn't. -/
def run (root : FilePath) (program : String) : IO (Array Field × Option String) := do
  let out := root / "build" / "tests" / "conformance"
  let place := out / "containers" / program
  if ← place.pathExists then IO.FS.removeDirAll place
  IO.FS.createDirAll place
  -- MAST names the package to test, as for the suites in bash.
  let mast := (← IO.getEnv "MAST").getD (root / "build" / "mast.framework" / "Helpers" / "mast").toString
  let result ← IO.Process.output {
    cmd := mast
    args := #["run", (out / s!"{program}.exe").toString]
    env := #[("MAST_CONTAINERS", some place.toString)] }
  let lines := ((result.stdout.replace "\r\n" "\n").splitOn "\n").filter (· != "")
  let fields := (lines.filterMap (parse program)).toArray
  let odd := lines.filter fun line => line != "end" && (parse program line).isNone
  let why :=
    if result.exitCode != 0 then some s!"exit code {result.exitCode}. {result.stderr}"
    else if lines.getLast? != some "end" then some s!"it didn't come to its end. {result.stderr}"
    else if let line :: _ := odd then some s!"a line that isn't a field: {line}"
    else none
  return (fields, why)

def readTable (root : FilePath) : IO (Std.HashMap String Export) := do
  let json ← IO.ofExcept (Json.parse (← IO.FS.readFile (root / "build" / "signatures.json")))
  let mut table := {}
  for row in ← IO.ofExcept json.getArr? do
    let text (key : String) := (row.getObjValAs? String key).toOption.getD ""
    let name := text "name"
    let old := (table.get? name).map (·.libraries) |>.getD []
    table := table.insert name { status := text "status", doc := text "page", libraries := text "dll" :: old }
  return table

/-- The differences that are meant: the export, the case, the field and the reason, with tabs between. -/
def readDeviations (root : FilePath) : IO (Std.HashMap (String × String × String) String) := do
  let mut found := {}
  for line in (← IO.FS.readFile (root / "signatures" / "deviations")).splitOn "\n" do
    if line.startsWith "#" || line.isEmpty then continue
    match line.splitOn "\t" with
    | [name, case, field, reason] => found := found.insert (name, case, field) reason
    | _ => throw <| IO.userError s!"signatures/deviations: {line}"
  return found

def main (arguments : List String) : IO UInt32 := do
  let root :: names := arguments | do
    IO.eprintln "conformance ROOT [NAME …]"
    return 2
  let root : FilePath := root
  let out := root / "build" / "tests" / "conformance"
  let programs ← if names.isEmpty then do
      let all ← out.readDir
      pure ((all.filter (·.path.extension == some "exe")).map (·.path.fileStem.getD "")).toList.mergeSort
    else pure names
  let table ← readTable root
  let deviations ← readDeviations root
  let mut count : Std.HashMap String Nat := {}
  let mut (compared, different, meant, broken) := (0, 0, 0, 0)
  for program in programs do
    let (fields, why) ← run root program
    for f in fields do
      compared := compared + 1
      count := count.insert f.name (count.getD f.name 0 + 1)
      let some row := table.get? f.name | do
        IO.println s!"{program}:{f.line}: the table has no {f.name}"
        broken := broken + 1
      if f.got != f.wanted then
        if deviations.contains (f.name, f.case, f.field) then meant := meant + 1
        else
          different := different + 1
          IO.println s!"{program}:{f.line}: {f.name}, {f.case}: {f.field} is {f.got}, not {f.wanted}\n    {if f.page.isEmpty then row.doc else f.page}"
    if let some why := why then
      broken := broken + 1
      IO.println s!"{program}: {why}"
    IO.println s!"{program}: {fields.size} fields"
  let mut report := "export\tstatus\tfields\tpage\tlibraries\n"
  for (name, row) in table.toArray.qsort (·.1 < ·.1) do
    let n := count.getD name 0
    report := report ++ s!"{name}\t{row.status}\t{n}\t{row.doc}\t{" ".intercalate row.libraries.reverse}\n"
    if names.isEmpty && row.status == "conformant" && n == 0 then
      broken := broken + 1
      IO.println s!"{name} is marked conformant and has no test"
  IO.FS.writeFile (out / "report.txt") report
  IO.println s!"conformance: {compared} fields of {count.size} exports compared, {different} differ, {meant} deviate as listed, {broken} other problems"
  return if different + broken == 0 then 0 else 1
