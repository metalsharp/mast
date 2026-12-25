#!/bin/bash
# Printing, with a made-up printer (MAST_PRINT) in place of the Mac's, whose documents land in a folder.
set -euo pipefail
cd "$(dirname "$0")/../.."
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast} out=${OUT:-$PWD/build/tests/printing}
mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null
for bits in ${BITS:-64 32}; do
  compiler=$([ "$bits" = 64 ] && echo x86_64-w64-mingw32-g++ || echo i686-w64-mingw32-g++)
  d="$out/$bits"
  mkdir -p "$d"
  find "$d" -name 'job-*' -delete; find "$d" -name '*.pdf' -delete
  : > "$d/log"
  "$compiler" -O2 -Wall -Wno-write-strings -static tests/printing/program.cpp -o "$d/program.exe" -lwinspool -lcomdlg32 -lgdi32
  export MAST_PRINT="$d" MAST_PANEL_ANSWER="$d/asked.pdf"
  (cd "$d" && MAST_PRINT_ANSWER='copies=2;from=2;to=9;paper=9;landscape=1' "$mast" run program.exe && MAST_PRINT_ANSWER= "$mast" run program.exe cancel)
  [ "$(cat "$d/job-1.raw")" = '^XA^FDMast^XZ' ]
  grep -q '^Mast Test Printer: Two pages, 2 pages, 1 copies' <(tr _ " " < "$d/log")
  for f in job-2.pdf named.pdf asked.pdf; do [ "$(head -c 5 "$d/$f")" = %PDF- ]; done
  echo "printing, $bits bits: passed"
done
