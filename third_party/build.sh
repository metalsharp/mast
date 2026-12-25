#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/build.sh [NAME...]: builds the packages of third_party/sources.txt, or those named and what they need,
# from src/, which third_party/fetch.sh fills. src/ is only read. The results:
#
#     build/third_party/native/lib            arm64 libraries for the Mac, and GStreamer's plugins in gstreamer-1.0
#     build/third_party/native/include        their headers
#     build/third_party/windows/x86_64, i686  the DLLs of SDL
#     build/third_party/fonts                 the fonts
#
# A package is built again when its source, its recipe here or a package that it needs has changed. JOBS says how many
# compilers run at once, 3 if not set. LLVM_MINGW is the folder of llvm-mingw for the DLLs; without it, the newest one
# in build/downloads and then the one on PATH are used. Needs meson, ninja, cmake, pkg-config and bison 3 or later.
#
# TARGET says for which processor and system the Mac's libraries are: arm64-apple-macos27.0 if not set, and
# x86_64-apple-macos15.0 for the build for Rosetta 2 (docs/rosetta.md), whose results are in build/intel/third_party. That
# one needs nasm as well.
#
# No library here needs one of Homebrew's: the compilers and pkg-config see the SDK and native/ only.
set -euo pipefail
cd "$(dirname "$0")/.."
real=$PWD
export JOBS=${JOBS:-3}
TARGET=${TARGET:-arm64-apple-macos27.0}
arch=${TARGET%%-*} minimum=${TARGET##*macos} made=build/third_party link=mast-third-party
case $arch in arm64) ;; x86_64) made=build/intel/third_party link=mast-third-party-intel ;; *) echo "third_party/build.sh: no libraries for $TARGET" >&2; exit 1 ;; esac
export LC_ALL=C MACOSX_DEPLOYMENT_TARGET=$minimum SOURCE_DATE_EPOCH=1767225600 ZERO_AR_DATE=1
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CPATH LIBRARY_PATH C_INCLUDE_PATH PKG_CONFIG_PATH DYLD_LIBRARY_PATH 2>/dev/null || true

# The path of this folder may have spaces, which autoconf, make and FFmpeg can't take. They get a link without spaces,
# in the folder for temporary files that only this user can write.
root="$(getconf DARWIN_USER_TEMP_DIR)"; root="${root%/}/$link"
if [ -L "$root" ]; then rm "$root"; fi
ln -s "$real" "$root"
out=$root/$made
native=$out/native
prefix=/opt/mast            # what the packages are told; nothing is ever put there
mkdir -p "$native/lib/pkgconfig" "$native/include" "$native/bin" "$out/tools" build/logs

# The only programs that builds find: the system's, and these.
tool() { # NAME PATH
  [ -x "$2" ] || { echo "third_party/build.sh needs $1" >&2; exit 1; }
  ln -sfn "$2" "$out/tools/$1"
}
if [ ! -e "$out/tools/.ready" ]; then
  for t in meson ninja cmake pkg-config; do tool $t "$(command -v $t || echo none)"; done
  b=none; for d in "$(brew --prefix bison 2>/dev/null || true)/bin/bison" "$(command -v bison)"; do
    if [ -x "$d" ] && [ "$("$d" --version | sed -n '1s/.* \([0-9]*\)\..*/\1/p')" -ge 3 ]; then b=$d; break; fi
  done
  tool bison "$b"
  # A function that the oldest system lacks is an error where the source calls it without asking. arm64's is the newest.
  careful=; if [ $arch = x86_64 ]; then tool nasm "$(command -v nasm || echo none)"; careful='-Werror=unguarded-availability-new '; fi
  # The compilers. No path of this machine may be left in what they make.
  for t in clang clang++; do
    printf '#!/bin/bash\nexec /usr/bin/%s -arch %s -mmacosx-version-min=%s %s"-ffile-prefix-map=%s/=" "-ffile-prefix-map=%s/=" "$@"\n' \
      $t $arch $minimum "$careful" "$root" "$real" > "$out/tools/$t"
    chmod +x "$out/tools/$t"
  done
  for t in cc gcc; do ln -sfn clang "$out/tools/$t"; done
  for t in c++ g++; do ln -sfn clang++ "$out/tools/$t"; done
  touch "$out/tools/.ready"
fi
export PATH="$out/tools:$native/bin:/usr/bin:/bin:/usr/sbin:/sbin"
export CC=clang CXX=clang++ OBJC=clang OBJCXX=clang++
export PKG_CONFIG_LIBDIR="$native/lib/pkgconfig" PKG_CONFIG=pkg-config
flags="-O2 -I$native/include"
links="-L$native/lib -Wl,-headerpad_max_install_names -Wl,-dead_strip_dylibs -Wl,-rpath,$native/lib"

# Memory: a package begins only with 35% free.
breathe() {
  local said=
  while [ "$(sysctl -n kern.memorystatus_level)" -lt 35 ]; do
    [ -n "$said" ] || { echo "waiting for memory"; said=1; }
    sleep 10
  done
}

# finish STAGE: gives what a package installed in STAGE its last form, and puts it into native/. Every library is called
# @rpath/NAME, finds others beside itself (plugins: in the folder above) and has no symbols for debuggers. Of the names
# that links give a library, the one it is called and the one to link with stay.
finish() {
  local stage=$1$prefix f id name dep link short rp kept links_of
  mkdir -p "$stage/lib" "$stage/bin"
  find "$stage" -name '*.la' -delete
  if [ -d "$stage/lib/pkgconfig" ]; then sed -i '' "s|$prefix|$native|g" "$stage"/lib/pkgconfig/*.pc; fi
  if [ -d "$stage/share/pkgconfig" ]; then
    sed -i '' "s|$prefix|$native|g" "$stage"/share/pkgconfig/*.pc; mkdir -p "$stage/lib/pkgconfig"; mv "$stage"/share/pkgconfig/*.pc "$stage/lib/pkgconfig/"
  fi
  find "$stage/lib" "$stage/bin" -type f | while read -r f; do
    case $(file -b "$f") in *Mach-O*) ;; *) continue;; esac
    case $f in *.a) continue;; esac
    chmod u+w "$f"
    strip -S -x "$f" 2>/dev/null
    otool -l "$f" | awk '$1=="cmd"{c=$2} $1=="path" && c=="LC_RPATH"{print $2}' | sort -u | while read -r rp; do install_name_tool -delete_rpath "$rp" "$f"; done
    otool -L "$f" | awk 'NR>1{print $1}' | sort -u | while read -r dep; do
      case $dep in "$prefix"/*|"$native"/*) install_name_tool -change "$dep" "@rpath/$(basename "$dep")" "$f";; esac
    done
    case $f in
      */lib/gstreamer-1.0/*) install_name_tool -id "@rpath/gstreamer-1.0/$(basename "$f")" -add_rpath @loader_path/.. "$f";;
      */lib/*)
        name=$(basename "$(otool -D "$f" | tail -1)")
        install_name_tool -id "@rpath/$name" -add_rpath @loader_path "$f"
        short= links_of=
        for link in "$stage"/lib/*.dylib; do
          if [ -L "$link" ] && [ "$link" -ef "$f" ]; then
            kept=$(basename "$link"); links_of="$links_of $kept"
            if [ -z "$short" ] || [ ${#kept} -lt ${#short} ]; then short=$kept; fi
          fi
        done
        for link in $links_of; do rm "$stage/lib/$link"; done
        if [ "$(basename "$f")" != "$name" ]; then mv "$f" "$stage/lib/$name"; f=$stage/lib/$name; fi
        if [ -n "$short" ] && [ "$short" != "$name" ]; then ln -s "$name" "$stage/lib/$short"; fi;;
      *) install_name_tool -add_rpath @loader_path/../lib "$f";;
    esac 2>&1 | { grep -v 'will invalidate the code signature' || true; }
  done
  # Signed after the renaming, for this machine only. host/build.sh signs what goes into the framework.
  find "$stage/lib" "$stage/bin" -type f | while read -r f; do
    case $f in *.a) continue;; esac
    case $(file -b "$f") in *Mach-O*) codesign -f -s - "$f" 2>/dev/null;; esac
  done
  local part; for part in lib include bin share; do
    if [ -d "$stage/$part" ]; then mkdir -p "$native/$part"; cp -RP "$stage/$part/" "$native/$part/"; fi
  done
}

# How the packages are configured, by what they use. Each runs in the package's own folder of build/third_party, which
# is empty, with $src the source, and installs into the folder stage there. `finish` takes it from there.
autotools() { # OPTIONS...
  "$src/configure" --prefix=$prefix --disable-static --enable-shared --disable-dependency-tracking \
    CFLAGS="$flags" CXXFLAGS="$flags" LDFLAGS="$links" "$@"
  make -j"$JOBS"
  make install DESTDIR="$PWD/stage"
}
mesonic() { # OPTIONS...
  CFLAGS="$flags" CXXFLAGS="$flags" OBJCFLAGS="$flags" OBJCXXFLAGS="$flags" LDFLAGS="$links" \
    meson setup . "$src" --prefix=$prefix --libdir=lib --buildtype=release -Doptimization=2 --wrap-mode=nodownload "$@"
  ninja -j"$JOBS"
  DESTDIR="$PWD/stage" meson install --no-rebuild --quiet
}
cmaked() { # OPTIONS...
  cmake -G Ninja -S "$src" -B . -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-O2 -DCMAKE_INSTALL_PREFIX=$prefix \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_NAME_DIR=$prefix/lib -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=27.0 -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local" -DCMAKE_PREFIX_PATH="$native" \
    -DCMAKE_SHARED_LINKER_FLAGS="-Wl,-headerpad_max_install_names -Wl,-dead_strip_dylibs" "$@"
  ninja -j"$JOBS"
  DESTDIR="$PWD/stage" ninja install
}

needs_libusb=
build_libusb() {
  autotools
  # SDL opens it by the name libusb-1.0.dylib, so that is the file's.
  install_name_tool -id @rpath/libusb-1.0.dylib stage$prefix/lib/libusb-1.0.0.dylib
}

needs_sdl3=libusb
build_sdl3() {
  # hidapi's drivers are all in. libusb is loaded when it is there: SDL works without it, but without wired Xbox 360 pads.
  cmaked -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_X11=OFF \
    -DSDL_HIDAPI=ON -DSDL_HIDAPI_JOYSTICK=ON -DSDL_HIDAPI_LIBUSB=ON -DSDL_HIDAPI_LIBUSB_SHARED=ON -DSDL_CCACHE=OFF
}

needs_sdl2=sdl3
build_sdl2() {
  cmaked -DSDL2COMPAT_TESTS=OFF -DSDL2COMPAT_X11=OFF -DSDL2COMPAT_STATIC=OFF
}

needs_dav1d=
build_dav1d() { mesonic -Ddefault_library=static -Denable_tools=false -Denable_tests=false; }

needs_ffmpeg=dav1d
build_ffmpeg() {
  # Only LGPL parts, no network, and only the formats that docs name. Off on purpose, until their licences have had a
  # look: VC-1, WMV, WMA, MSS, XMA and ASF. H.264 and HEVC are decoded by VideoToolbox, which FFmpeg can only use with
  # its own decoder built in; AAC by AudioToolbox alone.
  # libavutil/aarch64/crc.S says it is under the GPL, though LICENSE.md doesn't name it: without arm-crc and eor3 there is
  # nothing left in it, and checksums are made by the C code.
  local video=h264,hevc,vp8,vp9,av1,libdav1d,theora,mpeg1video,mpeg2video,mpeg4,mjpeg,bink,smacker
  local audio=aac_at,vorbis,opus,flac,mp1float,mp2float,mp3float,'pcm_*','adpcm_*',binkaudio_dct,binkaudio_rdft,smackaud
  "$src/configure" --prefix=$prefix --cc=clang --cxx=clang++ --objcc=clang --install-name-dir=@rpath --enable-shared --disable-static \
    --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-debug --disable-network \
    --disable-avdevice --enable-pthreads --enable-zlib --enable-videotoolbox --enable-audiotoolbox --enable-libdav1d \
    --disable-arm-crc --disable-eor3 --pkg-config=pkg-config --pkg-config-flags=--static \
    --enable-decoder="$video,$audio" --disable-decoder='pcm_alaw_at,pcm_mulaw_at,adpcm_ima_qt_at' \
    --enable-hwaccel=h264_videotoolbox,hevc_videotoolbox,vp9_videotoolbox,av1_videotoolbox,mpeg1_videotoolbox,mpeg2_videotoolbox,mpeg4_videotoolbox \
    --enable-demuxer=mov,matroska,avi,ogg,wav,mp3,aac,flac,mpegps,mpegts,mpegvideo,bink,binka,smacker,ivf \
    --enable-parser=aac,aac_latm,av1,flac,h264,hevc,mjpeg,mpeg4video,mpegaudio,mpegvideo,opus,vorbis,vp3,vp8,vp9 \
    --enable-bsf=null,extract_extradata,h264_mp4toannexb,hevc_mp4toannexb,aac_adtstoasc,mpeg4_unpack_bframes,vp9_superframe,vp9_superframe_split,av1_frame_merge,av1_frame_split \
    --enable-encoder=pcm_s16le,wrapped_avframe --enable-muxer=wav,null --enable-protocol=file \
    --enable-filter=yadif,aresample,scale,null,anull,format,aformat
  make -j"$JOBS"
  make install DESTDIR="$PWD/stage"
}

needs_gmp=
build_gmp() { autotools --with-pic CFLAGS="$flags -std=gnu17"; }

needs_nettle=gmp
build_nettle() { autotools --libdir=$prefix/lib --disable-documentation --disable-openssl --enable-arm64-crypto --enable-arm64-sha2; }

needs_libtasn1=
build_libtasn1() { autotools --disable-doc; }

needs_gnutls="nettle libtasn1"
build_gnutls() {
  # The library alone: the programs are under the GPL. Certificates that the Mac trusts come from Security.framework.
  autotools --disable-doc --disable-tools --disable-tests --disable-cxx --disable-nls --disable-libdane --disable-full-test-suite \
    --with-included-unistring --without-p11-kit --without-idn --without-tpm --without-tpm2 --without-zlib --without-brotli --without-zstd
}

needs_libffi=
build_libffi() { autotools --disable-docs --disable-multi-os-directory; }

needs_pcre2=
build_pcre2() { autotools --enable-pcre2-8 --disable-pcre2-16 --disable-pcre2-32 --disable-jit; }

needs_proxy_libintl=
build_proxy_libintl() { mesonic; }

needs_glib="libffi pcre2 proxy-libintl"
build_glib() {
  mesonic -Dtests=false -Dinstalled_tests=false -Dintrospection=disabled -Dnls=disabled -Dman-pages=disabled -Ddocumentation=false \
    -Ddtrace=disabled -Dsystemtap=disabled -Dsysprof=disabled
}

needs_libogg=
build_libogg() { autotools --disable-shared --enable-static --with-pic; }

with_ogg() { sed -i '' 's/^Requires.private/Requires/' stage$prefix/lib/pkgconfig/*.pc; } # as they are static

needs_libvorbis=libogg
build_libvorbis() { cmaked -DBUILD_SHARED_LIBS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5; with_ogg; }

needs_libtheora=libogg
build_libtheora() { autotools --disable-shared --enable-static --with-pic --disable-examples --disable-oggtest --disable-vorbistest --disable-spec --disable-doc; with_ogg; }

needs_opus=
build_opus() { autotools --disable-shared --enable-static --with-pic --disable-doc --disable-extra-programs; }

gst() { mesonic -Dauto_features=disabled -Dtests=disabled -Dexamples=disabled -Dnls=disabled -Ddoc=disabled -Dintrospection=disabled \
  -Dpackage-origin=https://gstreamer.freedesktop.org "$@"; }

needs_gstreamer=glib
build_gstreamer() { gst -Dtools=enabled -Dbenchmarks=disabled -Dptp-helper=disabled; }

needs_gst_plugins_base="gstreamer libogg libvorbis libtheora opus"
build_gst_plugins_base() {
  gst -Dplayback=enabled -Dtypefind=enabled -Dapp=enabled -Daudioconvert=enabled -Daudioresample=enabled -Dvideoconvertscale=enabled \
    -Dvolume=enabled -Daudiotestsrc=enabled -Dvideotestsrc=enabled -Dogg=enabled -Dvorbis=enabled -Dtheora=enabled -Dopus=enabled \
    -Dgl=enabled -Dgl_api=opengl -Dgl_platform=cgl -Dgl_winsys=cocoa
}

needs_gst_plugins_good=gst-plugins-base
build_gst_plugins_good() { # has no option "introspection", which gst sets
  mesonic -Dauto_features=disabled -Dtests=disabled -Dexamples=disabled -Dnls=disabled -Ddoc=disabled \
    -Dpackage-origin=https://gstreamer.freedesktop.org -Disomp4=enabled -Dmatroska=enabled -Davi=enabled -Dwavparse=enabled -Daudioparsers=enabled -Did3demux=enabled
}

needs_gst_plugins_bad=gst-plugins-base
build_gst_plugins_bad() {
  # applemedia has the decoders of VideoToolbox and AudioToolbox; the others split and name what they decode. adpcmdec is
  # for IMA ADPCM in WAV: FFmpeg's decoder wants to know the bits of a sample, which GStreamer doesn't tell it.
  gst -Dapplemedia=enabled -Dvideoparsers=enabled -Dmpegdemux=enabled -Dmpegtsdemux=enabled -Divfparse=enabled -Dadpcmdec=enabled -Dgl=enabled -Dgpl=disabled
}

needs_gst_libav="gst-plugins-base ffmpeg"
build_gst_libav() { mesonic -Dtests=disabled -Ddoc=disabled; }

mingw() {
  local d
  if [ -z "${LLVM_MINGW:-}" ]; then
    for d in "$root"/build/downloads/llvm-mingw*; do if [ -x "$d/bin/x86_64-w64-mingw32-clang" ]; then LLVM_MINGW=$d; fi; done
  fi
  if [ -z "${LLVM_MINGW:-}" ]; then d=$(command -v x86_64-w64-mingw32-clang || true); LLVM_MINGW=${d%/bin/*}; fi
  [ -x "${LLVM_MINGW:-none}/bin/x86_64-w64-mingw32-clang" ] || { echo "set LLVM_MINGW to the folder of llvm-mingw" >&2; exit 1; }
}
dll() { # DLL OPTIONS...: a package of SDL's for both kinds of Windows programs
  local file=$1 arch; shift
  mingw
  for arch in x86_64 i686; do
    env -u CC -u CXX -u OBJC -u OBJCXX -u MACOSX_DEPLOYMENT_TARGET -u PKG_CONFIG_LIBDIR PATH="$LLVM_MINGW/bin:$PATH" \
      cmake -G Ninja -S "$src" -B $arch -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-O2 -DCMAKE_SYSTEM_NAME=Windows \
      -DCMAKE_SYSTEM_PROCESSOR=$arch -DCMAKE_C_COMPILER=$arch-w64-mingw32-clang -DCMAKE_CXX_COMPILER=$arch-w64-mingw32-clang++ \
      -DCMAKE_RC_COMPILER=$arch-w64-mingw32-windres -DCMAKE_FIND_ROOT_PATH="$out/windows/$arch" \
      -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
      -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY -DCMAKE_C_FLAGS="\"-ffile-prefix-map=$root/=\" \"-ffile-prefix-map=$real/=\"" \
      -DCMAKE_SHARED_LINKER_FLAGS="-static -s" -DCMAKE_INSTALL_PREFIX="$out/windows/$arch" "$@"
    PATH="$LLVM_MINGW/bin:$PATH" ninja -C $arch -j"$JOBS"
    ninja -C $arch install
    cp "$out/windows/$arch/bin/$file" "$out/windows/$arch/$file" # bin's is the one that CMake looks for
  done
}
needs_sdl3_windows=
build_sdl3_windows() { dll SDL3.dll -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_CCACHE=OFF; }
needs_sdl2_windows=sdl3-windows
build_sdl2_windows() { dll SDL2.dll -DSDL2COMPAT_TESTS=OFF -DSDL2COMPAT_STATIC=OFF; }

needs_fonts=
build_fonts() {
  local to=$out/fonts f
  rm -rf "${out:?}/fonts"; mkdir -p "$to"
  cp "$src"/liberation/*.ttf "$src"/carlito/*.ttf "$src"/caladea/*.ttf "$src"/selawik/*.ttf "$to/"
  cp "$src"/noto-symbols2/NotoSansSymbols2/hinted/ttf/NotoSansSymbols2-Regular.ttf "$to/"
  # Inconsolata's width of 110% is the one of Consolas. Of DejaVu, the faces that Tahoma and Verdana have.
  for f in SemiExpanded SemiExpandedBold; do cp "$src/inconsolata/fonts/ttf/Inconsolata-$f.ttf" "$to/"; done
  for f in "" -Bold -Oblique -BoldOblique; do cp "$src/dejavu/ttf/DejaVuSans$f.ttf" "$to/"; done
  chmod 644 "$to"/*
}

all="libusb sdl3 sdl2 dav1d ffmpeg gmp nettle libtasn1 gnutls libffi pcre2 proxy-libintl glib libogg libvorbis libtheora opus
  gstreamer gst-plugins-base gst-plugins-good gst-plugins-bad gst-libav sdl3-windows sdl2-windows fonts"

# For another target the recipes are the same but for this. They are changed here and not written with variables, so
# that the text of arm64's, which `stamp` looks at, and with it what was built, stays.
if [ $arch != arm64 ]; then
  change() { eval "$(declare -f "$1" | sed "$2")"; } # FUNCTION SED
  # The packages must not go by the processor of the Mac that builds.
  change autotools "s/--enable-shared/--enable-shared --host=$arch-apple-darwin24 --build=$(uname -m | sed s/arm64/aarch64/)-apple-darwin24/"
  change cmaked "s/OSX_ARCHITECTURES=arm64/OSX_ARCHITECTURES=$arch -DCMAKE_SYSTEM_NAME=Darwin -DCMAKE_SYSTEM_PROCESSOR=$arch/; s/27\.0/$minimum/"
  change mesonic 's/--wrap-mode=nodownload/--wrap-mode=nodownload --cross-file "$out\/tools\/target.ini"/'
  change build_ffmpeg "s/--disable-arm-crc --disable-eor3/--arch=$arch --target-os=darwin/"
  # Its parts for newer processors are taken when it runs, by what the processor says that it has.
  change build_nettle 's/--enable-arm64-crypto --enable-arm64-sha2/--enable-fat/'
  # What the C library got after macOS 15.0: configure and Meson find it by linking, which says nothing about the system it will run on.
  newer='aio_readv aio_writev dup3 fchflagsat fdclosedir fdscandir getumask pipe2 scandirat strchrnul'
  for f in $newer; do export ac_cv_func_$f=no gl_cv_onwards_func_$f='future OS version'; done
  printf '%s\n' '[binaries]' "c = 'clang'" "cpp = 'clang++'" "objc = 'clang'" "objcpp = 'clang++'" "ar = 'ar'" "strip = 'strip'" "nasm = 'nasm'" "pkg-config = 'pkg-config'" \
    '[properties]' 'needs_exe_wrapper = false' $(printf 'has_function_%s=false ' $newer) '[host_machine]' "system = 'darwin'" "subsystem = 'macos'" "kernel = 'xnu'" "cpu_family = '$arch'" "cpu = '$arch'" "endian = 'little'" > "$out/tools/target.ini"
fi

common=$(declare -f finish autotools mesonic cmaked gst dll; echo "$flags $links")
done=" "
stamp() { # NAME: what the package is made of: its source, its recipe, and the same of what it needs
  local id=${1//-/_} needs n
  needs=needs_$id
  { grep "^${1%-windows}[ /]" third_party/sources.txt; echo "$common"; declare -f "build_$id"
    if [ -d "third_party/patches/$1" ]; then cat "third_party/patches/$1"/*; fi
    for n in ${!needs}; do stamp "$n"; done; } | shasum -a 256 | cut -c1-64
}
build() { # NAME
  local name=$1 id=${1//-/_} needs n work log want
  case $done in *" $name "*) return;; esac
  declare -f "build_$id" >/dev/null || { echo "no package $name" >&2; exit 1; }
  needs=needs_$id
  for n in ${!needs}; do build "$n"; done
  done="$done$name "
  work=$out/$name-build log=$root/build/logs/${link#mast-}-$name.log want=$(stamp "$name")
  if [ -f "$work/.done" ] && [ "$(cat "$work/.done")" = "$want" ]; then return; fi
  breathe
  echo "$(date +%H:%M:%S) $name"
  rm -rf "${out:?}/${name:?}-build"; mkdir -p "$work"
  src=$root/src/${name%-windows}
  [ -d "$src" ] || { echo "src/${name%-windows} is missing: run third_party/fetch.sh" >&2; exit 1; }
  if [ -d "third_party/patches/$name" ]; then
    cp -R "$src" "$work/source"; src=$work/source
    for n in "$real/third_party/patches/$name"/*.patch; do patch -d "$src" -p1 < "$n"; done
  fi
  # Not `if (...)`: that would turn off set -e inside.
  set +e
  ( set -e; cd "$work"; "build_$id"; if [ -d stage ]; then finish "$PWD/stage"; fi ) > "$log" 2>&1 < /dev/null
  n=$?
  set -e
  if [ $n != 0 ]; then echo "$name failed, see build/logs/${link#mast-}-$name.log:" >&2; tail -25 "$log" >&2; exit 1; fi
  echo "$want" > "$work/.done"
}
if [ $# -gt 0 ]; then for p in "$@"; do build "$p"; done; else for p in $all; do build $p; done; fi

# What a program that runs in Mast needs of native/lib, and nothing that only builds and tests need: build/third_party/
# bundle.txt, one path in native/ a line.
bundle() {
  local list="$out/bundle.txt" more f d
  ( cd "$native"
    ls lib/libav{codec,format,util}.*.dylib lib/libsw{scale,resample}.*.dylib lib/libSDL2-2.0.0.dylib lib/libSDL3.0.dylib lib/libusb-1.0.dylib lib/libgnutls.*.dylib \
      lib/libgstapp-1.0.0.dylib lib/gstreamer-1.0/*.dylib | grep -vE '/libgst(opengl|audiotestsrc|videotestsrc)\.dylib' > "$list"
    more=1
    while [ $more = 1 ]; do
      more=0
      for f in $(cat "$list"); do for d in $(otool -L "$f" | awk 'NR>1 && /@rpath/{print $1}'); do
        d=lib/${d#@rpath/}; if ! grep -qxF "$d" "$list"; then echo "$d" >> "$list"; more=1; fi
      done; done
    done
    sort -o "$list" "$list"
    for f in $(cat "$list"); do stat -f %z "$f"; done | awk '{s+=$1} END{printf "to bundle: %d libraries, %.1f MB\n", NR, s/1e6}'
  )
}
if [ -f "$out/gst-libav-build/.done" ] && [ -f "$out/gnutls-build/.done" ] && [ -f "$out/sdl2-build/.done" ]; then bundle; fi
echo "third party: done"
