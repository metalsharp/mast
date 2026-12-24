#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""tests/intel/system.py SDK PACKAGE...: whether what a package needs of the Mac is in the SDK of an older system. Every library that its
binaries load has to be there, and every symbol that they need, but for those that may be missing (weak ones). It says nothing about methods of
classes: for those the compiler warns."""
import glob, os, re, subprocess, sys

sdk, packages = sys.argv[1], sys.argv[2:]
word = re.compile(r"'[^']*'|\"[^\"]*\"|[^\s,\[\]]+")
kinds = {'symbols': '', 'weak-symbols': '', 'thread-local-symbols': '', 'objc-classes': 'C', 'objc-eh-types': 'E', 'objc-ivars': 'I'}


def exports():
    """The names of all libraries of the SDK, and all symbols that they give x86-64 programs."""
    libraries, symbols = set(), set()
    for folder, _, files in os.walk(sdk):
        for f in files:
            if not f.endswith('.tbd'): continue
            text = open(folder + '/' + f, errors='replace').read()
            libraries.update(re.findall(r"^install-name:\s*'?([^'\s]+)", text, re.M))
            for targets, body in re.findall(r"- targets:\s*\[([^\]]*)\]((?:\n\s+(?!- targets)[^\n]*)*)", text):
                if 'x86_64-macos' not in targets: continue
                for kind, names in re.findall(r"([a-z-]+):\s*\[([^\]]*)\]", body):
                    if kind not in kinds: continue
                    for n in word.findall(names):
                        n = n.strip('\'"')
                        if kinds[kind] == 'C': symbols.update(('_OBJC_CLASS_$_' + n, '_OBJC_METACLASS_$_' + n))
                        elif kinds[kind] == 'E': symbols.add('_OBJC_EHTYPE_$_' + n)
                        elif kinds[kind] == 'I': symbols.add('_OBJC_IVAR_$_' + n)
                        else: symbols.add(n)
    return libraries, symbols


def output(*command): return subprocess.run(command, capture_output=True, text=True).stdout


libraries, symbols = exports()
if len(symbols) < 100000: sys.exit('system: no SDK in %s' % sdk)
binaries, bad = 0, []
for package in packages: # what they give each other
    for f in output('find', package, '-name', '*.dylib', '-type', 'f').splitlines(): symbols.update(re.findall(r' [A-Z] (\S+)$', output('nm', '-arch', 'x86_64', '-gU', f), re.M))
for package in packages:
    for folder, _, files in os.walk(package):
        for f in files:
            p = folder + '/' + f
            if os.path.islink(p) or open(p, 'rb').read(4) not in (b'\xcf\xfa\xed\xfe', b'\xca\xfe\xba\xbe'): continue
            if 'x86_64' not in output('lipo', '-archs', p): bad.append('%s: not for x86-64' % f); continue
            binaries += 1
            load = output('otool', '-arch', 'x86_64', '-l', p)
            for command, name in re.findall(r'cmd (LC_LOAD_DYLIB|LC_REEXPORT_DYLIB)\n.*\n\s+name (.*?) \(offset', load):
                if name.startswith(('/usr/lib', '/System')) and name not in libraries: bad.append('%s: needs %s' % (f, name))
            least = re.findall(r'minos (\S+)', load)
            if least and int(least[0].split('.')[0]) > 15: bad.append('%s: is for macOS %s' % (f, least[0]))
            for line in output('nm', '-arch', 'x86_64', '-m', '-u', p).splitlines():
                m = re.match(r'\s*\(undefined\) (weak )?external (\S+) \(from (\S+)\)', line)
                if m and not m[1] and m[2] not in symbols: bad.append('%s: needs %s of %s' % (f, m[2], m[3]))
for b in bad: print('FAILED: ' + b)
print('system: %d binaries, %d symbols in %s, %s' % (binaries, len(symbols), os.path.basename(sdk), '%d things missing' % len(bad) if bad else 'passed'))
sys.exit(1 if bad or not binaries else 0)
