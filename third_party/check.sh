#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/check.sh: tests what third_party/build.sh made. No sound is heard and no window opens. The clips are made
# with an ffmpeg on PATH that has encoders, but for Bink and Smacker (check/streams.py) and Theora (our GStreamer).
set -uo pipefail
cd "$(dirname "$0")/.."
native=$PWD/build/third_party/native work=$PWD/build/third_party/check here=$PWD/third_party/check
mkdir -p "$work"
failed=0
step() { echo "$1"; shift; if ! "$@"; then failed=1; echo "  ^ FAILED"; fi; }

libraries() { # what every library must be
  local f bad=0 n=0 x d
  for f in "$native"/lib/*.dylib "$native"/lib/gstreamer-1.0/*.dylib; do
    if [ -L "$f" ]; then continue; fi
    n=$((n+1)); x=${f#"$native"/lib/}
    [ "$(lipo -archs "$f")" = arm64 ] || { echo "  FAILED: $x is not only arm64"; bad=1; }
    otool -l "$f" | grep -A3 LC_BUILD_VERSION | grep -q 'minos 27.0' || { echo "  FAILED: $x is for another macOS"; bad=1; }
    [ "$(otool -D "$f" | tail -1)" = "@rpath/$x" ] || { echo "  FAILED: $x calls itself $(otool -D "$f" | tail -1)"; bad=1; }
    for d in $(otool -L "$f" | awk 'NR>2{print $1}'); do
      case $d in
        @rpath/*) [ -e "$native/lib/${d#@rpath/}" ] || { echo "  FAILED: $x needs $d"; bad=1; };;
        /usr/lib/*|/System/Library/Frameworks/*) ;;
        *) echo "  FAILED: $x needs $d"; bad=1;;
      esac
    done
    for d in $(otool -l "$f" | awk '$1=="cmd"{c=$2} $1=="path"&&c=="LC_RPATH"{print $2}'); do
      case $d in @loader_path*) ;; *) echo "  FAILED: $x looks in $d"; bad=1;; esac
    done
    if LC_ALL=C grep -aqE '/Volumes/|/Users/|/opt/homebrew|/var/folders' "$f"; then echo "  FAILED: $x has a path of this Mac in it"; bad=1; fi
    codesign -v "$f" 2>/dev/null || { echo "  FAILED: $x has no valid signature"; bad=1; }
  done
  echo "  $n libraries"
  return $bad
}
windows() {
  local a d f dump=${LLVM_MINGW:+$LLVM_MINGW/bin/}llvm-objdump bad=0
  command -v "$dump" >/dev/null || dump=x86_64-w64-mingw32-objdump
  for a in x86_64 i686; do for d in SDL3 SDL2; do
    f=build/third_party/windows/$a/$d.dll
    [ -f "$f" ] || { echo "  FAILED: no $f"; bad=1; continue; }
    echo "  $a $d.dll: $(file -b "$f" | cut -d, -f1), $("$dump" -p "$f" | grep -cE '^ +[0-9]+ .*SDL_') of SDL's functions, needs $("$dump" -p "$f" | sed -n 's/.*DLL Name: //p' | sort -fu | tr '\n' ' ')"
    if LC_ALL=C grep -aqE '/Volumes/|/Users/|/var/folders' "$f"; then echo "  FAILED: a path of this Mac in it"; bad=1; fi
  done; done
  return $bad
}
compile() { # NAME LIBRARIES...
  local n=$1; shift
  clang -std=c17 -O1 -Wall -Wno-deprecated-declarations -mmacosx-version-min=27.0 "$here/$n.c" -o "$work/$n" -I"$native/include" \
    -L"$native/lib" -Wl,-rpath,"$native/lib" "$@" && codesign -f -s - -o runtime --entitlements "$work/entitlements" "$work/$n" 2>/dev/null
}
clips() {
  local f v a bad=0; f=$(command -v ffmpeg) || { echo "  FAILED: no ffmpeg on PATH to make the clips"; return 1; }
  v="-f lavfi -i testsrc2=s=320x240:r=25:d=1" a="-f lavfi -i sine=440:r=44100:d=1"
  mk() { # FILE OPTIONS...: left alone if it is there
    local to=$1; shift
    if [ -s "$work/$to" ]; then return; fi
    "$f" -hide_banner -loglevel error -y "$@" "$work/$to" || { echo "  FAILED: $to not made"; rm -f "${work:?}/${to:?}"; bad=1; }
  }
  mk h264.mp4 $v $a -c:v libx264 -pix_fmt yuv420p -g 12 -c:a aac
  mk h264.ts $v $a -c:v libx264 -pix_fmt yuv420p -g 12 -c:a aac
  mk hevc.mp4 $v -c:v libx265 -x265-params log-level=error -pix_fmt yuv420p -tag:v hvc1
  mk vp8.webm $v $a -c:v libvpx -c:a vorbis -strict -2 -ac 2
  mk vp9.webm $v $a -c:v libvpx-vp9 -c:a libopus -ar 48000
  mk av1.mkv $v -c:v libsvtav1 -preset 10 -pix_fmt yuv420p 2>/dev/null
  mk vp9.ivf $v -c:v libvpx-vp9
  mk mpeg1.mpg $v $a -c:v mpeg1video -c:a mp2 -f mpeg
  mk mpeg2.ts $v $a -c:v mpeg2video -c:a mp2
  mk mpeg4.avi $v $a -c:v mpeg4 -vtag XVID -bf 2 -c:a libmp3lame
  mk mpeg4.mov $v $a -c:v mpeg4 -c:a adpcm_ima_qt
  mk mjpeg.avi $v $a -c:v mjpeg -pix_fmt yuvj420p -c:a pcm_s16le
  mk vorbis.ogg $a -c:a vorbis -strict -2 -ac 2; mk opus.ogg $a -c:a libopus -ar 48000; mk tone.flac $a -c:a flac; mk tone.mp3 $a -c:a libmp3lame
  mk tone.aac $a -c:a aac
  mk s16.wav $a -c:a pcm_s16le; mk u8.wav $a -c:a pcm_u8; mk s24.wav $a -c:a pcm_s24le; mk f32.wav $a -c:a pcm_f32le; mk mulaw.wav $a -c:a pcm_mulaw
  mk adpcm_ms.wav $a -c:a adpcm_ms; mk adpcm_ima.wav $a -c:a adpcm_ima_wav; mk adpcm_yamaha.wav $a -c:a adpcm_yamaha
  python3 -I "$here/streams.py" "$work" || bad=1
  return $bad
}
decode() { # with FFmpeg
  local bad=0
  d() { local file=$1; shift; "$work/ffmpeg" "$work/$file" "$@" || { echo "  ^ $file"; bad=1; }; }
  d h264.mp4 h264 aac_at hardware; d h264.ts h264 aac_at hardware; d hevc.mp4 hevc hardware
  d vp8.webm vp8 vorbis; d vp9.webm vp9 opus; d vp9.ivf vp9; d av1.mkv libdav1d
  d mpeg1.mpg mpeg1video mp2float; d mpeg2.ts mpeg2video mp2float
  d mpeg4.avi mpeg4 mp3float; d mpeg4.mov mpeg4 adpcm_ima_qt; d mjpeg.avi mjpeg pcm_s16le
  d theora.ogv theora vorbis; d bink.bik binkvideo binkaudio_rdft; d smacker.smk smackvid
  d vorbis.ogg vorbis; d opus.ogg opus; d tone.flac flac; d tone.mp3 mp3float; d tone.aac aac_at
  d s16.wav pcm_s16le; d u8.wav pcm_u8; d s24.wav pcm_s24le; d f32.wav pcm_f32le; d mulaw.wav pcm_mulaw
  d adpcm_ms.wav adpcm_ms; d adpcm_ima.wav adpcm_ima_wav; d adpcm_yamaha.wav adpcm_yamaha
  return $bad
}
play() { # with GStreamer
  local f files=()
  for f in h264.mp4 h264.ts hevc.mp4 vp8.webm vp9.webm vp9.ivf mpeg1.mpg mpeg2.ts mpeg4.avi mpeg4.mov mjpeg.avi theora.ogv vorbis.ogg opus.ogg \
    tone.flac tone.mp3 tone.aac s16.wav adpcm_ms.wav adpcm_ima.wav; do files+=("$work/$f"); done
  "$work/gst" "${files[@]}"
}

# The programs run with the hardened runtime, which takes only libraries of the same signer; ours are signed ad hoc.
cat > "$work/entitlements" <<'X'
<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>com.apple.security.cs.disable-library-validation</key><true/></dict></plist>
X
# As Mast should set them too: no helper program to look at plugins, H.264 and HEVC from VideoToolbox alone, and Motion
# JPEG from FFmpeg, as GStreamer's vtdec never ends with it.
export GST_REGISTRY="$work/registry.bin" GST_REGISTRY_FORK=no GST_PLUGIN_FEATURE_RANK=avdec_h264:0,avdec_h265:0,avdec_mjpeg:400
unset GST_PLUGIN_PATH GST_PLUGIN_SYSTEM_PATH DYLD_LIBRARY_PATH 2>/dev/null
rm -f "${work:?}/registry.bin"
step "libraries" libraries
step "windows" windows
step "clips" clips
compile ffmpeg -lavformat -lavcodec -lswscale -lswresample -lavutil || failed=1
compile sdl3 -lSDL3 || failed=1
compile sdl2 -lSDL2 || failed=1
compile tls -lgnutls || failed=1
compile gst -I"$native/include/gstreamer-1.0" -I"$native/include/glib-2.0" -I"$native/lib/glib-2.0/include" \
  -lgstapp-1.0 -lgstbase-1.0 -lgstreamer-1.0 -lgobject-2.0 -lglib-2.0 || failed=1
compile fonts -framework CoreText -framework CoreFoundation -framework CoreGraphics || failed=1
step "SDL3" "$work/sdl3"
step "SDL2" "$work/sdl2"
step "GnuTLS" "$work/tls"
step "GStreamer" "$work/gst" make "$work"
step "GStreamer decodes" play
step "FFmpeg" "$work/ffmpeg"
step "FFmpeg decodes" decode
step "fonts" "$work/fonts" "$PWD/build/third_party/fonts"
if [ $failed = 0 ]; then echo "third party: all passed"; else echo "third party: FAILED"; fi
exit $failed
