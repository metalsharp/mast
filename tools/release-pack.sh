#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# release-pack.sh VERSION [arm64] [x86_64]: what a release is made of, from the finished builds, in build/dist/VERSION:
#
#   Mast-build-arm64.zip, Mast-build-x86_64.zip    Mast.app of each build, for .github/workflows/release.yml, which makes the disk images
#   Mast-VERSION-dev-arm64.tar.gz                  for working on Mast: what a checkout needs in build/, so that nobody has to begin with
#   Mast-VERSION-dev-x86_64.tar.gz                 an hour of compiling. Unpacked in the checkout's folder
#   SHA256SUMS                                     of the four
#
# arm64 is the main build, build/mast.framework by `tools/dev build full`. x86_64 is the build for Rosetta 2 as host/build-intel.sh makes it
# with MAST_SIGN_RELEASE, which this runs. MAST_IDENTITY names the certificate for both. Nothing is sent anywhere.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD number=${1:?which version, 0.2.0 for example}; shift
export MAST_VERSION=$number
[ $# -gt 0 ] || set -- arm64 x86_64
: "${MAST_IDENTITY:?the signing certificate}"
# Each build has libraries of its own: a folder that the shell names would be put into both, and is left out of the one it isn't for.
unset MAST_THIRD_PARTY
fail() { echo "release-pack.sh: $*" >&2; exit 1; }
[[ $number =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]] || fail "a version is like 0.2.0 or 0.2.0-alpha.1"
[ -z "$(git status --porcelain --untracked-files=no)" ] || fail "there are changes that aren't committed: a release is of a commit"
[ -d src/wine-mono ] && [ -e src/mast-rattle/LICENSE ] || fail "the sources of Mono and Rattle have to be there, whose licences go into the package"
out=$root/build/dist/$number
mkdir -p "$out"
stage=$(mktemp -d "$root/build/dist/stage.XXXXXX")
trap 'rm -rf "${stage:?}"' EXIT

# The core of what is given to others is Rattle's own, from the sources of this commit; tools/quick.py's is for tests alone.
whole() {
  local tree=build/tree part
  [ -f "$tree/build/runtime.o" ] || fail "no full build: tools/dev build full"
  for part in runtime/src runtime/imports runtime/exports cpu/src signatures; do
    diff -rq --exclude .blood "$part" "$tree/$part" > /dev/null || fail "$part changed since the full build: tools/dev build full"
  done
}
app() { # ARCH FRAMEWORK APP
  MAST_BUILD=$1 MAST_FRAMEWORK=$2 bash app/build.sh
  codesign --verify --strict --deep "$3"
  ditto -c -k --keepParent "$3" "$out/Mast-build-$1.zip"
}
# Mono is in the framework and in third_party alike: as hard links it is in the archive once.
# third_party/bundle.sh looks for the folder with the version's name.
mono() { # FRAMEWORK FOLDER
  local name
  name=$(basename "$(ls -dt build/third_party/mono/wine-mono-[0-9]*/ | head -1)")
  mkdir -p "$2/$name"
  cp -Rl "$1"/Versions/A/Resources/system/Windows/Mono/. "$2/$name/"
}
archive() { # ARCH FRAMEWORK
  cp -R "$2/Versions/A/Resources/Licenses" "$stage/$1/build/licences"
  { echo "Mast $number for developers, $1"; echo "commit $(git rev-parse HEAD)"; echo "Unpack it in a checkout of that commit. CONTRIBUTING.md says what comes next."; } > "$stage/$1/build/DEVELOPER.txt"
  COPYFILE_DISABLE=1 tar -C "$stage/$1" -czf "$out/Mast-$number-dev-$1.tar.gz" build
}

for arch in "$@"; do
  echo "$(date +%H:%M:%S) $arch"
  mkdir -p "$stage/$arch/build"
  to=$stage/$arch/build
  case $arch in
  arm64)
    whole
    tools/dev build host    # the same core, with the release's number
    app arm64 "$root/build/mast.framework" build/app/Mast.app
    cp -Rc build/mast.framework build/Mast.app "$to/"
    # The package without the core can be made again from these, by `tools/dev build host`.
    mkdir -p "$to/tree/build" "$to/third_party" "$to/engines"
    git archive HEAD runtime signatures api-layer tools cpu host linux include assets bridges readers resources third_party third_party_licensing.md LICENSE | tar -x -C "$to/tree"
    for file in runtime.o cpu.o tables.s text.s thunks.s; do cp -c "build/tree/build/$file" "$to/tree/build/"; cp -c "build/tree/build/$file" "$to/"; done
    ln -s ../../src "$to/tree/src"
    cp -Rc build/tree/build/resources "$to/tree/build/"
    cp -c build/probe.txt build/probe32.txt "$to/"
    for part in native fonts windows bundle.txt; do cp -Rc "build/third_party/$part" "$to/third_party/"; done
    mono "$to/mast.framework" "$to/third_party/mono"
    for engine in build/mast.framework/Versions/A/Bridges/*/; do
      name=$(basename "$engine"); [ -d "bridges/$name" ] || cp -Rc "${engine%/}" "$to/engines/"
    done
    ;;
  x86_64)
    release=$root/build/release/x86_64
    mkdir -p "$release"
    MAST_SIGN_RELEASE=$MAST_IDENTITY bash host/build-intel.sh "$release/mast.framework" > /dev/null
    codesign --verify --strict --deep "$release/mast.framework"
    app x86_64 "$release/mast.framework" build/intel/app/Mast.app
    # For developers without a certificate, as the build is made to be.
    bash host/build-intel.sh > /dev/null
    mkdir -p "$to/intel/third_party"
    cp -Rc build/intel/mast.framework build/intel/Mast.app build/intel/bridges build/intel/runtime.o build/intel/runtime.made "$to/intel/"
    cp -c build/probe.txt build/probe32.txt "$to/"    # what `tools/dev check` compares with
    for part in native fonts windows bundle.txt; do cp -Rc "build/intel/third_party/$part" "$to/intel/third_party/"; done
    mono "$to/intel/mast.framework" "$to/intel/third_party/mono"
    ;;
  *) fail "arm64 or x86_64, not $arch" ;;
  esac
  # What a package without its libraries still does: start, without video, sound of games' videos and controllers.
  case $arch in arm64) made=build/mast.framework ;; *) made=$root/build/release/x86_64/mast.framework ;; esac
  for library in libavcodec libgstreamer-1.0 libSDL2 libSDL3 libgnutls libusb; do
    file=$(find "$made/Versions/A/Libraries/Bundled" -maxdepth 1 -name "$library*.dylib" 2> /dev/null | head -1)
    [ -n "$file" ] && lipo "$file" -verify_arch "$arch" || fail "$library for $arch isn't in the package"
  done
  [ ! -e "$to/mast.framework/Versions/A/Bridges/D3DMetal/D3DMetal.framework" ] || fail "Apple's D3DMetal is in the package, which only a person may put there"
  case $arch in arm64) archive arm64 build/mast.framework ;; *) archive x86_64 build/intel/mast.framework ;; esac
done
(cd "$out" && shasum -a 256 Mast-build-*.zip Mast-"$number"-dev-*.tar.gz | tee SHA256SUMS)
echo "for the workflow: $(shasum -a 256 "$out/SHA256SUMS" | cut -c1-64)"
