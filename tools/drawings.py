#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""drawings.py: draws the pictures of docs/ into assets/docs, each for GitHub's light and dark pages.

A picture says what its page says, so it changes with the page: `grep -rl NAME docs` finds the page. What is built, partly there or
not there in `spec_state` is from docs/specification.md. README.md's own picture is tools/how-it-works.py's."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drawing_kit import THEMES, WIDTH, Page

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PICTURES = []


def picture(title, spine=False):
    def take(f):
        PICTURES.append((f.__name__.replace('_', '-'), title, spine, f))
        return f
    return take


# docs/specification.md

@picture('Where each part of Mast stands')
def spec_state(p):
    p.legend([(2, 'built'), (1, 'partly there'), (0, 'not there yet')])
    p.gap(6)
    for title, words, items in [
            ('Loader', 'puts a Windows program into memory', [
                ('Programs', 2, '64-bit and 32-bit x86'), ('ARM64 programs', 1, 'run as they are'),
                ('Containers', 2, 'no prefix, no setup step'), ('Processes', 2, 'one Mac process each')]),
            ('Translator', 'turns x86 code into arm64 code', [
                ('While it runs', 2, 'blocks, chained'), ('Ahead of time', 2, 'saved, up to 1 GB'),
                ('AVX2, AES', 2, 'translated; no AVX-512'), ('Proof', 1, 'register arithmetic')]),
            ('Windows API', '10,873 functions', [
                ('System, windows', 2, 'tiers 0 and 1'), ('Games', 2, 'tier 2'),
                ('Installers, launchers', 1, 'tier 3'), ('Modern desktop', 1, 'tier 4: .NET, WinRT')]),
            ('Bridges', 'lead to the Mac\u2019s own frameworks', [
                ('Graphics', 2, 'six engines, on Metal'), ('Sound, controllers', 2, 'no real pad tried yet'),
                ('Video', 1, 'plays; no capture'), ('Network, services', 2, 'HTTP, BITS, tasks, WMI')]),
            ('Around it', 'what makes it a product', [
                ('Mac apps', 2, 'for programs and games'), ('Sandbox', 1, 'by a switch'),
                ('Record, replay', 1, 'up to the first engine'), ('Notarised release', 0, 'before the first alpha')])]:
        p.heading(title, words)
        p.cells([(name, w) for name, _, w in items], False, state=[s for _, s, _ in items])
        p.gap(22)
    p.y -= 14


@picture('From a double click to a running program', True)
def spec_launch(p):
    p.bar('game.exe', 'opened in Finder, from its Mac app, or by mast_launch', mono=True)
    p.gap(28)
    p.part('Find its place', 'in the process that asks, which needs no entitlement')
    p.cells([('Identity', 'the program\u2019s company and product, else a random number kept with its folder'),
             ('Container', 'one folder and one registry file, made in 0.2 ms when it is new'),
             ('Session', 'a folder in which the container\u2019s processes meet')])
    p.gap(28)
    p.part('Start mast-host', 'one Mac process for each Windows process')
    p.cells([('Pages', '4 KB instead of the Mac\u2019s 16 KB'), ('Memory order', 'x86\u2019s, on every thread of the program'),
             ('Loader', 'the program, its DLLs, and a stub for each DLL of Mast\u2019s')])
    p.gap(28)
    p.part('Run', 'at once, without waiting for a translation of the whole program')
    p.cells([('Saved code', 'blocks from earlier runs, each checked as it is taken'),
             ('New code', 'translated on several threads as it is reached'),
             ('Background', 'another mast-host translates ahead for the next start')], False)
    p.gap(28)
    p.part('End', 'nothing of Mast\u2019s stays running')
    p.cells([('Exit code', 'goes to whoever started it'), ('Shortcuts', 'of an installer become Mac apps in Applications'),
             ('Container', 'keeps what the program wrote')], False)


@picture('How C: is made of two layers')
def layers(p):
    p.bar('C:\\', 'what the program sees: one ordinary drive, and one registry', mono=True)
    top = p.y
    p.gap(30)
    mid = p.left + (p.right - p.left) / 2
    p.arrow((mid, top + 3), (mid, p.y - 3), both=True)
    p.table(None, [('Container', 'the program\u2019s installs, settings, saves and registry changes', 'read and written'),
                   ('System layer', 'C:\\Windows, stub DLLs, fonts, the first registry, signed inside mast.framework', 'only read')], (18, 62, 20), path=(2,), size=14)
    p.gap(26)
    p.cells([('Read', 'The container is asked first, then the system layer.'),
             ('Write', 'Always goes to the container. A file of the system layer is copied up first, under a hidden name, then renamed.'),
             ('Delete', 'Leaves a mark, .wh.NAME, before anything is removed, so the system\u2019s file stays hidden.'),
             ('Registry', 'Each change is one record at the end of a log, written before memory changes.')], False)
    p.gap(20)
    p.table(('Other drives', 'What they are'), [
        ('D:', 'the folder that the program is in'), ('E:', 'the folder that it was started in'),
        ('F: to Y:', 'what the user picked in a Mac file panel, one letter for each')], (18, 82), mono=(0,))


# docs/technical.md

@picture('How mast.framework is built', True)
def technical_build(p):
    p.bar('./build.sh', 'does all of it, from this repository and the tools that this page names', mono=True)
    p.gap(28)
    p.part('Tables', 'one row for each Windows function')
    p.cells([('signatures/', 'names, types and state of each function'), ('tools/signatures.py', 'checks every row against its function'),
             ('Made from it', 'stub DLLs, thunks, wrappers, the list for mast check')], mono=())
    p.gap(28)
    p.part('Rattle', 'the translator and the Windows API')
    p.cells([('cpu/, runtime/', 'the sources, in Rattle'), ('AnTT', 'Rattle\u2019s checker reads and checks them'),
             ('arm64 backend', 'Mast\u2019s fork writes the code, clang optimizes it'), ('Objects', 'linked without a runtime of their own')])
    p.gap(28)
    p.part('Native code', 'what faces the Mac')
    p.cells([('host/', 'assembly, C and Objective-C'), ('bridges/', 'sound, input, network, drawing, media, services'),
             ('src/', 'the graphics engines, from their own repositories'), ('third_party/', 'libraries, fonts, Mono')], False)
    p.gap(28)
    p.part('Framework', 'host/build.sh puts it together')
    p.cells([('Link', 'libmast.dylib and mast-host'), ('Gather', 'bridges, libraries, licences, the system layer'),
             ('Sign', 'with a certificate and a provisioning profile'), ('mast.framework', 'in build/')])


# docs/platform-facts.md

@picture('A service number of Windows and one of Mast\u2019s')
def facts_numbers(p):
    p.heading('A number in eax at a syscall', '32 bits, the highest on the left')
    count, label = 32, 160
    each = (p.right - p.left - label) / count
    for title, parts in (('Windows 11', [(18, 'always 0', False), (2, 'table', True), (12, 'index of the service', True)]),
                         ('Mast', [(1, '1', True), (31, 'number of the exported function', True)])):
        p.text(p.left, p.y + 24, title, 14, bold=True)
        at = 0
        for bits, words, own in parts:
            x = p.left + label + each * at
            p.frame(x, p.y, each * bits, 38, 'path' if own else 'line', thick=1.5 if own else 1)
            p.text(x + each * bits / 2, p.y + 24, words, 13, 'ink' if own else 'soft', anchor='middle')
            at += bits
        p.y += 56
    p.notes([('Table 0', 'ntoskrnl has 0x000 to 0x1E8 in Windows 11 25H2, which is 489 services.'),
             ('Table 1', 'win32k has 0x1000 to 0x15CC, which is 1,485.'),
             ('So', 'No real number has its top bit set, and one instruction serves both: a program\u2019s own system calls work, and so do Mast\u2019s stubs.')])


@picture('What the Mac gives a process that may ask for it')
def facts_mac(p):
    p.cells([('4 KB pages', 'instead of 16 KB, asked for as the process starts'), ('Low 4 GB', 'free for the program, as on Windows'),
             ('x86 memory order', 'the processor\u2019s own mode, for each thread'), ('x86 flags', 'PF and AF, set by the processor in that mode')], False)
    y = p.y
    p.gap(34)
    for i in range(4):
        x = p.left + (p.right - p.left) * (i + 0.5) / 4
        p.arrow((x, p.y - 3), (x, y + 3))
    p.bar('Entitlement', 'com.apple.developer.cross-architecture-support, which only a provisioning profile gives')
    p.gap(26)
    p.strip([('Chip', ['M1', 'M2', 'M3', 'M4', 'M5', 'M6']), ('NaNs as x86 has them', ['no', 'no', 'yes', 'yes', 'by its level', 'yes'])], 190, size=13)


# docs/deviations.md

@picture('A file dialog of the Mac\u2019s for a program that expects Windows\u2019')
def deviations_dialog(p):
    lanes = [('On Windows', ['Show', 'the user looks', 'choice changes', 'OK', 'Show returns'], (2, 3)),
             ('In Mast', ['Show', 'a Mac panel', 'the user is done', 'events, in order', 'Show returns'], (3,))]
    each = (p.right - p.left - 130) / 5
    for title, steps, told in lanes:
        p.text(p.left, p.y + 25, title, 14, bold=True)
        for i, words in enumerate(steps):
            x = p.left + 130 + each * i
            p.frame(x, p.y, each - 22, 40, 'path' if i in told else 'line', thick=1.5 if i in told else 1)
            p.text(x + (each - 22) / 2, p.y + 25, words, 13, 'ink' if i in told else 'soft', anchor='middle')
            if i:
                p.arrow((x - 19, p.y + 20), (x - 3, p.y + 20))
        p.y += 62
    p.texts(p.left + 130, p.y + 6, 'In the blue boxes the program\u2019s IFileDialogEvents are called. It can still refuse the choice at OK, and the panel opens again.', p.right - p.left - 130, 13)
    p.y += 32


@picture('What the arm64 model was compared with')
def proof_model(p):
    p.bar('The arm64 model', '906 instructions, written in Lean by hand from public knowledge of the architecture')
    top = p.y
    p.gap(36)
    places = p.cells([('An M6', '30,000,000 random instructions: every one that the model has gave the same'),
                      ('LLVM\u2019s disassembler', '2,400,000 random words: the same registers and constants'),
                      ('Arm\u2019s specification', 'all 2\u00b3\u00b2 instruction words: no encoding that Arm lacks'),
                      ('The Sail model', '20,000,000 random instructions: the same results')], False)
    for x, y, w, h in places:
        p.arrow((x + w / 2, top + 3), (x + w / 2, y - 3), both=True)
    p.gap(24)
    p.cells([('What this shows', 'Four sources agree with the model wherever they were compared.'),
             ('What it doesn\u2019t show', 'These are tests. Nothing of the backend is proved, and only an M6 was tried.')], False)


@picture('How Rattle code reads a program\u2019s memory')
def api_handler(p):
    p.cells([('Assembly', 'calls with C\u2019s convention, on a thread that Rattle never made'),
             ('Rattle function', 'asks for memory through GuestMemory, and has no other way to it'),
             ('Handler', 'checks the range, then reads'), ('Memory', 'of the program')])
    y = p.y
    p.gap(30)
    x = p.left + (p.right - p.left) * 0.625
    p.arrow((x, p.y - 3), (x, y + 3), dash=True)
    p.bar('Another handler', 'takes its place in a test, and fails after as many accesses as the test says')


@picture('How a Windows program gets into memory')
def loader(p):
    p.heading('The file', 'hello.exe, a PE image: every size and place in it is checked before it is used')
    top = p.y
    p.cells([('Headers', 'machine, entry point, preferred address'), ('.text', 'x86 code'), ('.rdata', 'constants, imports'), ('.data', 'variables'),
             ('.pdata', 'how to unwind'), ('.reloc', 'what to move')], False, gap=0, ratio=(1.8, 1, 1.25, 1, 1.1, 1.1))
    p.gap(26)
    p.arrow((p.left + 70, p.y - 23), (p.left + 70, p.y - 3))
    p.cells([('Copy', 'each section goes to its place'), ('Relocate', 'addresses change if the place is taken'),
             ('Import', 'by name, number or forwarder; API sets lead to DLLs'), ('Prepare', 'process and thread blocks, TLS, callbacks'), ('Enter', 'the translator takes over')])
    p.gap(24)
    p.heading('An import', 'has one of two targets')
    p.cells([('The program\u2019s own DLL', 'x86 code that runs as the program\u2019s does'),
             ('A stub of Mast\u2019s', 'a real PE image whose functions do syscall with a number of Mast\u2019s, and so reach arm64 code')], False)


@picture('How a function is compared with its page')
def conformance(p):
    p.cells([('Microsoft\u2019s page', 'what each flag, result and error should be'), ('Expected fields', 'written down from the page'),
             ('Runner, in Lean', 'compares field by field'), ('Result', 'same, or listed as a deviation with its reason')])
    x = p.left + (p.right - p.left) * 0.625
    y = p.y
    p.gap(30)
    p.arrow((x, p.y - 3), (x, y + 3))
    p.bar('Test program', 'C, built for Windows, calls the function under Mast and writes what it got')


@picture('What happens to a block of x86 code')
def translator_block(p):
    first = p.cells([('Look up', 'the address in the table of blocks'), ('Decode', 'to the jump that ends the block'),
                     ('Emit', 'a template for each instruction'), ('Chain', 'to the blocks around it'), ('Run', 'with x86\u2019s registers in arm64\u2019s')])
    p.back(first, 'the next jump whose target isn\u2019t chained yet')
    p.gap(22)
    p.heading('When something is in the way')
    p.table(None, [('No template', 'the block ends there, and the interpreter runs that one instruction'),
                   ('Page not allowed', 'the check before the access fails, nothing has changed yet, and the interpreter raises the fault'),
                   ('Code was written', 'the blocks of that page are forgotten and made again'),
                   ('Someone waits', 'each block looks at a flag, where a thread can be stopped safely')], (20, 80))


@picture('What the simulation theorem says')
def proof_theorem(p):
    mid, w = WIDTH / 2, 270
    a, b = p.left, p.right - w
    top = p.y
    for y, name, words, last in ((top, 'x86 state', 'registers and flags', 'x86 state after'), (top + 150, 'arm64 state', 'the same, in their homes', 'arm64 state after')):
        p.frame(a, y, w, 60)
        p.text(a + 14, y + 25, name, 15, bold=True)
        p.text(a + 14, y + 46, words, 13, 'soft')
        p.frame(b, y, w, 60)
        p.text(b + 14, y + 25, last, 15, bold=True)
        p.text(b + 14, y + 46, words, 13, 'soft')
        p.arrow((a + w + 8, y + 36), (b - 8, y + 36))
    for y, what, model in ((top, 'the instructions', 'x86'), (top + 150, 'their templates', 'arm64')):
        p.text(mid, y + 26, what, 13, anchor='middle')
        p.text(mid, y + 55, 'by the %s model' % model, 13, 'soft', anchor='middle')
    for x, words in ((a + 60, 'related: given'), (b + 60, 'related: proved')):
        p.arrow((x, top + 64), (x, top + 146), both=True)
        p.text(x + 14, top + 110, words, 14, 'path')
    p.y = top + 234
    p.cells([('Proved', 'add, or, and, sub, xor, cmp, mov, test and xchg between registers, neg and not, in 32 and 64 bits, and any straight run of them. All 4,672 forms that the translator writes are decoded and compared.'),
             ('Tested only', 'memory and its checks, constants, 8 and 16 bits, adc, sbb, inc, dec, shifts, multiplication, SSE, x87, jumps, chaining and the cache.')], False, state=(2, 0))


@picture('A call from translated code into the API')
def call(p):
    places = p.cells([('Translated code', 'reaches the syscall of a stub'), ('_mast_direct', 'saves the registers, takes the lock'),
                      ('Thunk', 'turns registers and stack into arguments'), ('Function', 'does the work, in Rattle'),
                      ('_mast_returned', 'looks at the stop flag')])
    p.back(places, 'lock given back, registers filled, on after the syscall')


@picture('How a thread waits and is woken')
def wait(p):
    half = (p.right - p.left - 60) / 2
    top = p.y
    p.cells([('The thread that waits', 'puts itself into the list of each object, up to 64, for any or all of them, lets the lock go and sleeps on one address of its own')], x=p.left, room=half)
    h = p.y - top
    p.y = top
    p.cells([('The thread that signals', 'changes the object, goes through its list, and wakes the threads whose whole wait is satisfied')], x=p.right - half, room=half)
    p.y = max(p.y, top + h)
    p.arrow((p.right - half - 3, top + 40), (p.left + half + 3, top + 40))
    p.gap(18)
    p.table(('Case', 'What the Mac\u2019s kernel is asked'), [
        ('Nobody else wants it', 'nothing: 0 sleeps and 0 wakes in 3 million operations'),
        ('Two threads hand over', 'one sleep and one wake each time'),
        ('Object of another process', 'its state is on a page that both map, and is looked at again within milliseconds')], (28, 72))


@picture('The code cache and its four generations')
def code_cache(p):
    room = p.right - p.left
    each = room / 4
    for i, (title, words, share) in enumerate((('Oldest', 'goes next', 1), ('Third', 'full', 1), ('Second', 'full', 1), ('Newest', 'being filled', 0.45))):
        x = p.left + each * i
        p.frame(x, p.y, each, 46, 'line' if i else 'path', dash=not i, thick=1 if i else 1.5)
        for k in range(int(share * 14)):
            p.line([(x + 14 + k * (each - 28) / 13, p.y + 34), (x + 14 + k * (each - 28) / 13, p.y + 40)], 'soft')
        p.text(x + 12, p.y + 22, title, 14, bold=True)
        p.text(x + each - 12, p.y + 22, words, 13, 'soft', anchor='end')
    p.y += 66
    p.cells([('Full', 'the newest generation has no room'), ('Stop', 'every thread is held where a block begins'),
             ('Drop', 'the oldest generation\u2019s blocks and the jumps into them'), ('Go on', 'what is needed again is translated again')])


@picture('How a window works', True)
def window(p):
    p.part('Input', 'the Mac tells the main thread of a key or a click')
    p.cells([('AppKit event', 'on the process\u2019s main thread'), ('Message', 'WM_KEYDOWN, WM_LBUTTONDOWN and the others, in Windows\u2019 order'),
             ('Queue', 'of the thread that made the window')])
    p.gap(28)
    p.part('Program', 'on a thread of its own')
    p.cells([('GetMessage', 'takes the next message'), ('Window procedure', 'x86 code of the program'), ('DefWindowProc', 'and the controls are Mast\u2019s')])
    p.gap(28)
    p.part('Picture', 'drawn by the program, shown by the Mac')
    p.cells([('GDI', 'lines, text and bitmaps go to a surface in memory'), ('NSWindow', 'one for each top-level window'),
             ('Children', 'are Mast\u2019s, drawn inside it')], (1,))
    p.gap(28)
    p.part('Mac', 'what a person meets')
    p.cells([('Panels', 'open, save, folder, color, font'), ('Clipboard', 'and dragging, both ways'), ('Menu bar', 'notification icons'),
             ('Dock', 'the program\u2019s icon and name')], False)


@picture('From an installer to a Mac app')
def installer_app(p):
    p.cells([('Setup.exe', 'opened from Finder by Mast.app, in a new container'), ('Shortcut', 'in the Start menu or on the desktop'),
             ('Mac app', 'in Applications, Mast, with the program\u2019s icon'), ('Started', 'in the same container'),
             ('Trash', 'asks whether to uninstall')])


@picture('Which engine draws what')
def graphics(p):
    p.table(('Program uses', 'Mast takes', 'Its shaders become', 'On the Mac'), [
        ('Direct3D 9, 10, 11, 12', 'Mullion', 'AIR, Metal\u2019s own code', 'Metal'),
        ('Direct3D 3 to 12', 'VKD3D / DXVK / D7VK', 'SPIR-V, then Metal\u2019s language', 'Metal'),
        ('Vulkan', 'MetalVulkan', 'Metal\u2019s language', 'Metal'), ('OpenGL', 'WineMetalGL', 'SPIR-V, then Metal\u2019s language', 'Metal'),
        ('OpenCL', 'MetalCL', 'LLVM\u2019s code, then AIR', 'Metal')], (24, 25, 33, 18), path=(1,), arrow=3)
    p.gap(18)
    p.cells([('If an engine can\u2019t start', 'the next one with the same DLL is tried'),
             ('MAST_BRIDGES=DXVK', 'chooses VKD3D / DXVK / D7VK. By itself it draws Direct3D 3 to 8'),
             ('D3DMetal', 'for Direct3D 11 and 12, with a person\u2019s own copy of Apple\u2019s toolkit')], False)
    p.gap(12)
    p.bar('GPU', 'All of them show an NVIDIA GeForce RTX 4080, so games offer DLSS, which runs on MetalFX.')


@picture('Sound, video and controllers')
def sound_video_controllers(p):
    p.heading('Sound', 'one engine plays everything')
    p.cells([('Programs use', 'WASAPI, XAudio2, DirectSound, wave and MIDI functions'), ('Audio engine', 'a period of 10 ms, heard 32 ms after it is written'), ('Core Audio', 'the Mac\u2019s output')])
    p.gap(20)
    p.heading('Video', 'plays files, doesn\u2019t write them')
    p.cells([('Programs use', 'Media Foundation, DirectShow'), ('FFmpeg', 'reads the file and decodes it'), ('VideoToolbox', 'decodes H.264 and HEVC where it can'),
             ('Picture and sound', 'to a window or texture, and to the audio engine')])
    p.gap(20)
    p.heading('Controllers', 'up to four pads')
    p.cells([('Pads', 'Game Controller, and SDL 3 for those that it leaves out'), ('Wheels, sticks', 'and other devices, by IOKit'),
             ('Programs use', 'XInput, DirectInput, raw input, hid.dll')], (2,))


@picture('One window, two processes')
def shared_window(p):
    half = (p.right - p.left - 200) / 2
    top = p.y
    a = p.cells([('Process A', 'has the Mac\u2019s window')], x=p.left, room=half, stroke='path')[0]
    p.y = top
    p.cells([('Process B', 'draws a page or a game into it')], x=p.right - half, room=half, stroke='path')
    p.arrow((p.right - half - 4, top + 20), (p.left + half + 4, top + 20))
    p.text(WIDTH / 2, top + 13, 'picture', 13, 'soft', anchor='middle')
    p.arrow((p.left + half + 4, top + 40), (p.right - half - 4, top + 40))
    p.text(WIDTH / 2, top + 57, 'keys, mouse, messages', 13, 'soft', anchor='middle')
    p.gap(24)
    p.table(('In the session\u2019s folder', 'What both processes map'), [
        ('Table of windows', 'place, style, class, title and owner; a window\u2019s handle is its place in the table'),
        ('Rings of messages', 'one for each process with windows; a thread of the host takes them out'),
        ('Surfaces', 'GDI draws into shared memory, and each frame of an engine is copied into an IOSurface')], (26, 74))


@picture('How Mast compiles a shader')
def shader_compiler(p):
    p.cells([('Text', 'HLSL, with its macros and includes'), ('Tree', 'names, types and functions'),
             ('Walk', 'through the entry point, with functions put in place'), ('Clean', 'leaves out and joins, gives registers'), ('Write', 'the bytecode and its parts')])
    p.gap(14)
    p.table(('Shader model', 'What is written'), [('1.1 to 3', 'the bytecode of Direct3D 9, with its table of constants'),
                                                   ('4 to 5.1', 'DXBC, for every stage: vertex, hull, domain, geometry, pixel and compute')], (22, 78))
    p.gap(14)
    p.bar('Checked', 'The same source went to Microsoft\u2019s compiler and to this one, and what both made was run with the same inputs.')


@picture('Steam\u2019s start in seconds')
def steam_start(p):
    p.bars([(title, [(name, *values[i]) for name, values in (
        ('Saved code in order of use', ((12, 13), (27, 28))), ('A code cache of 256 MB', ((12, 13), (18, 21))),
        ('Translator optimized', ((6, 8), (10, 11))), ('Windows API optimized too', ((6, 7), (8, 10))))])
        for i, title in enumerate(('Until the first window', 'Until the library page'))], 's', 28)
    p.y -= 6
    p.texts(p.left, p.y + 6, 'Filled up to the fastest start, outlined up to the slowest. On an M6, signed in, with Steam\u2019s own network requests.', p.right - p.left, 13)
    p.y += 14


@picture('From a setup to an installed program')
def installer(p):
    p.table(('Kind of setup', 'Who runs it', 'What Mast adds'), [
        ('.msi', 'msiexec.exe, Mast\u2019s own', 'tables, dialogs, custom actions, cabinets, services, rollback'),
        ('.exe with .msi inside', 'the setup itself, then msiexec', 'the signatures of Microsoft\u2019s packages are checked'),
        ('.inf', 'rundll32 and setupapi', 'file queues, registry and services'),
        ('.NET', 'Mono, by mscoree.dll', 'the assembly cache')], (24, 32, 44), path=(1,))
    p.gap(16)
    p.cells([('Steam starts a game', ''), ('Runs its redistributables', ''), ('All end with 0', ''), ('The game starts', '')])


@picture('Where things lie in a 32-bit process')
def narrow_space(p):
    room = p.right - p.left
    low = room * 0.56
    p.text(p.left, p.y + 14, 'below 4 GB', 13, bold=True)
    p.text(p.left + low, p.y + 14, 'above 4 GB', 13, bold=True)
    p.y += 24
    p.frame(p.left, p.y, low, 118, 'path', thick=1.5)
    p.frame(p.left + low, p.y, room - low, 118)
    p.text(p.left + 14, p.y + 26, 'What the program can reach', 15, bold=True)
    p.texts(p.left + 14, p.y + 50, 'its image and DLLs, heaps, stacks, 32-bit thread and process blocks, stand-ins for objects, windows onto native memory', low - 28)
    p.text(p.left + low + 14, p.y + 26, 'What it never sees', 15, bold=True)
    p.texts(p.left + low + 14, p.y + 50, 'the runtime\u2019s own memory, the 64-bit blocks, converted structures, the bridges and their objects', room - low - 28)
    for share, words, anchor in ((0, '0', 'start'), (low / room, '4 GB', 'middle')):
        p.text(p.left + room * share, p.y + 136, words, 12, 'soft', anchor=anchor, mono=True)
    p.y += 150
    p.notes([('Limit', '0x7FFE0000, or 0xFFFF0000 for a program marked large address aware')])


@picture('A 32-bit call into the 64-bit API')
def narrow_call(p):
    places = p.cells([('Program', 'pushes the arguments in slots of 4 bytes'), ('Stub', 'mov eax, number\nsyscall'),
                      ('narrow.rt', 'reads the slots by the function\u2019s description'), ('Structures', 'with pointers in them are copied to the 64-bit layout'),
                      ('Function', 'the same one that 64-bit programs call')], mono=(1,))
    p.back(places, 'structures copied back, the result in eax, or edx:eax, or st(0)')
    p.gap(18)
    p.strip([('32-bit', ['u32', 'ptr', 'handle', 'size', 'u64', 'f64']), ('slots', ['1', '1', '1', '1', '2', '2']),
             ('becomes', ['zero-extended', 'same address', 'sign-extended', 'zero-extended', 'the value', 'the value'])], 110, size=12)


@picture('Stand-ins for objects between program and bridge')
def narrow_objects(p):
    for title, words, left, middle, right in (
            ('A proxy', 'when the program calls a native object', ('Program', 'a 32-bit pointer'), ('Proxy', '16 bytes below 4 GB, with a table of 32-bit stubs'), ('Native object', 'its method is looked up at each call')),
            ('A face', 'when native code calls an object of the program\u2019s', ('Bridge', 'a 64-bit pointer'), ('Face', 'a table of 64-bit thunks, one for all interfaces'), ('Program\u2019s object', 'its table is read at each call'))):
        p.heading(title, words)
        p.cells([left, middle, right])
        p.gap(20)
    p.bar('Identity', 'One stand-in for each address, so comparing pointers works as on Windows.')


# docs/blood.md

@picture('Where Blood is in Mast')
def blood_places(p):
    p.legend([(2, 'there'), (0, 'not there yet')])
    p.gap(6)
    places = p.cells([('Readers', 'of cabinets, MSZIP and LZX. Bytes in, answer out, and every index checked.'),
                      ('Text', 'between UTF-16, UTF-8 and code pages, and comparing it, many characters at a time.'),
                      ('Models', 'of where threads meet. verify goes through every state. They stand beside the runtime, not in it.'),
                      ('More readers', 'compound files, RTF, XML, installer tables')], False, state=[2, 2, 2, 0])
    top = p.y
    p.gap(34)
    for i in (0, 1):
        x = places[i][0] + places[i][2] / 2
        p.arrow((x, top + 3), (x, p.y - 3), both=True)
    p.text(places[0][0] + places[0][2] + 4, p.y - 12, 'a few functions in C', 13, 'soft', anchor='middle')
    p.bar('Rattle', 'keeps the translator, the processor\u2019s meaning and the proofs, and the API')
    p.gap(12)
    p.bar('Not used', 'Blood\u2019s cryptography and TLS, which its own authors call unaudited', 'line')


# signatures/README.md

@picture('What one row of the signature table makes')
def signatures_row(p):
    p.strip([('row', ['CreateFileW', 'handle', '(wstr,u32,u32,ptr,...)', 'implemented']), ('is', ['name', 'result', 'arguments', 'status'])], 90, path=(0,), size=13)
    top = p.y
    p.gap(34)
    mid = WIDTH / 2
    p.arrow((mid, top + 3), (mid, p.y - 3))
    p.bar('tools/signatures.py build', 'stops if the row and its function in runtime/src have different arguments', mono=True)
    top = p.y
    p.gap(34)
    places = p.cells([('Stub', 'an export in the DLL\u2019s PE image, with a number'), ('Thunk', 'one for all functions of the same shape'),
                      ('Wrapper', 'in runtime/src/api.rt'), ('Database', 'for mast check'), ('Provenance', 'the page it was written from')], False)
    for x, y, w, h in places:
        p.arrow((x + w / 2, top + 3), (x + w / 2, y - 3))
    p.gap(18)
    p.cells([('32-bit programs', 'use the same rows. What differs is in structures, narrow and messages.')], False)


# CLEANROOM.md

@picture('Two groups and the fence between them')
def cleanroom_fence(p):
    half = (p.right - p.left - 120) / 2
    top = p.y
    p.cells([('Core group', 'writes the loader, the translator, the runtime and the Windows API. Has not worked on Wine or ReactOS, and signs that.')], x=p.left, room=half, stroke='path', size=14)
    h = p.y - top
    p.y = top
    p.cells([('Bridge group', 'ports the graphics engines, whose code faces Wine. Writes no core API code.')], x=p.right - half, room=half, size=14)
    h = max(h, p.y - top)
    p.line([(WIDTH / 2, top - 6), (WIDTH / 2, top + h + 36)], 'ink', dash=True, thick=1.5)
    p.y = top + h + 54
    p.text(WIDTH / 2, p.y - 2, 'only mbi.h, which is Mast\u2019s own, crosses the fence', 13, 'soft', anchor='middle')
    p.gap(16)
    p.cells([('May be used', 'Microsoft\u2019s public pages and open specifications; standards such as PE, RFCs, Unicode, Arm\u2019s and Intel\u2019s manuals; what programs do when they run'),
             ('May not', 'Wine, Proton, CrossOver, ReactOS; Microsoft\u2019s source or disassembled programs; text of the SDK\u2019s headers; answers and patches made from these')], False, state=(2, 0), size=14)


# PROVENANCE.md

@picture('What a row of the provenance tables says')
def provenance_row(p):
    p.cells([('Public page', 'or the pages around a function that has none'), ('Function', 'written by a language model, in Rattle'),
             ('Tests', 'fields compared with the page'), ('Review', 'a person reads it against the page'), ('Scan', 'compared with Wine and ReactOS by a tool')], state=(2, 2, 1, 0, 0))
    p.gap(14)
    p.legend([(2, 'done for every function'), (1, 'done for some'), (0, 'waits until the project is finished, as the owner decided')])


# docs/agents.md

@picture('The way of a change through tools/dev')
def agents_change(p):
    p.cells([('Edit', 'runtime/, cpu/, host/, bridges/'), ('check', '12 s: rules, types, the signature table'),
             ('build quick', '1 to 3 min: a package for tests'), ('test --changed', 'the suites for what differs')])
    p.gap(26)
    p.cells([('build full', '50 min, as a job: Rattle, which is stricter'), ('test --all --with main', 'every suite, 7 min'),
             ('Done', 'nothing is published by any of this')])


# docs/launching.md

@picture('From a downloaded program to a Mac app, and its end', True)
def launching_app(p):
    p.bar('game.exe', 'downloaded, or installed by Steam or another launcher', mono=True)
    p.gap(28)
    p.part('Open', 'a double click in Finder')
    p.cells([('The question', 'once for each download: who signed it, and where it came from'),
             ('The container', 'of its own folder, or its launcher\u2019s'), ('It runs', 'with the DLLs of mods beside it')])
    p.gap(28)
    p.part('App', 'in ~/Applications/Mast')
    p.cells([('Name and icon', 'the program\u2019s own, or the launcher\u2019s picture'),
             ('A game of a launcher', 'starts through it, so it is signed in')], False)
    p.gap(28)
    p.part('Later', 'launchd tells Mast when a folder changes')
    p.cells([('Program deleted', 'the app goes, saved games stay'), ('App deleted', 'it stays away'),
             ('Downloaded again', 'the app is back'), ('Moved', 'the app follows')], False)


# docs/games.md

@picture('How far the games came')
def games_state(p):
    p.legend([(2, 'tested, and it works'), (0, 'doesn\u2019t start yet')])
    p.gap(8)
    games = [('Counter-Strike 2', 2), ('Subnautica 2', 2), ('Deadlock', 2), ('Geometry Dash', 2), ('DOOM', 2), ('Dead Cells', 2),
             ('Combat Master', 2), ('Overwatch 2', 2), ('DREDGE', 2), ('Goat Simulator', 2), ('Rain World', 2), ('Nidhogg 2', 2),
             ('CONTROL Resonant', 2), ('BeamNG.drive', 2), ('PEAK', 2), ('Ori', 2), ('Portal 2', 2), ('Mirror\u2019s Edge', 2),
             ('Phantom Blade Zero', 2), ('Celeste', 2), ('DOOM Eternal', 2), ('GTA V Enhanced', 2), ('God of War Ragnar\u00f6k', 2), ('Portal with RTX', 0)]
    each = (p.right - p.left) / 4
    for i, (name, state) in enumerate(games):
        x, y = p.left + each * (i % 4), p.y + 26 * (i // 4)
        p.mark(x + 6, y + 9, state)
        p.text(x + 20, y + 14, name, 14)
    p.y += 26 * ((len(games) + 3) // 4)


@picture('A program that debugs another')
def debug(p):
    p.cells([('Something happens', 'a breakpoint, an exception, a new thread or DLL'), ('All threads stop', 'at a safe place'),
             ('The event', 'goes through the debugger\u2019s door, a socket'), ('The debugger', 'reads memory and registers, writes, steps')])
    p.gap(26)
    p.notes([('Then', 'ContinueDebugEvent lets the threads go on, with the exception handled or passed to the program.'),
             ('Without', 'the Mac\u2019s own debugging, so no entitlement is needed.')])


@picture('What the sandbox lets a program reach')
def sandbox(p):
    p.table(('A program wants', 'By default', 'With --sandbox'), [
        ('Its container and its own folder', 'read and write', 'read and write'),
        ('Folders that the user picked', 'read and write', 'those picked before it started'),
        ('Other files of the user\u2019s', 'Mast says no', 'Mast and macOS say no'),
        ('The Keychain, other apps, Apple events', 'Mast has no way to them', 'macOS says no'),
        ('The network', 'yes; no with --no-network', 'the same'),
        ('Windows, sound, controllers, Metal', 'yes', 'yes')], (36, 30, 34), path=(2,))
    p.gap(16)
    p.cells([('Who enforces it', 'Mast itself by default. In the sandbox the Mac\u2019s kernel does too, also when a program breaks out of Mast'),
             ('For how long', 'from before the program\u2019s first instruction to its end, and for all that it starts')], False)


# third_party_licensing.md

@picture('What is in the framework and under which licence')
def licensing_map(p):
    p.table(('In mast.framework', 'What it is', 'Licence'), [
        ('libmast.dylib, helpers', 'Mast\u2019s own code, with Rattle\u2019s library in it', 'AGPL-3.0, Apache-2.0'),
        ('Bridges, Mast\u2019s own', 'sound, input, network, drawing, media, services', 'AGPL-3.0'),
        ('Bridges, engines', 'Mullion, VKD3D, DXVK, D7VK, MetalVulkan, WineMetalGL, MetalCL', 'LGPL, Zlib, Apache-2.0'),
        ('Libraries/Bundled', 'FFmpeg, GStreamer, GnuTLS, SDL, libusb', 'LGPL, Zlib, BSD'),
        ('Resources/system', 'Mono for .NET Framework programs', 'MIT, Ms-PL, Zlib and others'),
        ('Resources/Fonts', 'free fonts as wide as Windows\u2019', 'OFL, Apache-2.0, Bitstream Vera'),
        ('Resources/Licenses', 'the full texts of all of these', '')], (27, 45, 28), path=(2,))
    p.gap(16)
    p.cells([('Not in it', 'Apple\u2019s D3DMetal, and any program or font of Microsoft\u2019s'),
             ('Can be replaced', 'every engine and library is a file of its own')], False)


# The pages of their own subjects

@picture('What to do when a program fails', True)
def trouble(p):
    p.part('Look', 'before it runs')
    p.cells([('mast check', 'lists what the program needs and Mast lacks'), ('Its answer', 'expected to run, with gaps, or blocked')], ratio=(3, 2))
    p.gap(28)
    p.part('Read', 'after it stopped')
    p.cells([('Crash report', 'in ~/Library/Logs/Mast, made by itself'), ('It says', 'where it stopped, the calls that led there, what was missing')], ratio=(3, 2))
    p.gap(28)
    p.part('Watch', 'while it runs')
    p.cells([('mast trace', 'every call to Windows, in a file'), ('mast debug', 'the Mac\u2019s lldb on the program'), ('mast record', 'the same run, again and again')], False)
    p.gap(28)
    p.part('Try', 'something else')
    p.cells([('Another engine', 'VKD3D / DXVK / D7VK in place of Mullion'), ('Game options', 'arguments, DLL overrides, variables')], False)


@picture('How VoiceOver learns what is in a window')
def voiceover(p):
    p.cells([('VoiceOver asks', 'the Mac\u2019s own way, with nothing to turn on'), ('The window\u2019s thread', 'is asked in the program'), ('The answer', 'names, roles, values, places and actions')])
    p.gap(22)
    p.heading('Who answers', 'the first that knows')
    p.cells([('UI Automation', 'of the program, as Windows Forms and WPF have it'), ('IAccessible', 'which older programs give'),
             ('Mast\u2019s controls', 'buttons, lists, trees, menus, fields')])
    p.gap(18)
    p.bar('Changes', 'the focus, values, selections and menus are told as they change')


@picture('Translated code beside native code')
def speed(p):
    p.bars([('Time for the same work, native code = 1', [(name, value, value) for name, value in (
        ('Integers', 0.88), ('Doubles', 0.96), ('Branches', 0.99), ('Locked addition', 0.99), ('Ten threads', 1.02), ('A small call', 1.06), ('Following pointers', 1.10),
        ('Writing memory', 1.60), ('Floats in vectors', 1.61), ('Reading memory', 1.67), ('A call by pointer', 2.81))])], '\u00d7', 3.6)
    p.y -= 6
    p.texts(p.left, p.y + 6, 'Shorter is faster. One C file, compiled for x86-64 and run in Mast, and compiled for arm64 and run by itself. On an M6.', p.right - p.left, 13)
    p.y += 32


@picture('What runs which kind of program')
def runtimes(p):
    p.table(('The program is', 'What runs it', 'Where that comes from'), [
        ('x86, 64-bit or 32-bit', 'Mast\u2019s translator', 'part of Mast'),
        ('ARM64', 'the processor itself', 'nothing is translated'),
        ('.NET Framework', 'Mono', 'part of Mast'),
        ('.NET 5 or later', 'Microsoft\u2019s runtime', 'the program brings it, or its installer does'),
        ('Visual C++', 'Mast\u2019s C runtime, or an installed one', 'part of Mast, or the game\u2019s setup'),
        ('A page of WebView2', 'Microsoft\u2019s Edge engine', 'its own installer')], (27, 35, 38), path=(1,))


@picture('Two builds of Mast')
def rosetta_two(p):
    p.table(('', 'The main build', 'The build for Rosetta 2'), [
        ('Runs on', 'macOS 27 and later', 'macOS 15 and later'),
        ('x86 code', 'Mast translates it', 'Rosetta 2 runs it'),
        ('Windows functions', 'arm64 code', 'the same sources, as x86-64 code'),
        ('To build it', 'a certificate and an entitlement', 'no certificate, no Keychain'),
        ('For', 'everyone', 'older systems, and working on Mast')], (22, 39, 39), path=(1,))


if __name__ == '__main__':
    folder = os.path.join(ROOT, 'assets/docs')
    os.makedirs(folder, exist_ok=True)
    made = set()
    for name, title, spine, f in PICTURES:
        for theme, colors in THEMES.items():
            page = Page(colors, title, spine)
            try:
                f(page)
            except ValueError as e:
                sys.exit('%s: %s' % (name, e))
            file = '%s-%s.svg' % (name, theme)
            made.add(file)
            with open(os.path.join(folder, file), 'w') as out:
                out.write(page.svg())
    for file in sorted(set(os.listdir(folder)) - made):
        print('not made here any more: assets/docs/' + file)
    print('%d pictures' % len(PICTURES))
