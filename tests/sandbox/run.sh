#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/sandbox/run.sh: whether an app in the App Sandbox can use Mast, see probe.m. It builds a sandboxed app with
# a copy of build/mast.framework and an XPC service, both signed ad hoc, and runs it. `host/build.sh` and
# tests/framework/run.sh (for exits.exe) come first.
#
# What it shows: mast_launch works inside the sandbox, and mast-host, its child, is held to it: a program gets the
# files the sandbox gives the app and no others. A session in an XPC service of the app works too, and the app
# grants it files by handing over descriptors, so the service never reaches beyond what the sandbox gave the app.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/sandbox out="$PWD/build/tests/sandbox"
rm -rf "$out" && mkdir -p "$out/given"
app="$out/MastSandboxProbe.app" service_id=framework.mast.probe.session
service="$app/Contents/XPCServices/$service_id.xpc"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Frameworks" "$service/Contents/MacOS"
cp build/tests/framework/programs/exits.exe "$out/given/exits.exe"
printf granted > "$out/given/a.txt"
printf secret > "$out/other.txt"

flags=(-target "${TARGET:-arm64-apple-macos27.0}" -fno-objc-arc -Wall -Werror -I include -framework Foundation)
clang "${flags[@]}" -DPROBE_APP "$here/probe.m" -o "$app/Contents/MacOS/probe"
clang "${flags[@]}" -DPROBE_SERVICE "$here/probe.m" -o "$service/Contents/MacOS/session"
ditto "${MAST_FRAMEWORK:-build/mast.framework}" "$app/Contents/Frameworks/mast.framework"

info=$app/Contents/Info.plist
plutil -create xml1 "$info"
plutil -insert CFBundleIdentifier -string framework.mast.probe "$info"
plutil -insert CFBundleExecutable -string probe "$info"
plutil -insert CFBundlePackageType -string APPL "$info"
sinfo=$service/Contents/Info.plist
plutil -create xml1 "$sinfo"
plutil -insert CFBundleIdentifier -string "$service_id" "$sinfo"
plutil -insert CFBundleExecutable -string session "$sinfo"
plutil -insert CFBundlePackageType -string XPC! "$sinfo"
plutil -insert XPCService -dictionary "$sinfo"
plutil -insert XPCService.ServiceType -string Application "$sinfo"
plutil -insert XPCService.EnvironmentVariables -dictionary "$sinfo"
plutil -insert XPCService.EnvironmentVariables.MAST_CONTAINERS -string "$out/containers" "$sinfo"
plutil -insert XPCService.EnvironmentVariables.MAST_PASTEBOARD -string "mast.sandbox.$$" "$sinfo"

# The app: sandboxed, given the folder `given` as if the person had chosen it.
ents=$out/app.entitlements
plutil -create xml1 "$ents"
plutil -insert com\\.apple\\.security\\.app-sandbox -bool true "$ents"
plutil -insert com\\.apple\\.security\\.temporary-exception\\.files\\.absolute-path\\.read-write -array "$ents"
plutil -insert com\\.apple\\.security\\.temporary-exception\\.files\\.absolute-path\\.read-write.0 -string "$out/given/" "$ents"
plutil -insert com\\.apple\\.security\\.temporary-exception\\.files\\.absolute-path\\.read-write.1 -string "$out/containers/" "$ents"
codesign --force --sign - "$service"
codesign --force --sign - --entitlements "$ents" "$app"
codesign --verify --strict "$app"

result=$(MAST_CONTAINERS="$out/containers" MAST_PASTEBOARD="mast.sandbox.$$" "$app/Contents/MacOS/probe" "$out/given/exits.exe" "$out/given/a.txt" "$out/other.txt" 2>&1) || { echo "$result"; echo "FAIL: the probe ended with an error"; exit 1; }
echo "$result"
fail=0
expect() { grep -q "$1" <<<"$result" || { echo "FAIL: $2"; fail=1; }; }
expect "^denied yes$" "the sandbox isn't in force"
expect "^service ok 0 granted|write: no 5|$" "the service's launch with the app's file"
expect "^refused yes$" "the service granted a path that the app hadn't opened"
expect "^direct ok 3$" "mast_launch inside the sandbox"
expect "^direct-grant ok 0 granted|write: no 5|$" "a grant inside the sandbox"
expect "^direct-outside refused$" "a grant of what the sandbox doesn't give the app"
[ "$fail" = 0 ] && echo "sandbox: an app in the sandbox runs programs itself and through an XPC service, with the files the sandbox gives it, and no others"
exit "$fail"
