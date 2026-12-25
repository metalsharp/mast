#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""rattle-drawings.py: draws the pictures of src/mast-rattle, Mast's fork of Rattle, into its assets folder, in the style of docs/.

A picture says what its page says, so it changes with the page: README.md, docs/backend.md, docs/model.md and docs/building.md there."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drawing_kit import THEMES, Page

FOLDER = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src/mast-rattle/assets')


def overview(p):
    p.part('Mast\u2019s core', 'written in Rattle, in Mast\u2019s repository')
    p.cells([('cpu/', 'the translator from x86 to arm64, and an interpreter'), ('runtime/', 'the loader and the Windows API')], False)
    p.gap(28)
    p.part('This fork', 'compiles it for the Mac')
    p.cells([('Rattle\u2019s front end', 'reads the sources and checks their types'), ('arm64 backend', 'writes the machine code. Added by Mast'),
             ('Optimizer', 'hands the code to clang as LLVM IR. Added by Mast'), ('An object file', 'with functions that C can call')])
    p.gap(28)
    p.part('mast.framework', 'what people install')
    p.cells([('libmast.dylib', 'the object, linked with Mast\u2019s native code'), ('A Windows program', 'starts, is translated, and calls the Windows API')])
    p.gap(28)
    p.bar('arm64-model', 'what 906 instructions of the processor do, in Lean. Added by Mast: its translator is tested and partly proved against it', 'path')


def added(p):
    p.table(('Part', 'Rattle', 'With Mast\u2019s additions'), [
        ('Makes programs for', 'Linux on x86-64', 'macOS on Apple silicon too'),
        ('Its result', 'a whole program', 'an object file that C code links and calls'),
        ('Optimizing', 'its own verified backend', 'clang, from the arm64 code as LLVM IR'),
        ('Processor models', 'x86-64', 'x86-64 and arm64'),
        ('Memory between threads', 'x86\u2019s order', 'arm64\u2019s too, and Apple\u2019s x86 mode')], (24, 32, 44), path=(2,))


def backend(p):
    p.part('Read', 'Rattle\u2019s own front end')
    p.cells([('Sources', '.rt files, one crate or several'), ('Names and types', 'each crate after those it uses'), ('MIR', 'the program in simple steps, in batches')])
    p.gap(28)
    p.part('Write', 'bootstrap/arm64/src, in AnTT')
    p.cells([('Layouts and frames', 'as in Rattle\u2019s small x86-64 backend'), ('Statements', 'each becomes arm64 instructions'), ('Words', 'position-independent, and x18 stays untouched')])
    p.gap(28)
    p.part('Speed up', 'bootstrap/arm64/optimize.py')
    p.cells([('Words', 'read back, a function at a time'), ('LLVM IR', 'says what they do'), ('clang', 'finds a faster way to do the same')])
    p.gap(28)
    p.part('Join', 'bootstrap/arm64/assemble.py')
    p.cells([('exports', 'functions of Rattle that C calls'), ('imports', 'functions of C that Rattle calls'), ('An object file', 'for the linker')], False)
    p.gap(18)
    p.notes([('For Mast', 'The translator became 25 times as fast by the third step, and its code a fourteenth of the size.')])


def calls(p):
    p.cells([('C or assembly', 'on any thread, with any stack'), ('Entry', 'made for each line of exports. Notes how deep the stack may go'),
             ('Rattle', 'the function, with its arguments'), ('Entry of an import', 'for each line of imports'), ('C again', 'what Rattle needs of the Mac')])
    p.gap(20)
    p.notes([('Too deep', 'The process stops with brk #0xB0F before the stack overflows.'), ('A panic', 'It stops with brk #0xDEA.')])


def model(p):
    p.bar('The arm64 model', '906 instructions, written in Lean by hand from public knowledge of the architecture')
    top = p.y
    p.gap(36)
    places = p.cells([('An M6', '30,000,000 random instructions: every one that the model has gave the same'),
                      ('LLVM\u2019s disassembler', '2,400,000 random words: the same registers and constants'),
                      ('Arm\u2019s specification', 'all 2\u00b3\u00b2 instruction words: each is one that Arm gives to an instruction'),
                      ('The Sail model', '20,000,000 random instructions: the same results')], False)
    for x, y, w, h in places:
        p.arrow((x + w / 2, top + 3), (x + w / 2, y - 3), both=True)
    p.gap(24)
    p.cells([('Between threads', '61 small programs, 250 million runs in each mode of an M6: the model allows every outcome'),
             ('Used by', 'Mast\u2019s translator: a proof in Mast\u2019s cpu/proof covers 4,672 forms of the code that it writes')], False)


def building(p):
    p.part('Once', 'about 6 minutes')
    p.cells([('Rust', 'compiles AnTT, Rattle\u2019s checker'), ('antt', 'one program, which runs all that follows')])
    p.gap(28)
    p.part('Once for core', 'about 5 minutes')
    p.cells([('Rattle\u2019s core library', 'read, named and translated'), ('Kept', 'every crate after it starts from there')])
    p.gap(28)
    p.part('Each crate', 'a minute for a small one, about 50 for Mast\u2019s core')
    p.cells([('Your crate', 'crates, exports and imports beside its sources'), ('Batches', 'as many at once as the memory holds'), ('An object file', 'in build/')])


PICTURES = [('overview', 'How Mast\u2019s core becomes a part of mast.framework', True, overview), ('added', 'What Mast adds to Rattle', False, added),
            ('backend', 'From Rattle\u2019s sources to an arm64 object file', True, backend), ('calls', 'Calls between C and Rattle', False, calls),
            ('model', 'The arm64 model, and what it was compared with', False, model), ('building', 'What a build does, and how long it takes', True, building)]

if __name__ == '__main__':
    os.makedirs(FOLDER, exist_ok=True)
    for name, title, spine, draw in PICTURES:
        for theme, colors in THEMES.items():
            page = Page(colors, title, spine)
            draw(page)
            with open(os.path.join(FOLDER, '%s-%s.svg' % (name, theme)), 'w') as out:
                out.write(page.svg())
    print('%d pictures' % len(PICTURES))
