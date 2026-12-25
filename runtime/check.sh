#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# runtime/check.sh: the API reaches the Mac only through its effects. So only these modules may name `host`: the
# effects on macOS and the runtime's own memory, the parts that run before or around the guest rather than in a
# call of the API, and the tests under fake effects.
set -euo pipefail
cd "$(dirname "$0")/src"
allowed=" check command dispatch fake host launch mac narrow narrow_process own start tables translations trials "
bad=0
for file in *.rt; do
  module=${file%.rt}
  if grep -q 'host::\|use crate::host' "$file" && [[ "$allowed" != *" $module "* ]]; then
    echo "runtime/src/$file names host, and only the effects may"; bad=1
  fi
done
# Rattle has no type for a parameter that is a closure over references, though rustc has, and says so only after half an hour.
if grep -nE 'impl Fn(Mut|Once)?\(.*&|: Fn(Mut|Once)?\([^)]*&' *.rt; then echo "Rattle doesn't take these closures"; bad=1; fi
# Nor does it compile a list made on the spot of parts of another one, or of slices that need `as`. It says so only at the very end.
if grep -nE '&\[[A-Z_]+\[|in \[b"[^]]*as &\[u8\]' *.rt; then echo "Rattle doesn't compile these lists"; bad=1; fi
# Nor a pointer made into a u64 in one step. By way of usize it does.
if grep -nE 'as_(mut_)?ptr\(\) as u64' *.rt; then echo "Rattle doesn't compile these casts: as usize as u64"; bad=1; fi
[ $bad = 0 ] && echo "runtime: only$allowed name host"
exit $bad
