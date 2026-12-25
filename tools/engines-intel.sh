#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tools/engines-intel.sh [ENGINE...]: builds the graphics engines' bridges for the build for Rosetta 2 (docs/rosetta.md), all of
# them or those named, of mullion, metalvulkan, dxvk, winemetalgl, metalcl and d3dmetal-native. The engines' own checkouts, src/ or ENGINES,
# are only read: this makes a copy of each one's sources in build/intel/engines, changes the processor and the oldest
# system in the copy, and runs the engine's own tools/build-mast-*.sh there. What is changed is in `turn`, and each
# change has to be found. What the engine's source itself needs is in third_party/patches/engines.
#
#   build/intel/bridges/NAME    the bridges, which host/build-intel.sh puts into the package
#
# TARGET is as for third_party/build.sh, JOBS how many compilers run at once (3). LLVM_INTEL is a static LLVM 23 with Clang and
# SPIRV-LLVM-Translator for x86-64, for mullion (whose shader compiler is made with it) and metalcl. Mullion needs an Xcode
# with Metal's toolchain, by DEVELOPER_DIR. dxvk needs glslang and a widl. The sources that metalvulkan and dxvk are
# made of are taken as src/metalvulkan/mast/prepare-*.sh left them in src/metalvulkan/build/mast-sources.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD engines=${ENGINES:-$PWD/src} work=$PWD/build/intel/engines bridges=$PWD/build/intel/bridges
TARGET=${TARGET:-x86_64-apple-macos15.0}
arch=${TARGET%%-*} minimum=${TARGET##*macos}
export JOBS=${JOBS:-3} MACOSX_DEPLOYMENT_TARGET=$minimum LC_ALL=C
mkdir -p "$work" "$bridges" build/logs
fail() { echo "tools/engines-intel.sh: $1" >&2; exit 1; }

# copy ENGINE [MORE...]: the files that git has of it, without the module for Wine, and MORE that git doesn't have. Files
# that are as they were keep their times, so that only the others are compiled again.
copy() {
  local name=$1 more; shift
  [ -d "$engines/$name" ] || fail "there is no $engines/$name: tools/engines.sh fetch, or name the folder in ENGINES"
  mkdir -p "$work/$name"
  git -C "$engines/$name" ls-files --recurse-submodules | grep -vE '^(src/wine|toolchain)/' > "$work/$name.files"
  rsync -a --files-from="$work/$name.files" "$engines/$name/" "$work/$name/"
  for more in "$@"; do
    [ -e "$engines/$name/$more" ] || fail "there is no $engines/$name/$more"
    mkdir -p "$(dirname "$work/$name/$more")"; rsync -a --delete "$engines/$name/$more" "$(dirname "$work/$name/$more")/"
  done
}
# turn FILE SED...: changes a file of the copy; each expression has to change something
turn() {
  local file=$1 before; shift
  for change in "$@"; do
    before=$(shasum < "$file"); sed -E -i '' "$change" "$file"
    [ "$before" != "$(shasum < "$file")" ] || fail "nothing in $file for: $change"
  done
}
# What the oldest system lacks is told of, where an engine's own build is silent about it.
told='s/ -Wno-unguarded-availability-new//'
# patched ENGINE: third_party/patches/engines/ENGINE.patch, unless the engine has taken it by now
patched() {
  local patch=$root/third_party/patches/engines/$1.patch
  if patch -p1 -R -s -f --dry-run < "$patch" > /dev/null 2>&1; then echo "$1 has the patch"; else patch -p1 -s < "$patch"; fi
}
script() { turn "$1" "s/arm64/$arch/g" "s/27\\.0/$minimum/g" "${@:2}"; }
take() { rm -rf "${bridges:?}/$1"; cp -R "bridge-out/$1" "$bridges/"; }

build_mullion() {
  copy mullion artifacts-ngx; cd "$work/mullion"; patched mullion
  # the check of the fork's commit asks git, which the copy isn't in
  script tools/build-mast-bridge.sh '/^git merge-base/d'
  CC="clang -arch $arch" CXX="clang++ -arch $arch" OBJC="clang -arch $arch" tools/build-mast-bridge.sh "$root/include" "${LLVM_INTEL:?names a static LLVM for x86-64}"
  take Mullion
}
build_metalvulkan() {
  copy metalvulkan artifacts/metal-shaderconverter artifacts/dxbcconverter artifacts/ngx-signed build/mast-sources; cd "$work/metalvulkan"
  (cd build/mast-sources && patched moltenvk)
  script tools/build-mast-bridge.sh '/^mast\/prepare-sources.sh/d'
  script mast/CMakeLists.txt "$told"
  tools/build-mast-bridge.sh "$root/include"
  take MetalVulkan
}
build_dxvk() {
  copy metalvulkan artifacts/metal-shaderconverter artifacts/dxbcconverter artifacts/ngx-signed build/mast-sources; cd "$work/metalvulkan"
  (cd build/mast-sources && patched dxvk)
  script tools/build-mast-dxvk.sh '/^mast\/prepare-/d'
  turn build/mast-sources/vkd3d-proton/libs/mast/link.sh "s/-arch arm64/-arch $arch -mmacosx-version-min=$minimum/"
  CC="clang -arch $arch" CXX="clang++ -arch $arch" OBJC="clang -arch $arch" OBJCXX="clang++ -arch $arch" tools/build-mast-dxvk.sh "$root/include" "$engines/mullion/external/nvapi"
  take DXVK
}
build_winemetalgl() {
  copy winemetalgl; cd "$work/winemetalgl"; patched winemetalgl
  script tools/build-mast-bridge.sh; script mast/CMakeLists.txt
  tools/build-mast-bridge.sh "$root/include"
  take WineMetalGL
}
build_metalcl() {
  copy metalcl; cd "$work/metalcl"; turn CMakeLists.txt "$told"
  script tools/build-mast-bridge.sh
  tools/build-mast-bridge.sh "$root/include" "${LLVM_INTEL:?names a static LLVM for x86-64}"
  take MetalCL
}
# Apple's D3DMetal has x86-64 code in every version, and isn't needed to build this.
build_d3dmetal-native() {
  copy d3dmetal-native subprojects/directx-native; cd "$work/d3dmetal-native"
  script tools/build-mast-bridge.sh "s/setup build-mast \\./setup build-mast . --cross-file build-macos-$arch.txt/"
  turn "build-macos-$arch.txt" "s/min=14\\.0/min=$minimum/"
  MAST_NGX_CORE="$engines/mullion/artifacts-ngx/x86_64-windows/nvngx.dll" tools/build-mast-bridge.sh "$root/include"
  take D3DMetal
}

[ $# -gt 0 ] || set -- mullion metalvulkan dxvk winemetalgl metalcl d3dmetal-native
for engine in "$@"; do
  declare -f "build_$engine" > /dev/null || fail "no engine $engine"
  echo "$(date +%H:%M:%S) $engine"
  set +e; ( set -e; "build_$engine" ) > "build/logs/intel-$engine.log" 2>&1; code=$?; set -e
  [ $code = 0 ] || { echo "$engine failed, see build/logs/intel-$engine.log:" >&2; tail -25 "build/logs/intel-$engine.log" >&2; exit 1; }
done
echo "engines: done, in build/intel/bridges"
