# Native libraries and fonts: licences

What `third_party/fetch.sh` fetches and `third_party/build.sh` builds. Addresses and checksums are in `third_party/sources.txt`,
the full licence texts in `third_party/licenses/<name>/`. The sources in `src/<name>/` are as their authors released them. Where
the table says "modified: yes", the changes are the patches in `third_party/patches/<name>/`, which the build applies to a copy.

"Shared" means a dylib of its own in Mast.framework, which anyone can replace with their own build of the same version. "Inside
X" means that it is linked into X and isn't there as a file.

Whoever passes Mast.framework on must pass on these texts with it, and offer the sources of the LGPL parts in the versions
named here, together with `build.sh` and the patches.

## Libraries

| Component | Version | Copyright | Licence (SPDX) | Address | Modified | Linked |
|---|---|---|---|---|---|---|
| libusb | 1.0.30 | © 2001 Johannes Erdfelt; © 2007-2008 Daniel Drake; © 2008-2023 Nathan Hjelm; © 2019-2023 Google LLC; others in AUTHORS | LGPL-2.1-or-later | https://libusb.info | no | shared; SDL 3 opens it when it needs it |
| SDL 3 | 3.4.22 | © 1997-2026 Sam Lantinga; © 2020-2025 Valve Corporation; others in NOTICES-other-files.txt | Zlib | https://libsdl.org | no | shared; also as SDL3.dll |
| hidapi (in SDL 3) | copy in SDL 3.4.22 | © 2009-2022 Alan Ott, Signal 11 Software; libusb/hidapi team | BSD-3-Clause, chosen from GPL-3.0-only OR BSD-3-Clause OR HIDAPI | https://github.com/libusb/hidapi | by SDL's authors | inside SDL 3 |
| yuv2rgb (in SDL 3) | copy in SDL 3.4.22 | © 2016 Adrien Descamps | BSD-3-Clause | https://github.com/descampsa/yuv2rgb | by SDL's authors | inside SDL 3 |
| sdl2-compat (SDL 2) | 2.32.76 | © 2026 Sam Lantinga | Zlib | https://github.com/libsdl-org/sdl2-compat | yes, the Mac's: the file name under which it opens SDL 3 | shared; also as SDL2.dll |
| dav1d | 1.5.5 | © 2018-2025 VideoLAN and dav1d authors | BSD-2-Clause | https://code.videolan.org/videolan/dav1d | no | inside libavcodec |
| FFmpeg: libavcodec, libavformat, libavutil, libavfilter, libswscale, libswresample | 9.1 | © 2000-2026 the FFmpeg developers; © 2001 Fabrice Bellard | LGPL-2.1-or-later | https://ffmpeg.org | no | shared |
| IJG's DCT (in FFmpeg) | copy in FFmpeg 9.1 | © 1991-1998 Thomas G. Lane | IJG | https://ijg.org | by FFmpeg's authors | inside libavcodec |
| GMP | 6.3.0 | © 1991-2023 Free Software Foundation, Inc. | LGPL-3.0-or-later, chosen from LGPL-3.0-or-later OR GPL-2.0-or-later | https://gmplib.org | no | shared |
| Nettle, Hogweed | 4.0 | © 2001-2026 Niels Möller; others in AUTHORS | LGPL-3.0-or-later, chosen from LGPL-3.0-or-later OR GPL-2.0-or-later | https://www.lysator.liu.se/~nisse/nettle/ | no | shared |
| libtasn1 | 4.21.0 | © 2000-2026 Free Software Foundation, Inc. | LGPL-2.1-or-later | https://www.gnu.org/software/libtasn1/ | no | shared |
| GnuTLS (the library alone) | 3.8.14 | © 2000-2026 Free Software Foundation, Inc.; © 2015-2026 Red Hat, Inc. | LGPL-2.1-or-later | https://gnutls.org | no | shared |
| libunistring (in GnuTLS) | copy in GnuTLS 3.8.14 | © 2001-2026 Free Software Foundation, Inc. | LGPL-3.0-or-later, chosen from LGPL-3.0-or-later OR GPL-2.0-or-later | https://www.gnu.org/software/libunistring/ | by GnuTLS's authors | inside libgnutls |
| CRYPTOGAMS (in GnuTLS) | copy in GnuTLS 3.8.14 | © 2011-2016 Andy Polyakov | BSD-3-Clause, chosen from BSD-3-Clause OR GPL-2.0-or-later | https://github.com/dot-asm/cryptogams | by GnuTLS's authors | inside libgnutls |
| libffi | 3.8.3 | © 1996-2026 Anthony Green, Red Hat, Inc and others | MIT | https://sourceware.org/libffi/ | no | shared |
| PCRE2 | 10.50 | © 1997-2007 University of Cambridge; © 2007-2024 Philip Hazel; © 2009-2024 Zoltan Herczeg | BSD-3-Clause WITH PCRE2-exception | https://pcre.org | no | shared |
| proxy-libintl | 0.5 | © 2008 Tor Lillqvist | LGPL-2.0-or-later | https://github.com/frida/proxy-libintl | no | shared |
| GLib: glib, gobject, gmodule, gio | 2.90.3 | © 1995-1997 Peter Mattis, Spencer Kimball and Josh MacDonald; Red Hat, Inc.; the GLib team | LGPL-2.1-or-later; a few files MIT, or AFL-2.0 OR LGPL-2.1-or-later | https://gitlab.gnome.org/GNOME/glib | no | shared |
| libogg | 1.3.6 | © 2002 Xiph.org Foundation | BSD-3-Clause | https://xiph.org/ogg/ | no | inside plugins of GStreamer |
| libvorbis | 1.3.7 | © 2002-2020 Xiph.org Foundation | BSD-3-Clause | https://xiph.org/vorbis/ | no | inside plugins of GStreamer |
| libtheora | 1.2.0 | © 2002-2009 Xiph.org Foundation | BSD-3-Clause, and a grant of On2's patents | https://theora.org | no | inside a plugin of GStreamer |
| Opus | 1.6.1 | © 2001-2023 Xiph.Org, Skype Limited, Octasic, Jean-Marc Valin and others | BSD-3-Clause, and grants of patents | https://opus-codec.org | no | inside a plugin of GStreamer |
| GStreamer | 1.28.10 | © 1999-2000 Erik Walthinsen; © 2000-2005 Wim Taymans; the GStreamer developers | LGPL-2.1-or-later | https://gstreamer.freedesktop.org | no | shared |
| gst-plugins-base | 1.28.10 | David A. Schleef; Wim Taymans; Tim-Philipp Müller; Sebastian Dröge; Matthew Waters; Collabora Ltd.; others | LGPL-2.1-or-later | https://gstreamer.freedesktop.org | no | shared |
| gst-plugins-good | 1.28.10 | Erik Walthinsen; Wim Taymans; David A. Schleef; Nokia Corporation; STEricsson; others | LGPL-2.1-or-later | https://gstreamer.freedesktop.org | no | shared |
| gst-plugins-bad | 1.28.10 | Ole André Vadla Ravnås; Alessandro Decina; Collabora Ltd.; Nokia Corporation; Hewlett-Packard Development Company, L.P.; others. In libgstcodecparsers: © 2010 The WebM project authors | LGPL-2.1-or-later; the WebM project's files BSD-3-Clause | https://gstreamer.freedesktop.org | no | shared |
| gst-libav | 1.28.10 | © 1999 Erik Walthinsen; Ronald Bultje; Edward Hervey; Collabora Ltd.; others | LGPL-2.1-or-later | https://gstreamer.freedesktop.org | no | shared |
| mingw-w64 runtime, compiler-rt | llvm-mingw 20261020 | © 2009-2013 the mingw-w64 project; the LLVM project's contributors | ZPL-2.1 and what its text lists; Apache-2.0 WITH LLVM-exception | https://github.com/mstorsjo/llvm-mingw | no | inside SDL3.dll and SDL2.dll |

## Fonts

Files that are bundled as they are; none is modified.

| Font | Version | Copyright | Licence (SPDX) | Address | Stands in for |
|---|---|---|---|---|---|
| Liberation Sans, Serif, Mono | 2.1.5 | © 2010 Google Corporation, with Reserved Font Arimo, Tinos and Cousine; © 2012 Red Hat, Inc., with Reserved Font Name Liberation | OFL-1.1 | https://github.com/liberationfonts/liberation-fonts | Arial, Times New Roman, Courier New |
| Carlito | 1.104 | © 2013 The Carlito Project Authors, with Reserved Font Name "Carlito" | OFL-1.1 | https://github.com/googlefonts/carlito | Calibri |
| Caladea | 1.002, of 2013-02-14 | © 2012 Huerta Tipografia | Apache-2.0 | https://fonts.google.com/specimen/Caladea | Cambria |
| Selawik | 1.01 | © 2015 Microsoft Corporation, with Reserved Font Name Selawik | OFL-1.1 | https://github.com/microsoft/Selawik | Segoe UI |
| Noto Sans Symbols 2 | 2.008 | © 2022 The Noto Project Authors | OFL-1.1 | https://github.com/notofonts/symbols | Segoe UI Symbol |
| Inconsolata SemiExpanded | 3.000 | © 2006 The Inconsolata Project Authors | OFL-1.1 | https://github.com/googlefonts/Inconsolata | Consolas |
| DejaVu Sans | 2.37 | © 2003 Bitstream, Inc.; © 2006 Tavmjong Bah; DejaVu's changes in the public domain | Bitstream-Vera AND LicenseRef-Arev AND LicenseRef-Public-Domain | https://dejavu-fonts.github.io | Verdana, Tahoma, with other widths |

OFL-1.1 doesn't allow selling a font by itself, nor a changed font under its Reserved Font Name: rename a font before changing it.

## Notes

- **No GPL code is in what is bundled.** FFmpeg is configured without `--enable-gpl`, `--enable-version3` and
  `--enable-nonfree`. Its `libavutil/aarch64/crc.S` has a notice of the GPL that `LICENSE.md` doesn't mention, so the build
  leaves its code out (`--disable-arm-crc --disable-eor3`). The programs of GnuTLS and libtasn1, which are under the GPL,
  aren't bundled. libgstreamer has a parser that
  Bison wrote; Bison's exception to the GPL lets it be under the program's own licence.
- **LGPL-3.0-or-later** (GMP, Nettle, libunistring) goes together with AGPL-3.0-only, but not with GPL-2.0-only programs.
- **Patents** are separate from these licences. H.264, HEVC and AAC are decoded by macOS: VideoToolbox and AudioToolbox. FFmpeg
  can use VideoToolbox for the first two only with its own decoders compiled in, so libavcodec contains them. MPEG-4 part 2 is
  decoded by FFmpeg itself. The build has no VC-1, WMV, WMA, MSS, XMA or ASF.
- This software is based in part on the work of the Independent JPEG Group.
- This software uses libraries from the FFmpeg project under the LGPLv2.1.
