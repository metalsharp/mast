#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gui/run.sh: M4's test of windows, controls, menus, dialogs, keyboard input, the clipboard and GDI, and of
# comctl32's controls, property sheets and task dialogs, and of shell32, shlwapi, comdlg32 and COM's file dialogs, with ordinary programs of mingw-w64 on build/mast.framework. `host/build.sh` comes first. The pictures it keeps are in
# build/tests/gui/program as PNGs.
set -euo pipefail
cd "$(dirname "$0")/../.."
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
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
for c in x86_64 i686; do $c-w64-mingw32-gcc -O1 -Wall -D_WIN32_WINNT=0x0601 "$here/netaddress.c" -lshell32 -liphlpapi -lws2_32 -o "$out/program/netaddress-$c.exe"; done
x86_64-w64-mingw32-gcc -O1 "$here/folders.c" -lcomdlg32 -lshell32 -lole32 -luuid -o "$out/program/folders.exe"
i686-w64-mingw32-gcc -O1 "$here/folders.c" -lcomdlg32 -lshell32 -lole32 -luuid -o "$out/program/folders32.exe"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/embedded.c" -o "$out/program/embedded.exe"
x86_64-w64-mingw32-gcc -O1 -municode "$here/rich.c" -lgdi32 -o "$out/program/rich.exe"
x86_64-w64-mingw32-gcc -O1 "$here/classes.c" -lgdi32 -o "$out/program/classes.exe"
x86_64-w64-mingw32-gcc -O1 "$here/gone.c" -o "$out/program/gone.exe"
place=$(cd "${mast%/mast.framework/*}" && pwd)
clang -fno-objc-arc -Wall -F "$place" -framework mast -framework AppKit -framework QuartzCore -Wl,-rpath,"$place" "$here/embed.m" -o "$out/embed"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/m4.c" -lole32 -luuid -lshell32 -lshlwapi -lbcrypt -lwininet -lsensapi -lgdi32 -o "$out/program/m4.exe"
# A pasteboard of its own, so the test doesn't touch the user's.
code=0
MAST_IDENTITY_LOG="$PWD/$out/identity.log" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" "$mast" run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/gui.exe" || code=$?
# The Dock shows the program's own name and icon.
grep -q "^name=Mast GUI Test icon=32x32" "$out/identity.log" || { echo "FAIL: the program's name and icon: $(cat "$out/identity.log" 2>/dev/null)"; code=$((code + 1)); }
# comctl32's controls, property sheets and task dialogs.
MAST_IDENTITY_LOG="$PWD/$out/identity-bare.log" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" "$mast" run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/comctl.exe" || code=$((code + $?))
# The network address control, and the balloon tip of an edit control.
for c in x86_64 i686; do MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/netaddress-$c.exe" || code=$((code + 1)); done
# comctl32's classes for a program that doesn't load it.
MAST_CONTAINERS="$PWD/$out/containers" "$mast" run "$out/program/classes.exe" || code=$((code + $?))
MAST_CONTAINERS="$PWD/$out/containers" "$mast" run "$out/program/gone.exe" || code=$((code + $?))
# A layered window that another thread draws while its own waits for that thread.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/afar.c" -lgdi32 -o "$out/program/afar-$c.exe"
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/afar-$c.exe" || code=$((code + 1))
done
# A layered window that gives a new picture whenever it is asked to paint.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/pictures.c" -lgdi32 -o "$out/program/pictures-$c.exe"
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/pictures-$c.exe" || code=$((code + 1))
done
# The rich edit control's pictures.
MAST_CONTAINERS="$PWD/$out/containers" "$mast" run "$out/program/rich.exe" || code=$((code + $?))
# The notification area, clicked by a script, which waits for the program's words in the host's log.
tray() { # BITS COMPILER
  local t="$PWD/$out/tray$1" m=$mast
  $2 -O1 "$here/tray.c" -lgdi32 -o "$out/program/tray$1.exe"
  printf '%s\n' "until $t.log ^1 shown 16x16 First" "tray 1 left" "until $t.log for right" "tray 1 right" "until $t.log for double" "tray 1 double" "until $t.log silent" "wait 100" "notice 1" > "$t.script"
  rm -f "$t.log"
  MAST_TRAY_LOG="$t.log" MAST_INPUT_SCRIPT="$t.script" MAST_CONTAINERS="$PWD/$out/containers" "$m" run "$out/program/tray$1.exe" || return 1
  local want="1 shown 16x16 First ö|1 shown ready for right|1 shown ready for double|1 notice silent [Title] Something was done.|1 hidden|2 shown 16x16 By GUID|2 gone|1 gone|"
  [ "$(tr '\n' '|' < "$t.log")" = "$want" ] || { echo "FAIL: the notification area showed $(cat "$t.log")"; return 1; }
}
# The sizes that a window lets itself have. With a script, the pointer that it moves isn't the person's.
printf 'wait 1\n' > "$out/limits.script"
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/limits.c" -o "$out/program/limits-$c.exe"
  MAST_INPUT_SCRIPT="$PWD/$out/limits.script" MAST_FULL_SCREEN=window MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/limits-$c.exe" || code=$((code + 1))
done
# The parent and the owner that GetWindowLongPtr says.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/parents.c" -o "$out/program/parents-$c.exe"
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/parents-$c.exe" || code=$((code + 1))
done
# A window that another process draws in without a pause.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O2 -Wall "$here/shared.c" -o "$out/program/shared-$c.exe" -lgdi32
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/shared-$c.exe" || code=$((code + 1))
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/shared-$c.exe" own || code=$((code + 1))
done
# The taskbar's button, on the Dock, whose log says what it would show; the display's ramp; the power; streams on files.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/dock.c" -o "$out/program/dock-$c.exe" -lole32 -luuid -lshlwapi -lgdi32
  rm -f "$out/dock.log"
  MAST_DOCK_LOG="$PWD/$out/dock.log" MAST_FULL_SCREEN=window MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/dock-$c.exe" || code=$((code + 1))
  want="flash until active|flash no more|flash once|progress 1 0|progress 2 750|mark 32x32|progress 4 750|progress 4 500|progress 0 500|no mark|ramp on|ramp off|"
  # With the screen locked no program is in front, which these lines are about.
  if [[ "$(ioreg -n Root -d1)" == *'"CGSSessionScreenIsLocked"=Yes'* ]]; then echo "the screen is locked, so what the Dock shows isn't tested"
  else [ "$(tr '\n' '|' < "$out/dock.log")" = "$want" ] || { echo "FAIL: the Dock had $(cat "$out/dock.log")"; code=$((code + 1)); }; fi
  # A window that is minimized and restored at once covers the screen after that.
  $c-w64-mingw32-gcc -O1 -Wall "$here/again.c" -o "$out/program/again-$c.exe" -lgdi32
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/again-$c.exe" || code=$((code + 1))
  # The tiles of minimized windows are taken away before a process leaves the Dock, by itself and when it is ended.
  $c-w64-mingw32-gcc -O1 -Wall "$here/tile.c" -o "$out/program/tile-$c.exe"
  rm -f "$out/tile.log"
  MAST_DOCK_LOG="$PWD/$out/tile.log" MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/tile-$c.exe" || code=$((code + 1))
  [ "$(grep -c "^tiles gone$" "$out/tile.log" 2>/dev/null)" = 2 ] || { echo "FAIL: minimized windows left the Dock as $(tr '\n' '|' < "$out/tile.log")"; code=$((code + 1)); }
done
for test in threads hooks; do for bits in 64:x86_64 32:i686; do
  ${bits#*:}-w64-mingw32-gcc -O1 -Wall "$here/$test.c" -o "$out/program/$test${bits%:*}.exe"
  MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/$test${bits%:*}.exe" || code=$((code + 1))
done; done
# Drawing with GDI, added fonts and shaped windows.
bash "$here/drawing.sh" || code=$((code + 1))
# The file dialogs with the program's controls and kinds of files, and the shell's folders, with the panel's answers from here.
mkdir -p "$out/chosen"
printf '1 ICON "%s"\n' "$PWD/$out/gui.ico" > "$out/icon.rc"
for c in x86_64 i686; do
  a="$PWD/$out"
  $c-w64-mingw32-g++ -O1 -Wall -Wno-missing-field-initializers -static "$here/panels.cpp" -o "$out/program/panels-$c.exe" -lole32 -luuid -lcomdlg32
  MAST_PANEL_ANSWER="[press=4]|[1=1][0=1][2=typed][3=1][type=2]$a/first.png|$a/second.png|$a/third.png|[type=3]$a/x.txt" MAST_CONTAINERS="$a/panels-$c" \
    timeout 60 "$mast" run "$out/program/panels-$c.exe" || code=$((code + 1))
  $c-w64-mingw32-windres "$out/icon.rc" -o "$out/icon-$c.o"
  $c-w64-mingw32-g++ -O1 -Wall -Wno-missing-field-initializers -static "$here/shellfolders.cpp" "$out/icon-$c.o" -o "$out/program/shellfolders-$c.exe" -lole32 -luuid -lshlwapi -lshell32 -lgdi32
  MAST_PANEL_ANSWER="$a/chosen" MAST_CONTAINERS="$a/panels-$c" timeout 60 "$mast" run "$out/program/shellfolders-$c.exe" || code=$((code + 1))
done
# The Mac's shortcuts, as AppKit sends them, and with `keys windows` among a game's options none of them.
shortcuts() { # COMPILER KEYS WANT
  local o="$PWD/$out"
  printf '%s\n' "window Shortcuts" "wait 300" "key cmd+right" "key f2" "key opt+left" "key shift+opt+left" "key f2" "key cmd+x" "key f2" "key cmd+left" "key cmd+v" "key f2" "key opt+backspace" "key f2" \
    "key cmd+s" "key shift+cmd+s" "key shift+cmd+z" "key cmd+," "key cmd+." "key cmd+[" "key opt+up" "key cmd+up" "key cmd+enter" "key f3" "menu Show Files in Finder" "key f4" > "$o/shortcuts.script"
  rm -f "$o/shown.log"
  env ${2:+MAST_GAME_KEYS=$2} MAST_OPEN_LOG="$o/shown.log" MAST_INPUT_SCRIPT="$o/shortcuts.script" MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$o/containers" timeout 60 "$mast" run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/shortcuts-$1.exe" 2> /dev/null | tr -d '\r' > "$o/shortcuts.txt"
  grep -q "^reveal $o/containers/[0-9a-f]*\$" "$o/shown.log" || { echo "FAIL: the program's files weren't shown: $(cat "$o/shown.log" 2>&1)"; return 1; }
  [ "$(tr '\n' '|' < "$o/shortcuts.txt")" = "$3" ] || { echo "FAIL: shortcuts $1 $2: $(tr '\n' '|' < "$o/shortcuts.txt")"; return 1; }
}
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/shortcuts.c" -o "$out/program/shortcuts-$c.exe" -lgdi32
  shortcuts $c "" "23|71|[one two three] 13 13|ctrl+25|ctrl+shift+25|71|[one two three] 4 8|ctrl+58|char 24|71|[one three] 4 4|24|ctrl+56|char 22|71|[two one three] 4 4|ctrl+08|71|[two one three] 4 4|command 1|command 3|command 2|command 4|1B|char 27|alt+25 sys|alt+26 sys|ctrl+24|ctrl+0D|char 10|72|0 others down|73|" || code=$((code + 1))
  shortcuts $c windows "27|71|[one two three] 1 1|alt+25 sys|shift+alt+25 sys|71|[one two three] 1 1|58|71|[oxne two three] 2 2|25|56|71|[oxxne two three] 2 2|alt+08 sys|menu|71|[oxxne two three] 2 2|53|shift+53|shift+5A|BC|BE|DB|alt+26 sys|26|0D|char 13|72|0 others down|73|" || code=$((code + 1))
done
# The Mac's keyboard: each key by Apple's code for it, and what Windows' programs get. What they are to get is from Microsoft's page of
# virtual keys and its table of scan codes, not from Mast's own.
keys_want="08:0E=8|2E:E053|0D:1C=13|09:0F=9|09:0F=9|1B:01=27|25:E04B|27:E04D|26:E048|28:E050|24:E047|23:E04F|21:E049|22:E051|2D:E052"
keys_want="$keys_want|70:3B|71:3C|72:3D|73:3E|74:3F|75:40|76:41|77:42|78:43|79:44|7A:57|7B:58"
keys_want="$keys_want|60:52=48|61:4F=49|62:50=50|63:51=51|64:4B=52|65:4C=53|66:4D=54|67:47=55|68:48=56|69:49=57|6E:53=46|6A:37=42|6B:4E=43|6D:4A=45|6F:E035=47|0D:E01C=13|90:45"
{ echo "window Keys"; echo "wait 300"
  for k in backspace delete enter tab shift+tab escape left right up down home end pageup pagedown help f1 f2 f3 f4 f5 f6 f7 f8 f9 f10 f11 f12 kp0 kp1 kp2 kp3 kp4 kp5 kp6 kp7 kp8 kp9 kp. 'kp*' kp+ kp- kp/ kpenter clear 1 a; do echo "key mac+$k"; done; echo "compose ni'hao 你好"; echo "key mac+z"; } > "$out/keys.script"
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall "$here/keys.c" -o "$out/program/keys-$c.exe"
  got=$(MAST_INPUT_SCRIPT="$PWD/$out/keys.script" MAST_CONTAINERS="$PWD/$out/containers" timeout 60 "$mast" run "$out/program/keys-$c.exe" 2> /dev/null | tr -d '\r')
  [ "$got" = "|$keys_want|31:02=49|41:1E=97|4F6000E7:00=63|597D00E7:00=635A:2C=122" ] || { echo "FAIL: the Mac's keys, $c: $got"; code=$((code + 1)); }
done
# What a person does to a window beside typing: each step waits for the program's word on the one before it.
for c in x86_64 i686; do
  t="$PWD/$out/person-$c"
  $c-w64-mingw32-gcc -O1 -Wall "$here/person.c" -o "$out/program/person-$c.exe"
  printf '%s\n' "window Person" "wait 300" "size 500 300" "until $t.txt size 500x300" "hold a" "until $t.txt key 41, down 1" "away" "back" "until $t.txt in front, A down 0 0" \
    "click 50 60" "until $t.txt hover 50 60" "out" "until $t.txt leave, tracked 0" "rclick 70 80" "until $t.txt menu 70 80" "power 4" "until $t.txt power 4" "power 0x12" "until $t.txt power 7" "key escape" > "$t.script"
  MAST_INPUT_SCRIPT="$t.script" MAST_CONTAINERS="$PWD/$out/containers" timeout 120 "$mast" run "$out/program/person-$c.exe" > "$t.txt" 2> /dev/null || { echo "FAIL: a person and a window, $c: $(tail -3 "$t.txt")"; code=$((code + 1)); }
done
# What a program shows from behind another one doesn't bring it to the front.
for c in x86_64 i686; do
  t="$PWD/$out/notice-$c"
  $c-w64-mingw32-gcc -O1 -Wall "$here/notice.c" -o "$out/program/notice-$c.exe"
  printf '%s\n' "window Notice main" "until $t.txt main" "away" "until $t.txt ^click" "window Notice two" "click 50 30" "until $t.txt clicked" "away" > "$t.script"
  MAST_INPUT_SCRIPT="$t.script" MAST_CONTAINERS="$PWD/$out/containers" timeout 120 "$mast" run "$out/program/notice-$c.exe" > "$t.txt" 2> /dev/null || { echo "FAIL: a notice from behind, $c: $(grep notice.c "$t.txt")"; code=$((code + 1)); }
done
tray 64 x86_64-w64-mingw32-gcc || code=$((code + 1))
tray 32 i686-w64-mingw32-gcc || code=$((code + 1))
# What programs register to open and what the shell makes of files, in a container of its own for each width.
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -municode "$here/desktop.c" -lshell32 -lshlwapi -lole32 -luuid -lgdi32 -ladvapi32 -o "$out/program/desktop-$c.exe"
  rm -rf "${out:?}/desktop-$c"
  MAST_BUNDLES="$PWD/$out/apps-desktop" MAST_CONTAINERS="$PWD/$out/desktop-$c" "$mast" run "$out/program/desktop-$c.exe" || code=$((code + 1))
done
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
    "$mast" run "$out/program/shell.exe" || code=$((code + $?))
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
    ln -s steamapps "$l/beside"; ln -s "$(cd "$l" && pwd -P)/steamapps" "$l/elsewhere"
    MAST_PANEL_ANSWER="$l/libraryfolder.vdf|$l|$l" MAST_CONTAINERS="$f/containers" "$mast" run "$out/program/folders$bits.exe" || code=$((code + 1))
    MAST_CONTAINERS="$f/containers" "$mast" run "$out/program/folders$bits.exe" again || code=$((code + 1))
    [ "$(cat "$l/steamapps/common/made.txt" 2>/dev/null)" = made ] || { echo "FAIL: what a program makes in a picked folder isn't on the Mac"; code=$((code + 1)); }
    [ "$(ls "$m")" = "My Library ö" ] || { echo "FAIL: something new beside the picked folder"; code=$((code + 1)); }
    rm -rf "${m:?}"
done
# OLE drag and drop, a drag of the program's own and one from another app, which MAST_DRAG_TEST makes without a
# mouse; then hooks, monitors, message boxes (answered by MAST_ALERT_LOG), hashes and the rest of M4's imports.
rm -f "$out/alerts.log" "$out/m4-opened.log"
i686-w64-mingw32-gcc -O1 -municode -mwindows "$here/m4.c" -lole32 -luuid -lshell32 -lshlwapi -lbcrypt -lwininet -lsensapi -lgdi32 -o "$out/program/m4-32.exe" || code=$((code + 1))
# A program of 32 bits has room for less in a message, so the drag from outside is tried with one too.
for how in own outside 32; do
    exe=m4; [ $how != 32 ] || exe=m4-32 how=outside
    MAST_DRAG_TEST=$how MAST_ALERT_LOG="$PWD/$out/alerts.log" MAST_OPEN_LOG="$PWD/$out/m4-opened.log" MAST_PASTEBOARD=mast.test.$$ \
        MAST_CONTAINERS="$PWD/$out/containers" "$mast" run "$out/program/$exe.exe" $how || code=$((code + 1))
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
env "${run_env[@]}" "$mast" run "$out/program/shell.exe" shortcut || code=$((code + 1))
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
# The links that the program registered for, but not a scheme that a program of the Mac's has.
[ "$(plist CFBundleURLTypes.0.CFBundleURLSchemes.0)|$(plist CFBundleURLTypes.0.CFBundleURLSchemes.1)" = "masttestlink|" ] || { echo "FAIL: the app's links: $(plist CFBundleURLTypes)"; bundle_fail=1; }
MAST_APP_LOG="$log.link" MAST_APP_OPEN="masttestlink://a/b?c=%20d" MAST_CONTAINERS="$PWD/$out/containers" "$app/Contents/MacOS/mast-stub" || bundle_fail=1
[ "$(grep "^argument" "$log.link" | sed 's/^argument [0-9]* //' | tr '\n' '|')" = "child|--|masttestlink://a/b?c=%20d|" ] || { echo "FAIL: the link's arguments: $(cat "$log.link")"; bundle_fail=1; }
rm -f "$log.link"
# The app starts its program, with a document as a grant.
printf doc > "$o/doc.txt"
rm -f "$log"
MAST_APP_LOG="$log" MAST_CONTAINERS="$PWD/$out/containers" "$app/Contents/MacOS/mast-stub" || bundle_fail=1
MAST_APP_LOG="$log" MAST_APP_OPEN="$o/doc.txt" MAST_CONTAINERS="$PWD/$out/containers" "$app/Contents/MacOS/mast-stub" || bundle_fail=1
[ "$(grep -c "^ended 7 $PWD/$out/program/shell.exe$" "$log")" = 2 ] || { echo "FAIL: the app's program didn't run: $(cat "$log")"; bundle_fail=1; }
grep -q "^argument 0 [F-Y]:.doc.txt$" "$log" || { echo "FAIL: the document's path: $(cat "$log")"; bundle_fail=1; }
# The Mast.app that was made with this package.
opener="${mast%/mast.framework/*}/Mast.app/Contents/MacOS/Mast"
[ -x "$opener" ] || opener=build/Mast.app/Contents/MacOS/Mast
# Mast.app opens a program it is given.
MAST_APP_LOG="$log" MAST_APP_OPEN="$PWD/$out/program/quiet.exe" MAST_CONTAINERS="$PWD/$out/containers" "$opener" || bundle_fail=1
grep -q "^ended 5 $PWD/$out/program/quiet.exe$" "$log" || { echo "FAIL: Mast.app: $(cat "$log")"; bundle_fail=1; }
# An installer that says that it is an add-on for every program, but isn't signed, comes among them only if the person says so.
mkdir -p "$out/addon"
x86_64-w64-mingw32-windres tests/setups/addon.rc -o "$out/addon/addon.o" && x86_64-w64-mingw32-gcc -O1 -static tests/setups/addon.c "$out/addon/addon.o" -o "$out/addon/addon.exe" || bundle_fail=1
cp "$(x86_64-w64-mingw32-gcc -print-file-name=libwinpthread-1.dll)" "$out/addon/installed.dll" 2>/dev/null || cp "$out/addon/addon.exe" "$out/addon/installed.dll"
"$mast" inspect "$out/addon/addon.exe" | grep -q "^container  shared" && { echo "FAIL: an unsigned add-on is trusted"; bundle_fail=1; }
for answer in no itself all; do
  rm -f "$log"
  MAST_SHARE_ANSWER=$answer MAST_APP_LOG="$log" MAST_APP_OPEN="$PWD/$out/addon/addon.exe" MAST_CONTAINERS="$PWD/$out/addon/$answer" MAST_BUNDLES="$apps" "$opener" || bundle_fail=1
  touch "$log"; got=$(cut -d' ' -f1 "$log" | { grep -E "^(shared|installed|ended)$" || true; } | tr '\n' ' ')
  want=; [ $answer = no ] || want="ended "; [ $answer != all ] || want="shared ended installed "
  [ "$got" = "$want" ] || { echo "FAIL: the add-on with the answer $answer: $got"; bundle_fail=1; }
  [ -e "$out/addon/$answer/shared/Windows/System32/mastaddon.txt" ] && was=all || was=
  [ $answer = all ] && [ "$was" = "" ] && { echo "FAIL: the add-on isn't shared"; bundle_fail=1; }
  [ $answer != all ] && [ "$was" = all ] && { echo "FAIL: the add-on is shared"; bundle_fail=1; }
done
# Without the shortcut, as after an uninstaller, the app goes.
mkdir -p "$out/trash" && cp -R "$app" "$out/trash/"
env "${run_env[@]}" "$mast" run "$out/program/shell.exe" unlink || bundle_fail=1
[ ! -e "$app" ] || { echo "FAIL: the app stayed without its shortcut"; bundle_fail=1; }
[ ! -e "$tool" ] || { echo "FAIL: the app stayed without its uninstall entry"; bundle_fail=1; }
# An app in the Trash asks once about its container, and keeps it when told to.
for i in 1 2; do
  MAST_TRASH="$PWD/$out/trash" MAST_TRASH_ANSWER=keep MAST_APP_LOG="$log" MAST_APP_OPEN="$PWD/$out/program/quiet.exe" \
    MAST_CONTAINERS="$PWD/$out/containers" "$opener"
done
[ "$(grep -c "^kept 0 " "$log")" = 1 ] || { echo "FAIL: the Trash question: $(cat "$log")"; bundle_fail=1; }
[ "$bundle_fail" = 0 ] && echo "bundles: an app made, run, asked about in the Trash and taken away, as expected"
code=$((code + bundle_fail))
for b in "$out"/program/*.bmp; do [ -e "$b" ] && sips -s format png "$b" --out "${b%.bmp}.png" > /dev/null; done
exit $code
