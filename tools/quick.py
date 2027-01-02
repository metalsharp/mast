#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""quick.py runtime|cpu ROOT WORK OUT|check: compiles runtime/src or cpu/src with rustc.

Rattle's front end takes most of an hour for the runtime. Rattle is close enough to Rust that rustc takes the same sources in under
a minute, once the few names that are Rattle's own have a stand-in. What it makes is for trying a change, for the build for
Rosetta 2, and for releases by `tools/dev build release`. Rattle refuses things that rustc takes. ROOT has the sources, WORK is a folder for the copies, OUT the object.
QUICK_TARGET is another processor and macOS than arm64-apple-macos27.0, see tools/intel.py."""
import glob, os, re, shutil, subprocess, sys

TYPES = {'i': 'u64', 'd': 'f64', 's': 'f32'}
LIBRARY = '''#[no_mangle] pub extern "C" fn rust_eh_personality() {}
#[panic_handler] fn panic(_: &core::panic::PanicInfo) -> ! { extern "C" { fn abort() -> !; } unsafe { abort() } }
'''
MOVES = 'pub use core::ptr::{read as load, read_unaligned as load_unaligned, write as store, write_unaligned as store_unaligned};\n'
EXCHANGE = '''pub unsafe fn copy_nonoverlapping<T>(to: *mut T, from: *const T, bytes: usize) { core::ptr::copy_nonoverlapping(from as *const u8, to as *mut u8, bytes) }
pub unsafe fn compare_exchange<T: Copy>(target: *mut T, expected: T, new: T) -> T {
    use core::mem::transmute_copy as t; use core::sync::atomic::{Ordering::SeqCst, *};
    match core::mem::size_of::<T>() {
%s        _ => loop {},
    }
}
''' % ''.join('        %d => { let r = match (*(target as *const AtomicU%d)).compare_exchange(t(&expected), t(&new), SeqCst, SeqCst) { Ok(x) | Err(x) => x }; t(&r) }\n' % (n, 8 * n) for n in (1, 2, 4, 8))


def read(p): return open(p).read()
def write(p, t): open(p, 'w').write(t)
def rows(p): return [l.split() for l in read(p).splitlines() if l.strip()]


def library(folder, more):
    """lib.rs as a static library's, with the modules that this script writes."""
    p = folder + '/lib.rs'; t = read(p); i = t.index('pub mod ')
    write(p, '#![no_std]\n' + t[:i].replace('//!', '//') + more + LIBRARY + t[i:])


def runtime(root, folder):
    # Functions of the host: the rows of runtime/imports say the C types behind the numbers.
    p = folder + '/host.rs'
    known = {m.group(1): m.group(0) for m in re.finditer(r'pub fn (\w+)\(([^)]*)\) -> (\w+)', read(p))}
    outside, inside, had = [], [], set()
    for symbol, path, kinds in rows(root + '/runtime/imports'):
        name = path.split('::')[-1]; had.add(name); args, result = kinds.split('>')
        outside.append('    #[link_name = "%s"] fn c_%s(%s) -> %s;' % (symbol, name, ', '.join('a%d: %s' % (i, TYPES[t]) for i, t in enumerate(args)), TYPES[result]))
        given = ', '.join({'i': 'a%d', 'd': 'f64::from_bits(a%d)', 's': 'f32::from_bits(a%d as u32)'}[t] % i for i, t in enumerate(args))
        inside.append('#[inline(always)] pub fn %s(%s) -> u64 { unsafe { c_%s(%s)%s } }' % (name, ', '.join('a%d: u64' % i for i in range(len(args))), name, given, {'i': '', 'd': '.to_bits()', 's': '.to_bits() as u64'}[result]))
    left = [s + ' { loop {} }' for n, s in known.items() if n not in had]
    write(p, 'extern "C" {\n' + '\n'.join(outside) + '\n}\n' + '\n'.join(inside + left) + '\n')
    doors = []
    for symbol, path, kinds in rows(root + '/runtime/exports'):
        args, result = kinds.split('>')
        doors.append('#[export_name = "%s"] pub extern "C" fn e_%s(%s) -> %s { crate::%s(%s) }' % (symbol, re.sub(r'\W', '_', symbol), ', '.join('a%d: %s' % (i, TYPES[t]) for i, t in enumerate(args)), TYPES[result], path.replace('runtime::', '', 1), ', '.join('a%d' % i for i in range(len(args)))))
    write(folder + '/doors.rs', '\n'.join(doors) + '\n')
    p = folder + '/state.rs'; t = read(p)
    write(p, t.replace('use core::operations::{load, load_unaligned, store, store_unaligned};', MOVES[4:].rstrip()))
    # Rattle reads the arguments before it lends the buffer; rustc wants that written out.
    p = folder + '/dbghelp.rs'
    write(p, re.sub(r'(?m)^( *)(put_dir\(&mut b, directory, [0-9], [0-9], [a-z]+, )(b\.size - [a-z]+)\);', r'\1let left_ = \3; \2left_);', read(p)))
    library(folder, 'pub mod doors;\n')


def cpu(root, folder):
    for p in glob.glob(folder + '/*.rs'): write(p, read(p).replace('core::operations::', 'crate::prim::'))
    write(folder + '/prim.rs', MOVES + EXCHANGE)
    signatures = lambda p: {m.group(1): (m.group(2), m.group(3)) for m in re.finditer(r'pub fn (\w+)\(([^)]*)\)(?: -> (\w+))?', read(p))}
    names = lambda args: ', '.join(x.split(':')[0].strip() for x in args.split(',') if x.strip())
    p = folder + '/host.rs'; known = signatures(p); text = read(p); outside = []
    for symbol, path, *_ in rows(root + '/cpu/imports'):
        name = path.split('::')[-1]; args, result = known[name]; result = ' -> ' + result if result else ''
        outside.append('#[link_name="%s"] fn c_%s(%s)%s;' % (symbol, name, args, result))
        text, n = re.subn(r'pub fn %s\([^)]*\)(?: -> \w+)? \{[^}]*\}' % name, lambda m: '#[inline(always)] pub fn %s(%s)%s { unsafe { c_%s(%s) } }' % (name, args, result, name, names(args)), text)
        assert n == 1, name
    write(p, text + '\nextern "C" {\n' + '\n'.join(outside) + '\n}\n')
    doors = []
    for symbol, path, *_ in rows(root + '/cpu/exports'):
        q = path.split('::'); args, result = signatures(folder + '/' + (q[1] if len(q) == 3 else 'lib') + '.rs')[q[-1]]; result = ' -> ' + result if result else ''
        doors.append('#[export_name="%s"] pub extern "C" fn e_%s(%s)%s { crate::%s(%s) }' % (symbol, symbol, args, result, '::'.join(q[1:]), names(args)))
    write(folder + '/doors.rs', '\n'.join(doors) + '\n')
    library(folder, 'pub mod doors; pub mod prim;\n')


def main():
    what, root, work, out = sys.argv[1:]
    folder = work + '/' + what + '-rs'
    shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder)
    for p in glob.glob('%s/%s/src/*.rt' % (root, what)): shutil.copy(p, folder + '/' + os.path.basename(p)[:-3] + '.rs')
    if what == 'cpu':
        # The decode tables and the operations' numbers, from Rattle's x86 model, which cpu/build.sh asked.
        subprocess.run([sys.executable, root + '/cpu/tables.py', root + '/build/probe.txt', root + '/build/probe32.txt', (work if out == 'check' else os.path.dirname(out)) + '/tables.s', folder + '/ops.rs'], check=True, stdout=subprocess.DEVNULL)
    {'runtime': runtime, 'cpu': cpu}[what](root, folder)
    if out == 'check':
        sys.exit(subprocess.run(['rustc', '--edition', '2021', '--crate-type', 'lib', '--emit=metadata', '-C', 'panic=abort', '-A', 'warnings', '--error-format=short', '--out-dir', work, folder + '/lib.rs'], cwd=folder).returncode)
    archive = '%s/%s.a' % (work, what)
    target = os.environ.get('QUICK_TARGET', 'arm64-apple-macos27.0')
    other = ['--target', 'x86_64-apple-darwin'] if target.startswith('x86_64') else []
    r = subprocess.run(['nice', 'rustc', *other, '--edition', '2021', '--crate-type', 'staticlib', '-C', 'panic=abort', '-C', 'opt-level=' + os.environ.get('OPT', '1'), '-C', 'codegen-units=4', '-C', 'overflow-checks=off', '-A', 'warnings', '-o', archive, folder + '/lib.rs'])
    if r.returncode: sys.exit(1)
    visible = []
    if what == 'cpu':
        listed = work + '/cpu.exports'; write(listed, ''.join('_%s\n' % r[0] for r in rows(root + '/cpu/exports'))); visible = ['-Wl,-exported_symbols_list,' + listed]
    sys.exit(subprocess.run(['clang', '-target', target, '-r', '-nostdlib', '-Wl,-force_load,' + archive, *visible, '-o', out]).returncode)


main()
