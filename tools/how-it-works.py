#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""Draws README.md's picture of how Mast works: assets/how-it-works-light.svg and -dark.svg."""
import os
from html import escape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
THEMES = {
    'light': dict(ink='#14151a', soft='#565a66', line='#c9ccd6', frame='#f4f5f8', box='#ffffff', accent='#00008b', arrow='#00008b', on='#ffffff', on_soft='#d5d8f5'),
    'dark': dict(ink='#f1f2f6', soft='#a9adba', line='#444956', frame='#161922', box='#222632', accent='#3d4fd6', arrow='#93a0ff', on='#ffffff', on_soft='#dfe3ff'),
}
FONT = "-apple-system, 'SF Pro Text', 'Segoe UI', Helvetica, Arial, sans-serif"
W, H = 1000, 838


def draw(c):
    out = []

    def rect(x, y, w, h, fill, stroke=None, r=12):
        out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}"' + (f' stroke="{stroke}" stroke-width="1.5"' if stroke else '') + '/>')

    def text(x, y, words, size=16, fill=None, weight=400, anchor='start'):
        out.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill or c["ink"]}" text-anchor="{anchor}">{escape(words)}</text>')

    def arrow(points, both=False):
        out.append(f'<polyline points="{" ".join(f"{x},{y}" for x, y in points)}" fill="none" stroke="{c["arrow"]}" stroke-width="2.5" marker-end="url(#tip)"' + (' marker-start="url(#tip)"' if both else '') + '/>')

    def box(x, y, w, h, title, lines, fill=None):
        solid = fill is not None
        rect(x, y, w, h, fill or c['box'], None if solid else c['line'])
        text(x + 22, y + 34, title, 20, c['on'] if solid else c['ink'], 650)
        for i, line in enumerate(lines):
            text(x + 22, y + 60 + 23 * i, line, 16, c['on_soft'] if solid else c['soft'])

    # The program.
    rect(270, 12, 460, 76, c['ink'])
    text(500, 44, 'Your Windows program', 20, c['frame'], 650, 'middle')
    text(500, 69, 'the .exe as it is, 64-bit or 32-bit', 16, c['frame'], 400, 'middle')

    # Mast.
    rect(20, 116, 960, 560, c['frame'], c['line'], 18)
    text(44, 146, 'mast.framework', 17, c['arrow'], 650)
    arrow([(500, 88), (500, 162)])
    box(44, 166, 912, 92, 'Loader', ['Puts the program and its DLLs into memory, in a container with its own C: drive and registry'])
    arrow([(244, 258), (244, 298)])
    box(44, 302, 400, 140, 'Translator', ['Turns the program\u2019s x86 code into arm64', 'code, ahead of time and while it runs,', 'and keeps the result for the next start'], c['accent'])
    box(556, 302, 400, 140, 'Windows API', ['Mast\u2019s own arm64 code behind more than', '8,000 Windows functions: files, registry,', 'threads, and windows as real Mac windows'], c['accent'])
    arrow([(454, 372), (546, 372)], True)
    text(500, 358, 'calls', 16, c['soft'], 400, 'middle')
    text(500, 398, 'answers', 16, c['soft'], 400, 'middle')
    arrow([(756, 442), (756, 482)])
    rect(44, 486, 912, 170, c['box'], c['line'])
    text(66, 519, 'Bridges', 20, None, 650)
    text(150, 519, 'connect what games use to what the Mac has', 16, c['soft'])
    columns = [
        ('Graphics', ['Direct3D 8 to 12,', 'OpenGL, Vulkan, OpenCL'], 'Metal'),
        ('Sound', ['XAudio2, DirectSound,', 'WASAPI, MIDI'], 'Core Audio'),
        ('Controllers', ['XInput, DirectInput,', 'raw HID devices'], 'Game Controller'),
        ('Text and network', ['DirectWrite, Direct2D,', 'WinHTTP, WinINet'], 'Core Text, Network'),
    ]
    for i, (title, lines, mac) in enumerate(columns):
        x = 66 + 222 * i
        rect(x, 538, 204, 100, c['frame'], None, 10)
        text(x + 14, 565, title, 17, None, 650)
        for k, line in enumerate(lines):
            text(x + 14, 590 + 21 * k, line, 15, c['soft'])
        arrow([(x + 102, 638), (x + 102, 734)])
        text(x + 102, 764, mac, 17, c['frame'], 650, 'middle')
    # The Mac, under the names that stand on it.
    names = [o for o in out if any(f'>{escape(m)}</text>' in o and 'y="764"' in o for _, _, m in columns)]
    for o in names:
        out.remove(o)
    rect(20, 738, 960, 84, c['ink'])
    out.extend(names)
    text(500, 800, 'macOS on Apple silicon', 16, c['frame'], 400, 'middle')

    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="{FONT}" role="img">\n'
            '<title>How Mast works</title>\n'
            f'<defs><marker id="tip" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{c["arrow"]}"/></marker></defs>\n'
            + '\n'.join(out) + '\n</svg>\n')


for name, colors in THEMES.items():
    with open(os.path.join(ROOT, f'assets/how-it-works-{name}.svg'), 'w') as f:
        f.write(draw(colors))
