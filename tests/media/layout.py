#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""layout.py OUT.c HEADER.hpp...: a C program that compares the interfaces that the bridge's headers declare, their
methods' order and their IIDs, with those that the compiler's own headers have. The order is compared as it is compiled."""
import re, sys

# Names that the compiler's headers have otherwise.
OTHER = {'CLSID_CMSH264DecoderMFT': 'CLSID_MSH264DecoderMFT', 'CLSID_CMSAACDecMFT': 'CLSID_MSAACDecMFT', 'CLSID_CMP3DecMediaObject': 'CLSID_MP3DecMediaObject',
         'CLSID_CResamplerMediaObject': 'CLSID_AudioResamplerMediaObject'}
# Which they don't have at all.
ABSENT = {'IWMResamplerProps'}
parents, own, ids, order, named = {}, {}, {}, [], []
for path in sys.argv[2:]:
    named += re.findall(r'^NAMED\((\w+), "([0-9A-Fa-f-]{36})"\)', open(path).read(), re.M)
    for m in re.finditer(r'^MBI_INTERFACE\((\w+), (\w+), "([0-9A-Fa-f-]{36})"((?:, \w+)*)\)', open(path).read(), re.M):
        name, parent, iid, methods = m.groups()
        if name in own or name in ABSENT: continue
        parents[name], ids[name], own[name] = parent, iid, [x for x in methods.split(', ') if x]
        order.append(name)
own['IUnknown'], parents['IUnknown'] = ['QueryInterface', 'AddRef', 'Release'], 'void'
def table(name):
    if name == 'void': return []
    if name not in own: raise SystemExit('layout.py: nothing declares ' + name)
    return table(parents[name]) + own[name]
out = open(sys.argv[1], 'w')
out.write('''#define _WIN32_WINNT 0x0A00
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <initguid.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mftransform.h>
#include <mfreadwrite.h>
#include <mfmediaengine.h>
#include <mfplay.h>
#include <evr.h>
#include <dshow.h>
#include <d3d9.h>
#include <vmr9.h>
#include "qedit.h"
#define AT(type, method, n) _Static_assert(offsetof(type##Vtbl, method) == (n) * sizeof(void *), #type "::" #method);
#define END(type, n) _Static_assert(sizeof(type##Vtbl) == (n) * sizeof(void *), #type " has more methods");
''')
for name in order:
    all_ = table(name)
    start = len(all_) - len(own[name])
    for i, method in enumerate(own[name]): out.write('AT(%s, %s, %d)\n' % (name, method, start + i))
    out.write('END(%s, %d)\n' % (name, len(all_)))
out.write('static const struct { const char *name; const IID *is; IID want; } all[] = {\n')
for name in order:
    named.append(('IID_' + name, ids[name]))
for name, value in named:
    p = value.replace('-', '')
    b = ', '.join('0x' + p[i:i + 2] for i in range(16, 32, 2))
    out.write('  { "%s", &%s, { 0x%s, 0x%s, 0x%s, { %s } } },\n' % (name, OTHER.get(name, name), p[:8], p[8:12], p[12:16], b))
out.write('''};
int main(void) {
    int bad = 0;
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++) if (!IsEqualGUID(all[i].is, &all[i].want)) { printf("  %s has another value\\n", all[i].name); bad++; }
    printf("layout: %u GUIDs\\nlayout: done, %d failed\\n", (unsigned)(sizeof all / sizeof *all), bad);
    return bad;
}
''')
