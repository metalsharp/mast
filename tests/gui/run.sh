#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gui/run.sh: M4's test of windows, controls, menus, dialogs, keyboard input, the clipboard and GDI, and of
# comctl32's controls, property sheets and task dialogs, and of shell32, shlwapi, comdlg32 and COM's file dialogs, with ordinary programs of mingw-w64 on build/mast.framework. `host/build.sh` comes first. The pictures it keeps are in
# build/tests/gui/program as PNGs.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/gui out=build/tests/gui
rm -rf "$out" && mkdir -p "$out/program" "$out/containers"
python3 "$here/icon.py" "$out/gui.ico"
x86_64-w64-mingw32-windres -I "$out" "$here/gui.rc" -o "$out/gui.o"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/gui.c" "$out/gui.o" -o "$out/program/gui.exe"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/comctl.c" -lcomctl32 -o "$out/program/comctl.exe"
# A program that shows nothing and ends, for Mast.app to open.
printf 'int main(void) { return 5; }\n' > "$out/quiet.c"
x86_64-w64-mingw32-gcc -O1 "$out/quiet.c" -o "$out/program/quiet.exe"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/shell.c" -lshell32 -lshlwapi -lole32 -luuid -lcomdlg32 -lcomctl32 -luxtheme -ldwmapi -limm32 -o "$out/program/shell.exe"
x86_64-w64-mingw32-gcc -O1 "$here/folders.c" -lcomdlg32 -lshell32 -lole32 -luuid -o "$out/program/folders.exe"
i686-w64-mingw32-gcc -O1 "$here/folders.c" -lcomdlg32 -lshell32 -lole32 -luuid -o "$out/program/folders32.exe"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/embedded.c" -o "$out/program/embedded.exe"
x86_64-w64-mingw32-gcc -O1 -municode "$here/rich.c" -lgdi32 -o "$out/program/rich.exe"
x86_64-w64-mingw32-gcc -O1 "$here/classes.c" -lgdi32 -o "$out/program/classes.exe"
clang -fno-objc-arc -Wall -F build -framework mast -framework AppKit -framework QuartzCore -Wl,-rpath,"$PWD/build" "$here/embed.m" -o "$out/embed"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/m4.c" -lole32 -luuid -lshell32 -lshlwapi -lbcrypt -lwininet -lsensapi -lgdi32 -o "$out/program/m4.exe"
# A pasteboard of its own, so the test doesn't touch the user's.
code=0
MAST_IDENTITY_LOG="$PWD/$out/identity.log" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/gui.exe" || code=$?
# The Dock shows the program's own name and icon.
grep -q "^name=Mast GUI Test icon=32x32" "$out/identity.log" || { echo "FAIL: the program's name and icon: $(cat "$out/identity.log" 2>/dev/null)"; code=$((code + 1)); }
# comctl32's controls, property sheets and task dialogs.
MAST_IDENTITY_LOG="$PWD/$out/identity-bare.log" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/comctl.exe" || code=$((code + $?))
# comctl32's classes for a program that doesn't load it.
MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run "$out/program/classes.exe" || code=$((code + $?))
# The rich edit control's pictures.
MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run "$out/program/rich.exe" || code=$((code + $?))
# A program without an icon, which `mast run` starts bare, shows Mast's.
grep -q "^name=comctl icon=0x0 mast" "$out/identity-bare.log" || { echo "FAIL: Mast's icon for a program without one: $(cat "$out/identity-bare.log" 2>/dev/null)"; code=$((code + 1)); }
# shell32, shlwapi, comdlg32 and the shell's COM dialogs, with panels answered in turn from files outside the
# container, which become grants.
o="$PWD/$out/outside"
mkdir -p "$o/sub"
printf alpha > "$o/a.txt"; printf beta > "$o/b.txt"; printf inner > "$o/sub/inner.txt"
answers="$o/a.txt;$o/b.txt|$o/saved||$o/a.txt;$o/b.txt|$o/note||$o/sub|$o/sub"
rm -f "$out/panels.log" "$out/opened.log"
MAST_PANEL_ANSWER="$answers" MAST_PANEL_LOG="$PWD/$out/panels.log" MAST_OPEN_LOG="$PWD/$out/opened.log" MAST_NO_TRASH=1 \
    MAST_COLOR_ANSWER=123456 MAST_FONT_ANSWER="Menlo;120;1;0" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" \
    build/mast.framework/Helpers/mast run "$out/program/shell.exe" || code=$((code + $?))
shell_fail=0
check() { if ! grep -q -- "$2" "$1"; then echo "FAIL: $1 lacks $2"; shell_fail=1; fi; }
check "$out/panels.log" "kind=0 many=1 title=Pick two"
check "$out/panels.log" "kind=1 many=0 title= folder=.* name=report types=\\*$"
check "$out/panels.log" "kind=0 many=1 title=Two files .* types=txt"
check "$out/panels.log" "kind=2 many=0 title=A folder"
check "$out/opened.log" "url https://example.com/mast"
check "$out/opened.log" "file .*/Documents/readme.txt"
[ "$(cat "$o/saved.txt" 2>/dev/null)" = "saved here" ] || { echo "FAIL: the saved file isn't on the Mac"; shell_fail=1; }
[ -f "$o/.mast.grants" ] || ls "$out/containers"/*/.mast.grants > /dev/null 2>&1 || true
code=$((code + shell_fail))
# A folder that is picked is a folder on its drive, in a container without other grants, and at the next start too. It is in
# the system's temporary folder, which may be on another volume than the container.
for bits in "" 32; do
    f="$PWD/$out/folders$bits"
    rm -rf "${f:?}"
    m="$(mktemp -d)"
    l="$m/My Library ö"
    mkdir -p "$l/steamapps"
    printf one > "$l/steamapps/one.acf"; printf v > "$l/libraryfolder.vdf"
    MAST_PANEL_ANSWER="$l/libraryfolder.vdf|$l|$l" MAST_CONTAINERS="$f/containers" build/mast.framework/Helpers/mast run "$out/program/folders$bits.exe" || code=$((code + 1))
    MAST_CONTAINERS="$f/containers" build/mast.framework/Helpers/mast run "$out/program/folders$bits.exe" again || code=$((code + 1))
    [ "$(cat "$l/steamapps/common/made.txt" 2>/dev/null)" = made ] || { echo "FAIL: what a program makes in a picked folder isn't on the Mac"; code=$((code + 1)); }
    [ "$(ls "$m")" = "My Library ö" ] || { echo "FAIL: something new beside the picked folder"; code=$((code + 1)); }
    rm -rf "${m:?}"
done
# OLE drag and drop, a drag of the program's own and one from another app, which MAST_DRAG_TEST makes without a
# mouse; then hooks, monitors, message boxes (answered by MAST_ALERT_LOG), hashes and the rest of M4's imports.
rm -f "$out/alerts.log" "$out/m4-opened.log"
for how in own outside; do
    MAST_DRAG_TEST=$how MAST_ALERT_LOG="$PWD/$out/alerts.log" MAST_OPEN_LOG="$PWD/$out/m4-opened.log" MAST_PASTEBOARD=mast.test.$$ \
        MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run "$out/program/m4.exe" $how || code=$((code + 1))
done
# MAST_WINDOWS_EMBED: a program's main window in a view of a Mac program's own, see embed.m.
mkdir -p "$out/embedded"
MAST_CONTAINERS="$PWD/$out/containers" "$out/embed" "$PWD/$out/program/embedded.exe" "$PWD/$out/embedded" || code=$((code + 1))
m4_fail=0
check() { if ! grep -q -- "$2" "$1"; then echo "FAIL: $1 lacks $2"; m4_fail=1; fi; }
check "$out/alerts.log" "^Indirect caption|Indirect text|104$"
check "$out/alerts.log" "^Error|Narrow text|0$"
[ "$(grep -c "^reveal .*/shown.txt$" "$out/m4-opened.log" 2>/dev/null)" = 2 ] || { echo "FAIL: the Finder didn't show the file twice: $(cat "$out/m4-opened.log" 2>/dev/null)"; m4_fail=1; }
code=$((code + m4_fail))

# Shortcuts become apps of the Mac as the process ends, in MAST_BUNDLES here, and go with the shortcut.
apps="$PWD/$out/apps" log="$PWD/$out/app.log" run_env=(MAST_BUNDLES="$apps" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers")
env "${run_env[@]}" build/mast.framework/Helpers/mast run "$out/program/shell.exe" shortcut || code=$((code + 1))
app="$apps/Mast Shell Test.app"
bundle_fail=0
plist() { plutil -extract "$1" raw -o - "$app/Contents/Info.plist" 2>/dev/null; }
[ "$(plist MastProgram)" = "$PWD/$out/program/shell.exe" ] || { echo "FAIL: the app's program: $(plist MastProgram)"; bundle_fail=1; }
[ "$(plist MastArguments.0)|$(plist MastArguments.1)" = "child|two words" ] || { echo "FAIL: the app's arguments"; bundle_fail=1; }
[ "$(plist LSUIElement)" = true ] && [ -x "$app/Contents/MacOS/mast-stub" ] && [ -s "$app/Contents/Resources/icon.icns" ] || { echo "FAIL: the app's parts"; bundle_fail=1; }
[ "$(sips -g pixelWidth "$app/Contents/Resources/icon.icns" 2>/dev/null | awk '/pixelWidth/{print $2}')" = 512 ] || { echo "FAIL: the app's icon"; bundle_fail=1; }
[ "$(plist CFBundleDocumentTypes.0.CFBundleTypeExtensions.0)" = msttest ] && [ "$(plist CFBundleDocumentTypes.1)" = "" ] \
  || { echo "FAIL: the app's document types"; bundle_fail=1; }
tool="$apps/Mast GUI Tool.app"
[ "$(plutil -extract MastProgram raw -o - "$tool/Contents/Info.plist" 2>/dev/null)" = "$PWD/$out/program/gui.exe" ] \
  || { echo "FAIL: no app for the uninstall entry"; bundle_fail=1; }
codesign --verify --strict "$app" || { echo "FAIL: the app's signature"; bundle_fail=1; }
[ "$(codesign -dv "$app" 2>&1 | sed -n 's/^Identifier=//p')" = "$(plist CFBundleIdentifier)" ] || { echo "FAIL: the app's identity"; bundle_fail=1; }
# The app starts its program, with a document as a grant.
printf doc > "$o/doc.txt"
rm -f "$log"
MAST_APP_LOG="$log" MAST_CONTAINERS="$PWD/$out/containers" "$app/Contents/MacOS/mast-stub" || bundle_fail=1
MAST_APP_LOG="$log" MAST_APP_OPEN="$o/doc.txt" MAST_CONTAINERS="$PWD/$out/containers" "$app/Contents/MacOS/mast-stub" || bundle_fail=1
[ "$(grep -c "^ended 7 $PWD/$out/program/shell.exe$" "$log")" = 2 ] || { echo "FAIL: the app's program didn't run: $(cat "$log")"; bundle_fail=1; }
grep -q "^argument 0 [F-Y]:.doc.txt$" "$log" || { echo "FAIL: the document's path: $(cat "$log")"; bundle_fail=1; }
# Mast.app opens a program it is given.
MAST_APP_LOG="$log" MAST_APP_OPEN="$PWD/$out/program/quiet.exe" MAST_CONTAINERS="$PWD/$out/containers" build/Mast.app/Contents/MacOS/Mast || bundle_fail=1
grep -q "^ended 5 $PWD/$out/program/quiet.exe$" "$log" || { echo "FAIL: Mast.app: $(cat "$log")"; bundle_fail=1; }
# Without the shortcut, as after an uninstaller, the app goes.
mkdir -p "$out/trash" && cp -R "$app" "$out/trash/"
env "${run_env[@]}" build/mast.framework/Helpers/mast run "$out/program/shell.exe" unlink || bundle_fail=1
[ ! -e "$app" ] || { echo "FAIL: the app stayed without its shortcut"; bundle_fail=1; }
[ ! -e "$tool" ] || { echo "FAIL: the app stayed without its uninstall entry"; bundle_fail=1; }
# An app in the Trash asks once about its container, and keeps it when told to.
for i in 1 2; do
  MAST_TRASH="$PWD/$out/trash" MAST_TRASH_ANSWER=keep MAST_APP_LOG="$log" MAST_APP_OPEN="$PWD/$out/program/quiet.exe" \
    MAST_CONTAINERS="$PWD/$out/containers" build/Mast.app/Contents/MacOS/Mast
done
[ "$(grep -c "^kept 0 " "$log")" = 1 ] || { echo "FAIL: the Trash question: $(cat "$log")"; bundle_fail=1; }
[ "$bundle_fail" = 0 ] && echo "bundles: an app made, run, asked about in the Trash and taken away, as expected"
code=$((code + bundle_fail))
for b in "$out"/program/*.bmp; do [ -e "$b" ] && sips -s format png "$b" --out "${b%.bmp}.png" > /dev/null; done
exit $code
