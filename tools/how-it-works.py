#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""Draws README.md's picture of how Mast works: assets/how-it-works-light.svg and -dark.svg. What it says is from
docs/m1.md to docs/m5.md, cpu/src/translate.rt, host/dispatch.s and include/mbi.h: change it when they do."""
import os
from html import escape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
THEMES = {
    'light': dict(ink='#16181d', soft='#5b606c', line='#a9aeba', path='#1a1fb8'),
    'dark': dict(ink='#e8eaf0', soft='#9ba1af', line='#4d5361', path='#8f9bff'),
}
SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, Menlo, Consolas, 'DejaVu Sans Mono', monospace"
W, LEFT, RIGHT, SPINE = 1000, 76, 984, 30

REGISTERS = [('rax', 'x8'), ('rcx', 'x0'), ('rdx', 'x1'), ('rbx', 'x19'), ('rsp', 'x27'), ('rbp', 'x20'), ('rsi', 'x21'),
             ('rdi', 'x22'), ('r8', 'x2'), ('r9', 'x3'), ('xmm0\u201315', 'v0\u201315'), ('flags', 'NZCV')]
BRIDGES = [
    ('Direct3D 9 to 12', 'Mullion', 'shader bytecode compiled to AIR', 'Metal'),
    ('Direct3D 8', 'DXVK', 'turned into Vulkan, then as below', 'Metal'),
    ('Vulkan', 'MetalVulkan', 'SPIR-V to Metal\u2019s shading language', 'Metal'),
    ('OpenGL', 'WineMetalGL', 'GLSL to SPIR-V to Metal\u2019s language', 'Metal'),
    ('OpenCL', 'MetalCL', 'OpenCL C to LLVM IR to AIR', 'Metal'),
    ('XAudio2, DirectSound, WASAPI', 'audio', 'one engine plays all, every 10 ms', 'Core Audio'),
    ('XInput, DirectInput, HID', 'input', 'buttons, sticks, triggers, rumble', 'Game Controller, IOKit'),
    ('DirectWrite, Direct2D', 'drawing', 'fonts, text layout, shapes, images', 'Core Text, Core Graphics'),
    ('WinHTTP, WinINet', 'net', 'HTTP/1.1, HTTP/2, TLS', 'Network, Security'),
]


def draw(c):
    out, y = [], 0

    def text(x, y, words, size=14, fill=None, weight=400, anchor='start', mono=False):
        out.append(f'<text x="{x:g}" y="{y:g}" font-size="{size}" fill="{fill or c["ink"]}"' + (f' font-weight="{weight}"' if weight != 400 else '')
                   + (f' text-anchor="{anchor}"' if anchor != 'start' else '') + (f' font-family="{MONO}"' if mono else '') + f'>{escape(words)}</text>')

    def line(points, stroke=None, dash=False, tip=False, width=1):
        out.append(f'<polyline points="{" ".join(f"{a:g},{b:g}" for a, b in points)}" fill="none" stroke="{stroke or c["line"]}" stroke-width="{width}"'
                   + (' stroke-dasharray="4 4"' if dash else '') + (' marker-end="url(#tip)"' if tip else '') + '/>')

    def frame(x, y, w, h, stroke=None):
        out.append(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" fill="none" stroke="{stroke or c["line"]}"/>')

    def part(number, y, title, words):
        out.append(f'<circle cx="{SPINE}" cy="{y}" r="14" fill="none" stroke="{c["path"]}" stroke-width="1.5"/>')
        text(SPINE, y + 5, str(number), 14, c['path'], 600, 'middle')
        text(LEFT, y + 6, title, 18, None, 600)
        text(LEFT + 100, y + 6, words, 14, c['soft'])

    def cells(y, h, items, chain=True, mono=()):
        gap = 24 if chain else 12
        w = (RIGHT - LEFT - gap * (len(items) - 1)) / len(items)
        for i, (title, lines) in enumerate(items):
            x = LEFT + i * (w + gap)
            frame(x, y, w, h)
            text(x + 11, y + 22, title, 14, None, 600)
            for k, words in enumerate(lines):
                text(x + 11, y + 43 + 19 * k, words, 13, c['soft'], mono=i in mono)
            if chain and i:
                line([(x - gap + 3, y + h / 2), (x - 3, y + h / 2)], c['path'], tip=True, width=1.5)
        return w, gap

    stops = []
    # The program.
    frame(LEFT, 8, RIGHT - LEFT, 40, c['ink'])
    text(LEFT + 11, 33, 'game.exe', 14, None, 600, mono=True)
    text(LEFT + 100, 33, 'x86-64 or 32-bit x86 machine code and its DLLs, not changed on disk', 14, c['soft'])

    y = 92
    stops.append(y)
    part(1, y, 'Load', 'mast-host, one Mac process for each Windows process')
    cells(y + 26, 74, [
        ('Map', ['sections of the .exe', 'and its DLLs']),
        ('Relocate', ['fix addresses when', 'the base is taken']),
        ('Bind', ['imports to its DLLs', 'or to Mast\u2019s stubs']),
        ('Attach', ['TLS callbacks,', 'then DllMain']),
        ('Start', ['a thread of its own', 'at the entry point'])])

    y = 244
    stops.append(y)
    part(2, y, 'Translate', 'x86 to arm64, one block of code at a time')
    w, gap = cells(y + 26, 74, [
        ('Look up', ['is the block at RIP', 'in the code cache?']),
        ('Decode', ['if not, read x86 to', 'the end of the block']),
        ('Emit', ['an arm64 template', 'for each instruction']),
        ('Chain', ['jumps lead straight', 'to the next block']),
        ('Run', ['as native code, with', 'up to 256 MB kept'])])
    # The registers, x86's above arm64's.
    top, each = y + 118, (RIGHT - LEFT - 76) / 12
    frame(LEFT, top, RIGHT - LEFT, 54)
    line([(LEFT, top + 27), (RIGHT, top + 27)])
    text(LEFT + 11, top + 19, 'x86', 13, None, 600)
    text(LEFT + 11, top + 46, 'arm64', 13, None, 600)
    for i, (a, b) in enumerate(REGISTERS):
        x = LEFT + 76 + each * i
        line([(x, top), (x, top + 54)])
        text(x + each / 2, top + 18, a, 12, c['soft'], 400, 'middle', True)
        text(x + each / 2, top + 45, b, 12, c['path'], 400, 'middle', True)
    for i, (title, words) in enumerate([
            ('Memory', 'Each access checks its 4 KB page first, so a fault is raised before the instruction has any effect.'),
            ('No template', 'The interpreter runs that one instruction, then translated code continues.'),
            ('Next start', 'Blocks are translated ahead in the background, saved with a signature and loaded, up to 1 GB.')]):
        text(LEFT, top + 82 + 23 * i, title, 13, None, 600)
        text(LEFT + 100, top + 82 + 23 * i, words, 13, c['soft'])

    y = 540
    stops.append(y)
    part(3, y, 'Call', 'the way from translated code into Mast, here for CreateFileW')
    w, gap = cells(y + 26, 74, [
        ('Program', ['call CreateFileW']),
        ('Stub DLL', ['mov eax, number', 'syscall']),
        ('Crossing', ['save the registers,', 'take the lock']),
        ('Thunk', ['rcx, rdx, r8, r9 and', 'stack to arguments']),
        ('Function', ['Mast\u2019s own arm64', 'code, from Rattle'])], mono=(0, 1))
    low = y + 100
    line([(RIGHT - w / 2, low), (RIGHT - w / 2, low + 20), (LEFT + w / 2, low + 20), (LEFT + w / 2, low + 3)], c['path'], True, True, 1.5)
    text((LEFT + RIGHT) / 2, low + 39, 'The result goes into rax, and the same translated code continues.', 13, c['soft'], 400, 'middle')

    y = 720
    stops.append(y)
    part(4, y, 'Answer', 'more than 8,000 Windows functions, on what macOS has')
    cells(y + 26, 74, [
        ('Files', ['C: is a container', 'over a system layer']),
        ('Registry', ['the system\u2019s hive and', 'a log of changes']),
        ('Threads', ['a pthread each, with', 'x86 memory order']),
        ('Windows', ['an NSWindow, drawn', 'inside by Mast']),
        ('Processes', ['another mast-host,', 'handles by a pipe'])], False)

    y = 872
    stops.append(y)
    part(5, y, 'Bridge', 'native libraries behind mbi.h, which converts calls, COM objects and callbacks')
    top, row = y + 26, 29
    columns = (LEFT + 11, LEFT + 246, LEFT + 366, LEFT + 672)
    frame(LEFT, top, RIGHT - LEFT, row * (len(BRIDGES) + 1))
    for x, words in zip(columns, ('The program uses', 'Bridge', 'What happens', 'On the Mac')):
        text(x, top + 20, words, 13, None, 600)
    for i, (uses, bridge, how, mac) in enumerate(BRIDGES):
        at = top + row * (i + 1)
        line([(LEFT, at), (RIGHT, at)])
        text(columns[0], at + 19, uses, 13)
        text(columns[1], at + 19, bridge, 13, c['path'])
        text(columns[2], at + 19, how, 13, c['soft'])
        line([(columns[3] - 40, at + row / 2), (columns[3] - 14, at + row / 2)], c['path'], tip=True, width=1.5)
        text(columns[3], at + 19, mac, 13)

    foot = top + row * (len(BRIDGES) + 1) + 32
    frame(LEFT, foot, RIGHT - LEFT, 40, c['ink'])
    text(LEFT + 11, foot + 25, 'macOS', 14, None, 600)
    text(LEFT + 100, foot + 25, 'Apple silicon, without Rosetta and without Wine', 14, c['soft'])

    # The way through, from the program to the Mac.
    line([(LEFT, 28), (SPINE, 28), (SPINE, stops[0] - 14)], c['path'], width=1.5)
    for a, b in zip(stops, stops[1:]):
        line([(SPINE, a + 14), (SPINE, b - 14)], c['path'], width=1.5)
    line([(SPINE, stops[-1] + 14), (SPINE, foot + 20), (LEFT - 3, foot + 20)], c['path'], tip=True, width=1.5)

    height = foot + 48
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {height:g}" width="{W}" height="{height:g}" font-family="{SANS}" role="img">\n'
            '<title>How Mast works</title>\n'
            f'<defs><marker id="tip" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto"><path d="M1,1 L8,5 L1,9" fill="none" stroke="{c["path"]}" stroke-width="1.6"/></marker></defs>\n'
            + '\n'.join(out) + '\n</svg>\n')


for name, colors in THEMES.items():
    with open(os.path.join(ROOT, f'assets/how-it-works-{name}.svg'), 'w') as f:
        f.write(draw(colors))
