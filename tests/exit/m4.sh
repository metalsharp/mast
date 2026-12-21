#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/exit/m4.sh: M4's exit test. "Classic GUI tools open, edit and save, launched from Finder with no setup
# step": Notepad++ and PuTTY, portable, which Mast.app starts in place as it does when Finder opens an .exe; and
# 7-Zip's File Manager, which 7-Zip's own installer puts in a generated app, started as Finder starts it. Keys come
# from the host's MAST_INPUT_SCRIPT and file panels are answered by MAST_PANEL_ANSWER, so no one has to type; the
# windows are on the screen meanwhile. The programs are those in build/downloads, which are never in the repository.
# `host/build.sh` comes first. The exit code is the number of programs that failed.
set -uo pipefail
cd "$(dirname "$0")/../.."
downloads=build/downloads
out=build/tests/exit
rm -rf "$out" && mkdir -p "$out/containers" "$out/apps" "$out/mac" "$out/scripts"
app=build/Mast.app/Contents/MacOS/Mast
failed=0
fail() { echo "FAIL: $*"; failed=$((failed + 1)); }
for need in "$downloads/notepadpp/portable/notepad++.exe" "$downloads/putty/putty.exe" "$downloads/7zip/7z-x64.exe"; do
    [ -f "$need" ] || { echo "m4 exit test: $need is missing"; exit 1; }
done
# Each program in a container of its own, its windows' keys from a script, and its panels answered in turn.
run_app() { # name, script, panel answers, then the .exe, as Finder gives it to Mast.app
    local name=$1 script=$2 answers=$3 exe=$4
    rm -f "$out/$name.log" "$out/$name-app.log" "$out/$name-alerts.log"
    # A message box goes to a log, not the screen: any the run shows is a failure.
    MAST_ALERT_LOG="$PWD/$out/$name-alerts.log" MAST_INPUT_SCRIPT="$script" MAST_INPUT_LOG="$PWD/$out/$name.log" MAST_PANEL_ANSWER="$answers" \
        MAST_PANEL_LOG="$PWD/$out/$name-panels.log" MAST_APP_LOG="$PWD/$out/$name-app.log" MAST_CONTAINERS="$PWD/$out/containers" \
        MAST_BUNDLES="$PWD/$out/apps" MAST_PASTEBOARD=mast.exit.$$ MAST_APP_OPEN="$exe" timeout 240 "$app"
    # A script that closes the program last may be ended with it before it writes "done": then each of its log steps
    # must have been reached.
    if ! grep -q "^done " "$out/$name.log" 2>/dev/null; then
        steps=$(grep -c '^log ' "$script"); reached=$(grep -c '^log ' "$out/$name.log" 2>/dev/null)
        [ "$steps" -gt 0 ] && [ "$reached" = "$steps" ] && ! grep -q "^failed " "$out/$name.log" \
            || fail "$name: the script didn't finish: $(cat "$out/$name.log" 2>/dev/null)"
    fi
    [ -s "$out/$name-alerts.log" ] && fail "$name: it showed a message: $(head -c 400 "$out/$name-alerts.log")"
}

# Notepad++: opens a Mac file with File > Open, adds a line and saves it; then a new file, saved as one.
npp="$PWD/$out/npp"
cp -R "$downloads/notepadpp/portable" "$npp"
printf 'Written on the Mac\n' > "$out/mac/notes.txt"
cat > "$out/scripts/npp.txt" <<'EOF'
window Notepad++
wait 4000
log started
key ctrl+o
wait 2500
window notes.txt
key ctrl+end
type Added in Notepad++ under Mast\n
key ctrl+s
wait 1500
snap SNAP/npp-edited.png
key ctrl+n
wait 1500
type A new file, saved as one.
key ctrl+s
wait 2500
log saved
key alt+f4
wait 3000
EOF
sed -i '' "s|SNAP|$PWD/$out|" "$out/scripts/npp.txt"
run_app npp "$PWD/$out/scripts/npp.txt" "$PWD/$out/mac/notes.txt|$PWD/$out/mac/new.txt" "$npp/notepad++.exe"
grep -q "^Added in Notepad++ under Mast" "$out/mac/notes.txt" || fail "Notepad++ didn't save the opened file: $(cat "$out/mac/notes.txt")"
grep -q "^Written on the Mac" "$out/mac/notes.txt" || fail "Notepad++ lost the file's first line"
grep -q "^A new file, saved as one.$" "$out/mac/new.txt" 2>/dev/null || fail "Notepad++ didn't save the new file"

# PuTTY: a session's settings, edited and saved, then loaded again in a second run.
cat > "$out/scripts/putty.txt" <<'EOF'
window PuTTY Configuration
wait 2500
log started
type mast.example
key alt+e
type mast session
key alt+v
wait 1000
snap SNAP/putty-saved.png
key escape
wait 2000
EOF
sed -i '' "s|SNAP|$PWD/$out|" "$out/scripts/putty.txt"
cp "$downloads/putty/putty.exe" "$out/putty.exe"
run_app putty "$PWD/$out/scripts/putty.txt" "" "$PWD/$out/putty.exe"
container=$(ls -d "$out/containers"/*/ 2>/dev/null | while read -r c; do grep -rl "mast session" "$c" 2>/dev/null | head -1; done | head -1)
[ -n "$container" ] || fail "PuTTY didn't save its session: no container has it"
cat > "$out/scripts/putty2.txt" <<'EOF'
window PuTTY Configuration
wait 2500
snap SNAP/putty-loaded.png
log loaded
key escape
wait 2000
EOF
sed -i '' "s|SNAP|$PWD/$out|" "$out/scripts/putty2.txt"
run_app putty2 "$PWD/$out/scripts/putty2.txt" "" "$PWD/$out/putty.exe"

# 7-Zip: its installer, through its window as a person would (Install, then Close), then its File Manager from the
# app that the installer's shortcut became.
cp "$downloads/7zip/7z-x64.exe" "$out/7z-setup.exe"
cat > "$out/scripts/7z-setup.txt" <<'EOF'
window 7-Zip
wait 2000
log started
snap SNAP/7z-setup.png
key enter
wait 8000
snap SNAP/7z-installed.png
log installed
key enter
wait 3000
EOF
sed -i '' "s|SNAP|$PWD/$out|" "$out/scripts/7z-setup.txt"
run_app 7z-setup "$PWD/$out/scripts/7z-setup.txt" "" "$PWD/$out/7z-setup.exe"
fm=$(ls -d "$out/apps"/*"7-Zip File Manager"*.app 2>/dev/null | head -1)
[ -n "$fm" ] || fail "7-Zip's installer made no app of its File Manager: $(ls "$out/apps")"
if [ -n "$fm" ]; then
    printf 'packed by 7-Zip under Mast\n' > "$out/mac/pack me.txt"
    cat > "$out/scripts/7z.txt" <<'EOF'
window 7-Zip
wait 3000
log started
snap SNAP/7zfm.png
key alt+f4
wait 2000
EOF
    sed -i '' "s|SNAP|$PWD/$out|" "$out/scripts/7z.txt"
    MAST_INPUT_SCRIPT="$PWD/$out/scripts/7z.txt" MAST_INPUT_LOG="$PWD/$out/7z.log" MAST_CONTAINERS="$PWD/$out/containers" \
        MAST_BUNDLES="$PWD/$out/apps" MAST_APP_LOG="$PWD/$out/7z-app.log" timeout 240 "$fm/Contents/MacOS/$(defaults read "$PWD/$fm/Contents/Info" CFBundleExecutable)"
    grep -q "^done " "$out/7z.log" 2>/dev/null || fail "7-Zip: the script didn't finish: $(cat "$out/7z.log" 2>/dev/null)"
fi
echo "m4 exit test: $failed failed"
exit $failed
