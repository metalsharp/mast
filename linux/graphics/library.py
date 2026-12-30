#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""library.py FOLDER: writes the x86-64 libraries that Linux programs load for OpenGL, Vulkan and Direct3D.

Each function in them asks the kernel for a call that Linux doesn't have, whose number says which function it is, and mast-linux has
libmast-graphics.dylib answer it. There is nothing else in them, so no compiler for Linux is needed: this writes the ELF files itself, by the
System V ABI and its supplement for x86-64."""
import json
import os
import struct
import sys

GLX = """glXChooseFBConfig glXChooseVisual glXCopyContext glXCreateContext glXCreateContextAttribsARB glXCreateGLXPixmap glXCreateNewContext
glXCreatePbuffer glXCreatePixmap glXCreateWindow glXDestroyContext glXDestroyGLXPixmap glXDestroyPbuffer glXDestroyPixmap glXDestroyWindow
glXGetClientString glXGetConfig glXGetCurrentContext glXGetCurrentDisplay glXGetCurrentDrawable glXGetCurrentReadDrawable glXGetFBConfigAttrib
glXGetFBConfigs glXGetProcAddress glXGetProcAddressARB glXGetSelectedEvent glXGetSwapIntervalMESA glXGetVisualFromFBConfig glXIsDirect
glXMakeContextCurrent glXMakeCurrent glXQueryContext glXQueryDrawable glXQueryExtension glXQueryExtensionsString glXQueryServerString
glXQueryVersion glXSelectEvent glXSwapBuffers glXSwapIntervalEXT glXSwapIntervalMESA glXSwapIntervalSGI glXUseXFont glXWaitGL glXWaitX""".split()
EGL = """eglBindAPI eglBindTexImage eglChooseConfig eglClientWaitSync eglClientWaitSyncKHR eglCopyBuffers eglCreateContext eglCreateImage eglCreateImageKHR
eglCreatePbufferFromClientBuffer eglCreatePbufferSurface eglCreatePixmapSurface eglCreatePlatformPixmapSurface eglCreatePlatformPixmapSurfaceEXT
eglCreatePlatformWindowSurface eglCreatePlatformWindowSurfaceEXT eglCreateSync eglCreateSyncKHR eglCreateWindowSurface eglDestroyContext eglDestroyImage
eglDestroyImageKHR eglDestroySurface eglDestroySync eglDestroySyncKHR eglGetConfigAttrib eglGetConfigs eglGetCurrentContext eglGetCurrentDisplay
eglGetCurrentSurface eglGetDisplay eglGetError eglGetPlatformDisplay eglGetPlatformDisplayEXT eglGetProcAddress eglGetSyncAttrib eglGetSyncAttribKHR
eglInitialize eglMakeCurrent eglQueryAPI eglQueryContext eglQueryString eglQuerySurface eglReleaseTexImage eglReleaseThread eglSurfaceAttrib
eglSwapBuffers eglSwapInterval eglTerminate eglWaitClient eglWaitGL eglWaitNative eglWaitSync eglWaitSyncKHR""".split()
VULKAN = ["vk_icdGetInstanceProcAddr", "vk_icdGetPhysicalDeviceProcAddr", "vk_icdNegotiateLoaderICDInterfaceVersion"]
# Not to be found by name, since the loader has these itself.
VULKAN_ONLY_ASKED = """vkCreateInstance vkCreateXcbSurfaceKHR vkCreateXlibSurfaceKHR vkEnumerateDeviceExtensionProperties
vkEnumerateInstanceExtensionProperties vkGetDeviceProcAddr vkGetInstanceProcAddr vkGetPhysicalDeviceXcbPresentationSupportKHR
vkGetPhysicalDeviceXlibPresentationSupportKHR""".split()
IMPORTS = ["malloc", "free", "XSync", "XGetVisualInfo", "dlopen", "dlsym"]     # the order that graphics.h has
DYNAMIC, FIRST_DYNAMIC, FIRST = 8192, 0x4D080000, (0x4D010000, 0x4D020000, 0x4D030000)
# What DXVK's and VKD3D-Proton's libraries for Linux export, by the names of Windows' own.
D3D = """CreateDXGIFactory CreateDXGIFactory1 CreateDXGIFactory2 DXGIDeclareAdapterRemovalSupport DXGIGetDebugInterface1
D3D10CoreCreateDevice D3D10CreateBlob D3D10CreateDevice D3D10CreateDevice1 D3D10CreateDeviceAndSwapChain D3D10CreateDeviceAndSwapChain1
D3D11CoreCreateDevice D3D11CreateDevice D3D11CreateDeviceAndSwapChain D3D11On12CreateDevice
D3D12CreateDevice D3D12CreateRootSignatureDeserializer D3D12CreateVersionedRootSignatureDeserializer D3D12EnableExperimentalFeatures
D3D12GetDebugInterface D3D12GetInterface D3D12SerializeRootSignature D3D12SerializeVersionedRootSignature
D3DPERF_BeginEvent D3DPERF_EndEvent D3DPERF_GetStatus D3DPERF_QueryRepeatFrame D3DPERF_SetMarker D3DPERF_SetOptions D3DPERF_SetRegion
Direct3DCreate9 Direct3DCreate9Ex""".split()
D3D_NAMES = [f"libdxvk_{n}.so{v}" for n in ("d3d9", "d3d10core", "d3d11", "dxgi") for v in ("", ".0")]
D3D_NAMES += [f"libvkd3d-proton-{n}.so{v}" for n in ("d3d12", "d3d12core") for v in ("", ".0")]


def align(n, to):
    return (n + to - 1) & -to


def ask(number, before=b"\x49\x89\xCA"):                    # mov r10, rcx; mov eax, number; syscall; ret
    return (before + b"\xB8" + struct.pack("<I", number) + b"\x0F\x05\xC3").ljust(16, b"\xCC")


def library(which, soname, needed, exported, hidden=()):
    names = sorted(exported + list(hidden), key=str.encode)
    assert len(names) == len(set(names)) and len(names) <= 4096
    # Text: a stub for each name, those for functions that are found later, the return from callbacks, and what runs when it is loaded.
    text = b"".join(ask(FIRST[which] + i) for i in range(len(names))) + b"".join(ask(FIRST_DYNAMIC + i) for i in range(DYNAMIC))
    back = len(text)
    text += ask(0x4D000001, b"\x48\x89\xC7")                # mov rdi, rax
    start = len(text)
    text_at = 0x1000
    data_at = text_at + align(start + 32, 0x1000)           # read only: names and the description
    base = []
    strings = bytearray()
    for n in names:
        base.append(4 * len(names) + len(strings))
        strings += n.encode() + b"\0"
    table = b"".join(struct.pack("<I", b) for b in base) + strings
    dynstr, offsets = bytearray(b"\0"), {}

    def string(s):
        if s not in offsets:
            offsets[s] = len(dynstr)
            dynstr.extend(s.encode() + b"\0")
        return offsets[s]
    symbols = [bytes(24)] + [struct.pack("<IBBHQQ", string(n), 0x20, 0, 0, 0, 0) for n in IMPORTS]
    symbols += [struct.pack("<IBBHQQ", string(n), 0x12, 0, 1, text_at + 16 * i, 16) for i, n in enumerate(names) if n not in hidden]
    needs = [string(n) for n in needed]
    own_name = string(soname) if soname else None
    # The old hash table, which every loader reads.
    buckets = [0] * max(1, len(symbols) // 2)
    chains = [0] * len(symbols)
    known = [None] + IMPORTS + [n for n in names if n not in hidden]
    for i in range(1, len(symbols)):
        h = 0
        for c in known[i].encode():
            h = (h << 4) + c
            g = h & 0xF0000000
            h = (h ^ (g >> 24)) & ~g & 0xFFFFFFFF
        chains[i], buckets[h % len(buckets)] = buckets[h % len(buckets)], i
    hashes = struct.pack("<II", len(buckets), len(chains)) + struct.pack(f"<{len(buckets)}I", *buckets) + struct.pack(f"<{len(chains)}I", *chains)
    parts, at = {}, 0x200                                   # these are in the file's first segment, with the headers
    # They may need more than a page, so the text follows after them.
    for key, value in (("hash", hashes), ("symbols", b"".join(symbols)), ("strings", bytes(dynstr)), ("rela", bytes(24 * len(IMPORTS)))):
        at = align(at, 16)
        parts[key] = (at, value)
        at += len(value)
    shift = align(at, 0x1000) - text_at                     # the text begins there
    text_at += shift
    data_at += shift
    symbols = [s if i <= len(IMPORTS) else s[:8] + struct.pack("<Q", struct.unpack("<Q", s[8:16])[0] + shift) + s[16:] for i, s in enumerate(symbols)]
    parts["symbols"] = (parts["symbols"][0], b"".join(symbols))
    write_at = align(data_at + 64 + len(table), 0x1000)     # may be written: what the loader fills in, and the dynamic section
    imports_at = write_at
    dynamic_at = write_at + 8 * len(IMPORTS)
    parts["rela"] = (parts["rela"][0], b"".join(struct.pack("<QQq", imports_at + 8 * i, (i + 1) << 32 | 6, 0) for i in range(len(IMPORTS))))
    here = data_at
    description = struct.pack("<IIIiiiii", 0x3154534D, which, len(names), text_at - here, 64, imports_at - here, text_at + 16 * len(names) - here, text_at + back - here)
    # lea rdi, [rip + description]; mov eax, CALL_BEGIN; syscall; ret
    text += b"\x48\x8D\x3D" + struct.pack("<i", here - (text_at + start + 7)) + b"\xB8" + struct.pack("<I", 0x4D000000) + b"\x0F\x05\xC3"
    dynamic = [(1, n) for n in needs] + ([(14, own_name)] if own_name else [])
    dynamic += [(4, parts["hash"][0]), (5, parts["strings"][0]), (6, parts["symbols"][0]), (10, len(dynstr)), (11, 24), (7, parts["rela"][0]),
                (8, 24 * len(IMPORTS)), (9, 24), (12, text_at + start), (0x6FFFFFFB, 8), (0, 0)]    # 8: it is never taken out again
    dynamic = b"".join(struct.pack("<QQ", *d) for d in dynamic)
    end = dynamic_at + len(dynamic)
    out = bytearray(end)
    segments = [(1, 4, 0, at), (1, 5, text_at, len(text)), (1, 4, data_at, 64 + len(table)), (1, 6, write_at, end - write_at), (2, 6, dynamic_at, len(dynamic)), (0x6474E551, 6, 0, 0)]
    out[0:64] = b"\x7FELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 3, 62, 1, 0, 64, 0, 0, 64, 56, len(segments), 64, 0, 0)
    for i, (kind, rights, where, size) in enumerate(segments):
        out[64 + 56 * i:120 + 56 * i] = struct.pack("<IIQQQQQQ", kind, rights, where, where, where, size, size, 0x1000 if kind == 1 else 8)
    for where, value in list(parts.values()) + [(text_at, text), (data_at, description.ljust(64, b"\0") + table), (dynamic_at, dynamic)]:
        out[where:where + len(value)] = value
    return bytes(out)


def main():
    folder = sys.argv[1]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "commands.txt")) as f:
        gl = ["gl" + n for line in f if not line.startswith("#") for n in line.split()]
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "libmast-gl.so"), "wb") as f:
        f.write(library(0, None, ["libX11.so.6", "libc.so.6"], gl + GLX + EGL))
    with open(os.path.join(folder, "libmast-vulkan.so"), "wb") as f:
        f.write(library(1, None, [], VULKAN, VULKAN_ONLY_ASKED))
    # Direct3D is in a folder of its own, since a program may be told to keep the libraries that it brings.
    os.makedirs(os.path.join(folder, "d3d"), exist_ok=True)
    with open(os.path.join(folder, "d3d", "libmast-d3d.so"), "wb") as f:
        f.write(library(2, None, ["libc.so.6"], D3D))
    # By these names programs ask for them.
    for name in D3D_NAMES:
        path = os.path.join(folder, "d3d", name)
        if os.path.lexists(path):
            os.remove(path)
        os.symlink("libmast-d3d.so", path)
    for name in ("libGL.so.1", "libGL.so", "libGLX.so.0", "libOpenGL.so.0", "libEGL.so.1", "libGLESv2.so.2", "libGLESv1_CM.so.1"):
        path = os.path.join(folder, name)
        if os.path.lexists(path):
            os.remove(path)
        os.symlink("libmast-gl.so", path)
    with open(os.path.join(folder, "mast_icd.x86_64.json"), "w") as f:
        json.dump({"file_format_version": "1.0.1", "ICD": {"library_path": "/run/mast/lib/libmast-vulkan.so", "library_arch": "64", "api_version": "1.4.0"}}, f, indent=4)
        f.write("\n")


main()
