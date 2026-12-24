#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/fuzz/forever.sh [MINUTES]: gives Mast damaged files, round after round, until Control-C or for that long. It goes on where it
# stopped the last time. Files for Windows' readers, tests/fuzz/files.c, take turns with programs and registries, tests/fuzz/run.sh.
# What makes Mast fail is written to build/fuzz/found/, a line each with how to see it again. MAST names another build's tool to test,
# JOBS how many run at once, FILES how many of a kind each round has.
set -uo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/fuzz out=$PWD/build/fuzz minutes=${1:-0} jobs=${JOBS:-3} files=${FILES:-20000}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
work=$out/work; mkdir -p "$work" "$out/found"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_CHOICES=none MAST_LOGS=none MAST_ALERT_ANSWER=no
x86_64-w64-mingw32-gcc -O1 "$here/files.c" -o "$work/files.exe" -lmsi -lsetupapi -lole32 -loleaut32 -luuid -lcrypt32 -lgdi32 -lshell32 -ldxguid || exit 1
# Whole files to start from: text here, and what the other suites made, as far as they ran before.
cat > "$work/hlsl" <<'H'
Texture2D t : register(t0); SamplerState s : register(s0);
cbuffer c : register(b0) { float4x4 m; float4 a[4]; int n; };
struct In { float4 p : SV_Position; float2 uv : TEXCOORD0; float3 v : NORMAL; };
#define TWICE(x) ((x) * 2)
float3 light(float3 n, float3 l) { return saturate(dot(normalize(n), l)).xxx; }
float4 main(In i) : SV_Target {
  float4 sum = 0;
  for (int k = 0; k < 4; k++) { if (k == n) continue; sum += a[k] * i.uv.xyxy; }
  float4 x = t.Sample(s, i.uv) * TWICE(sum);
  [branch] if (x.a < 0.5) discard;
  return mul(m, float4(light(i.v, float3(0, 1, 0)) + x.rgb, 1));
}
H
cp "$work/hlsl" "$work/dxbc"
printf '%s' '{\rtf1\ansi\deff0{\fonttbl{\f0\fswiss Arial;}{\f1 Times;}}{\colortbl;\red255\green0\blue0;}\f0\fs24 Hello \b bold\b0 \i it\i0 {\cf1 red}\par\pard\qc\li200 center\par {\field{\*\fldinst HYPERLINK "http://a"}{\fldrslt link}}\u8364?\tab\bullet {\pict\wmetafile8\picw10\pich10 0100}\trowd\cellx1000\intbl a\cell\row\pard end}' > "$work/rtf"
printf '[Version]\r\nSignature="$Windows NT$"\r\nProvider=%%maker%%\r\n[DefaultInstall]\r\nCopyFiles=files\r\nAddReg=keys\r\n[files]\r\na.dll,,,2\r\n[keys]\r\nHKLM,"Software\\Test","a b",0x10001,1,2,"3""4" ; what\r\n[Strings]\r\nmaker="Some one"\r\nlong="a\\\r\nb"\r\n' > "$work/inf"
cat > "$work/xml" <<'X'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE a [<!ENTITY e "an &#x20AC; entity"><!ELEMENT a ANY>]>
<!-- a comment --><a xmlns="urn:a" xmlns:b="urn:b" c="1 &lt; 2"><b:d e='"'>text &e; &amp; more</b:d><![CDATA[<raw>]]><?go on?><f/><f><g h="i">j</g></f></a>
X
from() { [ -e "build/tests/$2" ] && cp "build/tests/$2" "$work/$1" || echo "no $1: build/tests/$2 isn't there yet"; }
from bmp gdiplus64/one.bmp; from ico gui/gui.ico; from ttf gui-drawing/boxes-bold.ttf; from wav media32/tone.wav; from msi msi/windows.msi
from stg msi/windows.msi; from cab msi/two.cab; from cert narrow-both/made.cat; from pfx narrow-both/made.pfx
printf '\x4c\0\0\0\x01\x14\x02\0\0\0\0\0\xc0\0\0\0\0\0\0\x46\x9c\0\0\0' > "$work/lnk"; head -c 52 /dev/zero >> "$work/lnk"
printf '\x04\0t\0e\0x\0t\0\x02\0a\0b\0\x02\0c\0d\0\x03\0e\0 \0f\0\x05\0i\0.\0i\0c\0o\0\0\0\0\0' >> "$work/lnk"
kinds=(bmp cab cert dxbc hlsl ico inf lnk msi pfx rtf stg ttf wav xml)
one() { # KIND FIRST COUNT
  local said code; said=$(cd "$work" && perl -e 'alarm 600; exec { $ARGV[0] } @ARGV' "$mast" run files.exe "$1" "$1" "$2" "$3" 2>&1); code=$?
  if [ $code != 0 ]; then
    { date '+%F %T'; echo "MAST=$mast; cd $work; run files.exe $1 $1 $2 $3: ended with $code"; tail -3 <<< "$said"; echo; } >> "$out/found/$1.txt"
    echo "$1: a fault among $2 to $(($2 + $3)), see build/fuzz/found/$1.txt"
  fi
}
round=$(cat "$out/round" 2> /dev/null || echo 0) begun=$SECONDS before=$(cat "$out"/found/* 2> /dev/null | wc -l)
trap 'echo; echo "stopped in round $round"; exit 130' INT
while [ "$minutes" = 0 ] || [ $((SECONDS - begun)) -lt $((minutes * 60)) ]; do
  for kind in "${kinds[@]}"; do
    [ -e "$work/$kind" ] || continue
    while [ "$(jobs -rp | wc -l)" -ge "$jobs" ]; do wait -n 2> /dev/null || sleep 0.2; done
    one "$kind" $((round * files)) "$files" &
  done
  wait
  bash "$here/run.sh" "${PROGRAMS:-300}" $((round + 1)) > "$out/programs.log" 2>&1 || { { date '+%F %T'; echo "tests/fuzz/run.sh ${PROGRAMS:-300} $((round + 1))"; tail -5 "$out/programs.log"; echo; } >> "$out/found/programs.txt"; echo "programs: a fault, see build/fuzz/found/programs.txt"; }
  round=$((round + 1)); echo $round > "$out/round"
  echo "round $round: $((${#kinds[@]} * files)) files and the programs, after $(((SECONDS - begun) / 60)) min"
done
[ "$(cat "$out"/found/* 2> /dev/null | wc -l)" = "$before" ] && echo "fuzz: nothing found"
