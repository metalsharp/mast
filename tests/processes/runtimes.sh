#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/runtimes.sh: a game that has a Visual C++ 2008 runtime of its own gets that one, however it lies there. The real one
# ends the program with "R6034" unless an assembly's manifest is beside it or it is installed in C:\Windows\WinSxS: so a bare copy is
# installed there first. The DLL here is a stand-in that asks for the same two things. RUNTIMES names a folder with Microsoft's own,
# x86/msvc[rp]90.dll and amd64/msvc[rp]90.dll, to try those as well.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/runtimes}
rm -rf "${out:?}" && mkdir -p "$out"
export MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none MAST_ALERT_ANSWER=no MAST_ALERT_LOG=$out/alerts
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast} bad=0
cat > "$out/dll.c" <<'C'
#include <windows.h>
#include <string.h>
__declspec(dllexport) int stand_in(void) { return 1; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID p) {
    (void)p;
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    ACTCTX_SECTION_KEYED_DATA d = { sizeof d };
    WCHAR own[MAX_PATH], windows[MAX_PATH];
    GetModuleFileNameW(h, own, MAX_PATH);
    if (!FindActCtxSectionStringW(0, NULL, ACTIVATION_CONTEXT_SECTION_DLL_REDIRECTION, L"msvcr90.dll", &d)) return FALSE;
    if (!wcsnicmp(own, windows, GetSystemWindowsDirectoryW(windows, MAX_PATH))) return TRUE;
    wcscpy(wcsrchr(own, '\\') + 1, L"Microsoft.VC90.CRT.manifest");
    return GetFileAttributesW(own) != INVALID_FILE_ATTRIBUTES;
}
C
cat > "$out/game.c" <<'C'
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    HMODULE m = LoadLibraryA("msvcr90.dll");
    char p[MAX_PATH] = "nowhere";
    if (m) GetModuleFileNameA(m, p, sizeof p);
    printf("%s, %s\n", strstr(p, "WinSxS") ? "installed" : p, m ? "loaded" : "refused");
    HMODULE c = GetFileAttributesA("msvcp90.dll") == INVALID_FILE_ATTRIBUTES ? NULL : LoadLibraryA("msvcp90.dll");
    if (c) printf("its C++ library %s\n", GetProcAddress(c, "?_BADOFF@std@@3JB") || GetProcAddress(c, "?_BADOFF@std@@3_JB") ? "too" : "without what it has");
    return !m;
}
C
printf '<?xml version="1.0"?>\n<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"><assemblyIdentity type="win32" name="Microsoft.VC90.CRT" version="9.0.21022.8"/><file name="msvcr90.dll"/></assembly>\n' > "$out/crt.manifest"
printf '<?xml version="1.0"?>\n<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"><dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.VC90.CRT" version="9.0.21022.8"/></dependentAssembly></dependency></assembly>\n' > "$out/game.manifest"
printf '1 24 "%s/game.manifest"\n' "$out" > "$out/game.rc"
try() { # NAME WANTED: the game in the folder NAME, in a container of its own
  local got; got=$(cd "$out/$1" && MAST_CONTAINERS="$out/containers-$1" perl -e 'alarm 60; exec @ARGV' "$mast" run game.exe 2> "$out/errors" | tr -d '\r')
  if [ "$got" = "$2" ]; then echo "$1: ${got//$'\n'/, }"; else echo "$1: wanted '$2', got '$got'"; tail -3 "$out/errors"; bad=1; fi
}
for machine in x86_64 i686; do
  cc=$machine-w64-mingw32-gcc
  $cc -O1 -shared -static "$out/dll.c" -o "$out/stand-in.dll" && $machine-w64-mingw32-windres "$out/game.rc" "$out/game.o" && $cc -O1 "$out/game.c" -o "$out/plain.exe" && $cc -O1 "$out/game.c" "$out/game.o" -o "$out/asks.exe" || exit 1
  for how in bare asks beside folder; do
    g="$out/$machine-$how"; mkdir -p "$g"; cp "$out/asks.exe" "$g/game.exe"
    case $how in
      bare) cp "$out/plain.exe" "$g/game.exe"; cp "$out/stand-in.dll" "$g/msvcr90.dll" ;;
      asks) cp "$out/stand-in.dll" "$g/msvcr90.dll" ;;
      beside) cp "$out/stand-in.dll" "$g/msvcr90.dll"; cp "$out/crt.manifest" "$g/Microsoft.VC90.CRT.manifest" ;;
      folder) mkdir "$g/Microsoft.VC90.CRT"; cp "$out/stand-in.dll" "$g/Microsoft.VC90.CRT/msvcr90.dll"; cp "$out/crt.manifest" "$g/Microsoft.VC90.CRT/Microsoft.VC90.CRT.manifest" ;;
    esac
  done
  try $machine-bare "installed, loaded"
  try $machine-asks "installed, loaded"
  try $machine-beside 'D:\msvcr90.dll, loaded'
  try $machine-folder 'D:\Microsoft.VC90.CRT\msvcr90.dll, loaded'
  # Without one of its own, a program gets Mast's.
  mkdir -p "$out/$machine-none"; cp "$out/asks.exe" "$out/$machine-none/game.exe"
  try $machine-none 'C:\Windows\System32\msvcr90.dll, loaded'
  real=${RUNTIMES:-none}/x86; [ $machine = i686 ] || real=${RUNTIMES:-none}/amd64
  if [ -d "$real" ]; then
    mkdir -p "$out/$machine-real"; cp "$out/asks.exe" "$out/$machine-real/game.exe"; cp "$real"/msvc[rp]90.dll "$out/$machine-real/"
    try $machine-real "installed, loaded
its C++ library too"
  fi
done
[ $bad = 0 ] && echo "runtimes: passed"
exit $bad
