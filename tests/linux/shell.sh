# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
# Programs of a Linux system together: pipes, subshells, a signal and a file.
set -e
file=/tmp/mast-shell.$$
trap 'rm -f $file' EXIT
seq 100000 | sort -r | sort -n | sha256sum > $file 2>/dev/null || { file=./mast-shell.$$; seq 100000 | sort -r | sort -n | sha256sum > $file; }
[ "$(seq 100000 | sha256sum)" = "$(cat $file)" ]
[ "$( (kill -TERM $(sh -c 'echo $PPID'); echo no) 2>/dev/null || echo $?)" = 143 ]
i=0; for f in 1 2 3 4 5; do i=$((i + $(expr $f \* 2))); done; [ $i = 30 ]
echo "$(seq 100000 | wc -l) $(seq 100000 | tail -n 1)"
