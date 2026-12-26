#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""intel.py: what the build for Rosetta 2 has that the main one hasn't, see docs/rosetta.md. host/build-intel.sh runs it.

  intel.py check TREE               whether the sources still have what is changed
  intel.py sources TREE             changes a copy of the sources, in place
  intel.py signatures TREE CLANG    what tools/signatures.py makes, with thunks and stubs for guest code that runs as it is

The main build's sources stay as they are, and each change here names the text that it replaces: if that isn't there exactly
once, the build stops, and this file has to follow."""
import os, re, struct, sys

# Functions of C that host/intel has its own of.
SYMBOLS = {'posix_spawnattr_set_4k_page_size_np': 'mast_intel_4k'}

CHANGES = [
    # The addresses that programs have: from 0x7FF700000000 on they are the Mac's own libraries.
    ('runtime/src/vm.rt', '(0x7FF000000000, 0x7FF7FE000000)', '(0x7FF600000000, 0x7FF700000000)'),
    ('runtime/src/vm.rt', 'const LIBRARIES_END: u64 = 0x7FF7DE000000;', 'const LIBRARIES_END: u64 = 0x7FF6E0000000;'),
    # Memory has the protection that the program gave it.
    ('runtime/src/vm.rt', 'if !s.arm() || may & WRITE != 0 { poke(at, value); return; }', 'if may & WRITE != 0 { poke(at, value); return; }'),
    ('runtime/src/mac.rt', '        // Translated code looks at a table of its own first.\n        if !self.arm() { host::x86_plain(self.thread, at, size); return; }\n        // PROT_READ and PROT_WRITE. What may run is made to when it does.\n', '        // PROT_READ, PROT_WRITE and PROT_EXEC.\n'),
    ('runtime/src/mac.rt', 'else if value & WRITE != 0 { READ_WRITE } else { 1 };', 'else { 1 | if value & WRITE != 0 { 2 } else { 0 } | if value & vm::EXECUTE != 0 { 4 } else { 0 } };'),
    # A bridge writes its stubs without asking.
    ('runtime/src/bridge.rt', 'if s.arm() { 0x40 } else { 0x20 }', '0x40'),
    # The shared page is read as it is, and the runtime has a view of its own.
    ('runtime/src/effects.rt', 'if self.arm() { self.p(ARM_SHARED) } else { crate::vm::SHARED }', 'self.p(ARM_SHARED)'),
    ('runtime/src/process.rt', '    if !s.arm() { vm::shared(s); }\n', ''),
    ('runtime/src/process.rt', '    if s.arm() { return; }\n    let ticks = s.ticks();\n', '    if s.p(CLOCKS_READY) != 0 { return; }\n    let ticks = s.ticks();\n'),
    ('runtime/src/start.rt', '    if s.arm() {\n        vm::shared(s);\n', '    {\n        host::mast_arm_start();\n        vm::shared(s);\n'),
    ('runtime/src/start.rt', '        s.set_t(ARM, 1);\n        s.set_p(ARM_ENTRY, host::mast_arm_start());\n', '        give_up(s, b"this is an ARM64 program, which Mast\'s build for Rosetta 2 can\'t run: ", program, b"", INVALID_IMAGE_FORMAT);\n'),
    # There is nothing to translate, so nothing is kept, and no key is needed for it: this build has none of the Keychain's functions.
    ('runtime/src/translations.rt', '    let off = host::getenv(words(s, b"MAST_INTERPRET"));\n    off == 0 || peek8(off) == 0\n', '    let _ = s;\n    false\n'),
    ('runtime/imports', 'mast_keychain_names runtime::host::mast_keychain_names i>i\n', ''),
    ('runtime/imports', 'SecItemCopyMatching runtime::host::SecItemCopyMatching ii>i\nSecItemAdd runtime::host::SecItemAdd ii>i\n', ''),
    ('runtime/src/start.rt', 'if !s.arm() && crate::translations::use_cached(s) {', 'if false {'),
    # The stubs find the thread's records in its TEB.
    ('runtime/src/process.rt', '    poke(t + TEB, teb);\n', '    poke(t + TEB, teb);\n    poke(teb + 0x18F8, t);\n'),
    ('runtime/src/threads.rt', 'if s.arm() && peek(t + IN_GUEST) == 1 { s.stop_now(t); }', 'if peek(t + IN_GUEST) == 1 { s.stop_now(t); }'),
    # All of a stack is there from the start, as with a program whose header asks for that. Rosetta makes one step of a function's first
    # pushes, and ends the process if a guard page stops it in the middle: "unexpectedly need to EmulateForward".
    ('runtime/src/process.rt', 'let first = least(round_up(most(commit, 0x4000), 4096) + 2 * 4096, size - 0x3000);', 'let _ = commit;\n    let first = size - 0x3000;'),
    ('runtime/src/fiber.rt', '    let first = round_up(if wanted < 0x4000 { 0x4000 } else { wanted }, 4096) + 2 * 4096;\n    let first = if first > size - 0x3000 { size - 0x3000 } else { first };\n', '    let _ = wanted;\n    let first = size - 0x3000;\n'),
    # Below 1 TB, where the Mac has nothing of its own under Rosetta.
    ('runtime/src/vm.rt', '(0x8000000000, 0x10000000000)', '(0x7000000000, 0x10000000000)'),
    # A call that is made again: at the stub's own instruction, or at one like it, see mast_arm_start in host/intel/signals.c.
    ('runtime/src/dispatch.rt', 'else { s.set_t(RIP, s.t(RIP) - 2); }', 'else { s.set_t(RIP, if peek16(s.t(RIP) - 2) == 0x050F { s.t(RIP) - 2 } else { 0x7FFE2000 }); }'),
    # What a CONTEXT gives is all of the registers.
    ('runtime/src/exception.rt', '    let flags = peek32(from + C_FLAGS);\n    if flags & 1 != 0 {\n        poke(t + RIP,', '    let flags = peek32(from + C_FLAGS);\n    poke(t + ARM_HOW, 2);\n    if flags & 1 != 0 {\n        poke(t + RIP,'),
    ('runtime/src/exception.rt', '        3 => access(s, s.t(FAULT_AT), s.t(FAULT_KIND)),\n', '        3 => unlike(s, s.t(FAULT_AT), s.t(FAULT_KIND)),\n'),
    ('runtime/src/exception.rt', '/// An access that a page refused, in the guest\'s code or in a function of the API that got its address.\n', '''/// An access that the processor refused: `kind` is 0 for reading, 1 for writing, and 8 for running. The table of pages may allow it:
/// another thread changed it meanwhile, or the Mac has other rights for the page. Then the instruction runs again.
fn unlike<S: Sys>(s: &S, at: u64, kind: u64) {
    let value = vm::page(s.t(PAGES), at);
    let same = s.t(A_LAST) == s.t(RIP) && s.t(A_LAST + 8) == at;
    s.set_t(A_LAST, s.t(RIP));
    s.set_t(A_LAST + 8, at);
    let tries = if same { s.t(A_LAST + 16) + 1 } else { 0 };
    s.set_t(A_LAST + 16, tries);
    if tries < 1000 && value & vm::GUARD == 0 {
        if kind == 0 && at & !0xFFF == vm::SHARED { s.show_clocks(); return; }
        if value & (match kind { 0 => READ, 1 => WRITE, _ => vm::EXECUTE }) != 0 { if tries != 0 { s.guard(at & !0xFFF, 4096, value); } return; }
    }
    access(s, at, kind)
}

/// An access that a page refused, in the guest's code or in a function of the API that got its address.
'''),
    ('runtime/src/vm.rt', '/// Writes 8 bytes of an image that the program itself may not be able to write.\n', '''/// The same with 4 bytes.
pub fn put32<S: Vm>(s: &S, at: u64, value: u64) {
    let may = page(s.t(PAGES), at);
    if may & WRITE != 0 { poke32(at, value); return; }
    s.guard(at & !0xFFF, 4096, may | READ | WRITE);
    poke32(at, value);
    s.guard(at & !0xFFF, 4096, may);
}
/// Writes 8 bytes of an image that the program itself may not be able to write.
'''),
    ('runtime/src/module.rt', 'if word == 4 { poke32(i.base + slot, address); } else { vm::put', 'if word == 4 { vm::put32(s, i.base + slot, address); } else { vm::put'),
    ('runtime/src/narrow_exception.rt', '    let flags = peek32(from);\n    if flags & 1 != 0 {\n        poke(t + RIP,', '    let flags = peek32(from);\n    poke(t + ARM_HOW, 2);\n    if flags & 1 != 0 {\n        poke(t + RIP,'),
    ('signatures/guest32.s', '    mov ecx, eax\n    mov eax, 0x80000000\n    syscall\n', '    mov ecx, eax\n    mov eax, 0x80000000\n    .byte 0x9A\n    .long 0x7FFE2010\n    .word 0x2B\n'),
    # The end of a run: into the runtime as every other call, see `stub`.
    ('host/bundles.m', '@"LSMinimumSystemVersion": @"27.0"', '@"LSMinimumSystemVersion": @"15.0"'),
    # The array of a thread's blocks is also in the Mac's slots, if the thread runs with those.
    ('runtime/src/module.rt', 'else { poke(peek(t + TEB) + 0x58, at); } }', 'else { crate::host::mast_intel_array(t, at); } }'),
    ('runtime/src/host.rt', 'pub fn mast_arm_apart(a: u64, b: u64) -> u64 { 0 }', 'pub fn mast_arm_apart(a: u64, b: u64) -> u64 { 0 }\npub fn mast_intel_array(a: u64, b: u64) -> u64 { 0 }'),
    ('runtime/imports', 'mast_arm_apart runtime::host::mast_arm_apart ii>i', 'mast_arm_apart runtime::host::mast_arm_apart ii>i\nmast_intel_array runtime::host::mast_intel_array ii>i'),
    # What is past the first words of the TEB is found by its address, not by gs, for the same reason.
    ('signatures/guest.s', '    mov dword ptr gs:[0x68], 0\n    mov rax, gs:[rax * 8 + 0x1480]', '    mov dword ptr gs:[0x68], 0\n    mov rdx, gs:[0x30]\n    mov rax, [rdx + rax * 8 + 0x1480]'),
    ('signatures/guest.s', '    jae 1f\n    mov rax, gs:[rax * 8 + 0x1480]', '    jae 1f\n    mov rdx, gs:[0x30]\n    mov rax, [rdx + rax * 8 + 0x1480]'),
    ('signatures/guest.s', '    mov gs:[rax * 8 + 0x1480], rdx', '    mov r8, gs:[0x30]\n    mov [r8 + rax * 8 + 0x1480], rdx'),
    ('signatures/guest.s', '    mov rdx, gs:[0x1780]\n    test rdx, rdx\n    jz 9f\n    mov dword', '    mov rdx, gs:[0x30]\n    mov rdx, [rdx + 0x1780]\n    test rdx, rdx\n    jz 9f\n    mov dword'),
    ('signatures/guest.s', '    mov rdx, gs:[0x1780]\n    test rdx, rdx\n    jz 9f\n    mov rax', '    mov rdx, gs:[0x30]\n    mov rdx, [rdx + 0x1780]\n    test rdx, rdx\n    jz 9f\n    mov rax'),
    ('signatures/guest.s', '    mov r8, gs:[0x1780]', '    mov r8, gs:[0x30]\n    mov r8, [r8 + 0x1780]'),
    ('signatures/guest.s', 'MastCallbackReturn:\n    mov r10, rax\n    mov eax, 0x80000000\n    syscall\n', 'MastCallbackReturn:\n    mov r10, rax\n    mov eax, 0x80000000\n    lea r11, [rip + 7]\n    .byte 0xFF, 0x24, 0x25\n    .long 0x7FFE1000\n'),
    ('signatures/guest.s', 'MastConsolidateReturn:\n    mov r10, rax\n    mov eax, 0x80000000\n    syscall\n', 'MastConsolidateReturn:\n    mov r10, rax\n    mov eax, 0x80000000\n    lea r11, [rip + 7]\n    .byte 0xFF, 0x24, 0x25\n    .long 0x7FFE1000\n'),
]


def check(root):
    """Whether each text that is replaced is there once, among the changes to the same file before it."""
    texts, wrong = {}, 0
    for path, old, new in CHANGES:
        text = texts.setdefault(path, open(os.path.join(root, path)).read())
        if text.count(old) != 1:
            wrong += 1
            print('%s has this %d times, and not once:\n%s' % (path, text.count(old), old))
        texts[path] = text.replace(old, new, 1)
    print('%d changes' % len(CHANGES))
    return wrong


def sources(tree):
    texts = {}
    for path, old, new in CHANGES:
        t = texts.get(path) or open(tree + '/' + path).read()
        if t.count(old) != 1:
            sys.exit('tools/intel.py: %s has this %d times, and not once:\n%s' % (path, t.count(old), old))
        texts[path] = t.replace(old, new)
    path = 'runtime/imports'
    rows = [line.split(' ', 1) for line in (texts.get(path) or open(tree + '/' + path).read()).splitlines()]
    texts[path] = ''.join('%s %s\n' % (SYMBOLS.get(name, name), rest) for name, rest in rows)
    for path, t in texts.items():
        open(tree + '/' + path, 'w').write(t)


# Stubs. The runtime's entries are in a page behind KUSER_SHARED_DATA, which 32 bits of an address reach from everywhere.

def stub(f):
    number = f.service if f.service is not None else 0x80000000 | f.id
    if f.service is not None:
        # mov r10, rcx; mov eax, N; test byte ptr [7FFE0308h], 1; jne +3; syscall; ret; int 2Eh; ret: byte for byte as on Windows, since
        # sandboxes and protections compare them, Chromium's first of all. The Mac has no service of such a number, and says so by SIGSYS.
        return b'\x4c\x8b\xd1\xb8' + struct.pack('<I', number) + bytes.fromhex('f604250803fe7f01 7503 0f05 c3 cd2e c3')
    # mov r10, rcx; nop word ptr [rax + rax]; mov eax, N; lea r11, [the ret]; jmp [7FFE1000h]; syscall; ret
    return b'\x4c\x8b\xd1' + bytes.fromhex('660f1f440000') + b'\xb8' + struct.pack('<I', number) + bytes.fromhex('4c8d1d09000000 ff24250010fe7f 0f05 c3')


def stub32(number, slots, cdecl, eax=False):
    # As tools/narrow.py has it, with call 2B:7FFE2010h in the place of the syscall.
    head = bytes.fromhex('8bc8' if eax else '8bff') + bytes.fromhex('55 8bec 5d b8') + struct.pack('<I', number) + bytes.fromhex('9a1020fe7f2b00')
    return head + (b'\xc3' if cdecl or not slots else b'\xc2' + struct.pack('<H', 4 * slots))


# Thunks. rbx is the thread, r12 the function, r13 the place of the fifth argument, and the arguments of Mast's own functions begin
# in rsi, after the thread.

WHOLE = ('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9')
HALF = {'rax': 'eax', 'rdi': 'edi', 'rsi': 'esi', 'rdx': 'edx', 'rcx': 'ecx', 'r8': 'r8d', 'r9': 'r9d'}
GENERAL = (0x50, 0x10, 0x40, 0x48)  # r10, rdx, r8, r9


def load(kind, to, place):
    if kind == 's':
        return '    movsxd %s, dword ptr [%s]' % (to, place)
    if kind in 'bh':
        return '    movzx %s, %s ptr [%s]' % (HALF[to], 'byte' if kind == 'b' else 'word', place)
    if kind in 'wf':
        return '    mov %s, dword ptr [%s]' % (HALF[to], place)
    return '    mov %s, qword ptr [%s]' % (to, place)


def thunk(kinds):
    host = kinds.startswith('H')
    arguments, result = kinds[host:].split('_')
    lines = ['_mast_thunk_%s:' % kinds]
    if len(arguments) > 4:
        lines.append('    stack_arguments %d' % (8 * (len(arguments) - 4)))
    if host:
        # The C library's own convention: real numbers in the vector registers.
        general = real = 0
        for i, kind in enumerate(arguments):
            if kind in 'fd':
                lines.append('    %s xmm%d, %s ptr [rbx + %d]' % (*(('movss', real, 'dword') if kind == 'f' else ('movsd', real, 'qword')), 0x100 + 16 * i))
                real += 1
            else:
                lines.append(load(kind, WHOLE[general], 'rbx + %d' % GENERAL[i]))
                general += 1
        lines.append('    call _mast_call_host')
    else:
        beyond = len(arguments) - 5
        room = (8 * beyond + 15) // 16 * 16
        if beyond > 0:
            lines.append('    sub rsp, %d' % room)
        for i, kind in reversed(list(enumerate(arguments))):
            place = 'rbx + %d' % (0x100 + 16 * i if kind in 'fd' else GENERAL[i]) if i < 4 else 'r13 + %d' % (8 * (i - 4))
            lines.append(load(kind, WHOLE[i + 1] if i < 5 else 'rax', place))
            if i >= 5:
                lines.append('    mov [rsp + %d], rax' % (8 * (i - 5)))
        lines += ['    mov rdi, rbx', '    call r12']
        if beyond > 0:
            lines.append('    add rsp, %d' % room)
    if result in 'fd':
        if host:
            return '\n'.join(lines + ['    mov edx, %d' % sum(k in 'fd' for k in arguments), '    jmp _mast_real_result_' + result]) + '\n'
        lines += ['    mov [rbx + 256], rax', '    mov qword ptr [rbx + 264], 0']
    elif result in 'ws':
        lines += ['    mov eax, eax', '    mov [rbx], rax']
    elif result in 'bh':
        lines += ['    movzx eax, %s' % ('al' if result == 'b' else 'ax'), '    mov [rbx], rax']
    else:
        lines.append('    mov [rbx], rax')
    return '\n'.join(lines + ['    jmp _mast_returned']) + '\n'


def signatures(tree, clang):
    sys.path.insert(0, tree + '/tools')
    import signatures as made
    made.stub, made.thunk, made.narrow.stub = stub, thunk, stub32
    made.build(clang)
    path = tree + '/build/thunks.s'
    t = open(path).read()
    head = '#include "host/state.h"\n#include "host/thunk.h"\n\n.text\n.p2align 2\n'
    if t.count(head) != 1:
        sys.exit('tools/intel.py: the head of build/thunks.s is another one')
    # The tables behind the thunks are data, in either syntax.
    open(path, 'w').write(t.replace(head, '#include "host/intel/intel.h"\n#include "host/intel/thunk.h"\n\n.intel_syntax noprefix\n.text\n'))


if len(sys.argv) == 3 and sys.argv[1] == 'check':
    sys.exit(check(sys.argv[2]) != 0)
elif len(sys.argv) == 3 and sys.argv[1] == 'sources':
    sources(sys.argv[2])
elif len(sys.argv) == 4 and sys.argv[1] == 'signatures':
    signatures(sys.argv[2], sys.argv[3])
else:
    sys.exit(__doc__)
