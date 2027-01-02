#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""check.py: compares signatures/structures, narrow and messages with what two compilers make of the Windows headers.

  check.py OUT [DLL ...]     OUT is a folder for what it generates; with DLLs, only their functions are checked

Only the compilers read the headers. This program sees numbers: sizes, offsets, and for a function's arguments whether
they are pointers and how large they and what they point to are. What it reports is a reason to look at Microsoft's page
again, and says no more than that. `known` lists what the headers lack or have otherwise, each with its reason."""

import os
import re
import subprocess
import sys

import tables

HERE = os.path.dirname(os.path.abspath(__file__))
COMPILERS = {32: 'i686-w64-mingw32-g++', 64: 'x86_64-w64-mingw32-g++'}
FLAGS = ['-std=gnu++20', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-DNTDDI_VERSION=0x0A00000C', '-D_WIN32_IE=0x0A00', '-DPSAPI_VERSION=2',
         '-DSTRICT', '-DSECURITY_WIN32', '-DCOBJMACROS', '-DISOLATION_AWARE_ENABLED=0', '-w', '-fpermissive', '-fmax-errors=0', '-fno-diagnostics-show-caret']
# Microsoft's long double is a double.
FLAGS.append('-mlong-double-64')
HEADERS = '''winsock2 ws2tcpip mswsock windows windowsx winternl commctrl commdlg cderr dlgs shellapi shlobj shlwapi shobjidl ole2 oleauto olectl
objbase oleidl propsys propvarutil propkey propidl ddeml mmsystem dbghelp psapi setupapi winver aclapi sddl winsvc ntsecapi lm wincrypt
wintrust softpub mscat bcrypt ncrypt iphlpapi icmpapi netioapi uxtheme vssym32 dwmapi imm richedit usp10 userenv wtsapi32 tlhelp32 winspool
powrprof powerbase rpc rpcndr rpcproxy rpcdce rpcasync midles avrt pdh wininet winhttp urlmon mlang wincred cryptuiapi winnetwk
physicalmonitorenumerationapi highlevelmonitorconfigurationapi lowlevelmonitorconfigurationapi cfgmgr32 hidsdi
windns dhcpcsdk dhcpcsdk evntrace evntprov winevt werapi errorrep sfc tbs wlanapi bluetoothapis ks ktmw32 qos2 ndfapi sensapi shellscalingapi dimm
stdio stdlib string wchar math time io process signal setjmp locale conio direct mbstring fenv float eh.h sys/stat sys/timeb sys/utime
wchar.h wctype ctype search errno malloc uchar complex.h dshow dmo xinput mmdeviceapi msdmo roapi winstring restrictederrorinfo
imagehlp ddraw rtworkq rassapi activation appmodel processthreadsapi synchapi threadpoollegacyapiset combaseapi msacm vfw
compressapi credssp sspi schannel wsipx ws2spi ntddndis winioctl ntdddisk dde winuser winreg mprapi ras raserror lmcons'''.split()

HELP = r'''
#undef small
#undef min
#undef max
#undef interface
#include <type_traits>
template<class T, class = void> struct sized { static constexpr long long v = 0; };
template<class T> struct sized<T, std::enable_if_t<!std::is_void_v<T> && !std::is_function_v<T> && (sizeof(T) > 0)>> { static constexpr long long v = sizeof(T); };
template<class T, class... H> constexpr bool among = (std::is_same_v<T, H> || ...);
template<class T> constexpr bool strict = among<std::remove_cv_t<T>, HWND, HDC, HINSTANCE, HKEY, HMENU, HICON, HBRUSH, HBITMAP, HFONT, HRGN, HPEN, HPALETTE,
    HENHMETAFILE, HMETAFILE, HMONITOR, HACCEL, HHOOK, HDESK, HWINSTA, HKL, HRAWINPUT, HWINEVENTHOOK, SC_HANDLE, HIMAGELIST, HTREEITEM>;
template<class T> struct called { static constexpr long long shape = 0, wide = 0; };
template<class T> using bare = std::remove_cv_t<std::remove_pointer_t<T>>;
template<class... A> constexpr long long shapes() { long long n = 0, i = 1; ((n += i * (std::is_pointer_v<A> && !strict<A> ? sized<bare<A>>::v : 0), i += 3), ...); return n; }
template<class... A> constexpr long long wides() { long long n = 0; ((n += (!std::is_pointer_v<A> && sizeof(A) == 8) || std::is_floating_point_v<A>), ...); return n; }
template<class R, class... A> struct called<R (*)(A...)> { static constexpr long long shape = shapes<A...>(), wide = wides<A...>(); };
#if __SIZEOF_POINTER__ == 4
template<class R, class... A> struct called<R (__stdcall *)(A...)> { static constexpr long long shape = shapes<A...>(), wide = wides<A...>(); };
#endif
// Four numbers for each result and argument: its size, what it is, the size of what it points to, what that is.
// A reference is a pointer. What an interface pointer leads to is only a table, and the program's own matter.
template<class T> using plain = std::conditional_t<std::is_reference_v<T>, std::add_pointer_t<std::remove_reference_t<T>>, T>;
template<class T> struct isn_table { static constexpr bool v = true; };
template<class T> requires (sizeof(T) > 0) struct isn_table<T> { static constexpr bool v = !std::is_polymorphic_v<T>; };
template<class T> constexpr long long what() {
    long long n = 0;
    if constexpr (std::is_pointer_v<T> || std::is_null_pointer_v<T>) n |= 1;
    if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) n |= 2;
    if constexpr (std::is_class_v<T> || std::is_union_v<T>) n |= 4;
    if constexpr (strict<T>) n |= 8;
    if constexpr (std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>) n |= 16;
    if constexpr (std::is_floating_point_v<T>) n |= 32;
    if constexpr (std::is_const_v<std::remove_pointer_t<T>>) n |= 64;
    return n;
}
template<class T> constexpr long long size_of() { if constexpr (std::is_void_v<T>) return 0; else return sizeof(T); }
template<class T> constexpr long long to_size() { if constexpr (called<T>::shape || called<T>::wide) return called<T>::shape; else if constexpr (std::is_pointer_v<T>) return isn_table<bare<T>>::v ? sized<bare<T>>::v : 0; else return 0; }
template<class T> constexpr long long to_what() { if constexpr (called<T>::wide) return 1000; else if constexpr (std::is_pointer_v<T>) return what<bare<T>>(); else return 0; }
#define ONE(T) size_of<plain<T>>(), what<plain<T>>(), to_size<plain<T>>(), to_what<plain<T>>()
template<class T> struct facts;
template<int CC, class R, class... A> struct all { static constexpr long long n = 2 + 4 * (1 + sizeof...(A)); static constexpr long long v[n] = {(long long)sizeof...(A), CC}; };
template<int CC, class R, class... A> struct made { long long v[2 + 4 * (1 + sizeof...(A))]; constexpr made() : v{} {
    int i = 0; v[i++] = sizeof...(A); v[i++] = CC;
    auto one = [&](long long a, long long b, long long c, long long d) { v[i++] = a; v[i++] = b; v[i++] = c; v[i++] = d; };
    one(ONE(R)); (one(ONE(A)), ...); } };
template<class R, class... A> made<1, R, A...> of(R (*)(A...));
template<class R, class... A> made<2, R, A...> of(R (*)(A..., ...));
#if __SIZEOF_POINTER__ == 4
template<class R, class... A> made<0, R, A...> of(R (__stdcall *)(A...));
template<class R, class... A> made<3, R, A...> of(R (__fastcall *)(A...));
#endif
#define FACTS(N, F) extern const decltype(of(&F)) N = {};
#define FIELD(N, S, M) extern const long long N[] = {(long long)offsetof(S, M), (long long)sizeof(((S *)0)->M)};
#define SIZE(N, S) extern const long long N[] = {(long long)sizeof(S), (long long)alignof(S)};
#define VALUE(N, V) extern const long long N[] = {(long long)(V)};
'''


C_LIBRARIES = re.compile(r'^(msvcrt|msvcrt[24]0|crtdll|msvcr\d+|ucrtbase|vcruntime\d*(_1)?|msvcp.*|concrt.*|vccorlib.*)\.dll$')


def headers(out):
    """The headers that the compiler has and can read after the ones before them."""
    kept = os.path.join(out, 'headers.txt')
    names = [h if h.endswith('.h') else h + '.h' for h in dict.fromkeys(HEADERS)]
    key = ' '.join(names)
    if os.path.exists(kept):
        first, rest = open(kept).read().split('\n', 1)
        if first == key:
            return rest.split()
    good = ['stddef.h', 'initguid.h']
    at = os.path.join(out, 'try.cpp')

    def take(some):
        # Many at once, and half of them where that fails: nearly all can be read.
        with open(at, 'w') as f:
            f.write(''.join('#include <%s>\n' % h for h in good + some))
        runs = [subprocess.Popen([COMPILERS[b], *FLAGS, '-fsyntax-only', at], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) for b in (32, 64)]
        if not any([r.wait() for r in runs]):
            good.extend(some)
        elif len(some) == 1:
            print('without <%s>' % some[0])
        else:
            take(some[:len(some) // 2])
            take(some[len(some) // 2:])
    take(names)
    with open(kept, 'w') as f:
        f.write(key + '\n' + '\n'.join(good) + '\n')
    return good


def compiled(out, name, entries, bits):
    """The numbers of each entry, a (symbol, line of C++) pair; without those that the compiler doesn't know."""
    head = ''.join('#include <%s>\n' % h for h in headers(out)) + HELP
    entries, at = dict(entries), os.path.join(out, '%s%d.cpp' % (name, bits))
    start = head.count('\n') + 1
    # What these headers lack is kept, since the compiler takes minutes to say so.
    kept = os.path.join(out, 'lacking%d.txt' % bits)
    lacking = set(open(kept).read().split('\n')) if os.path.exists(kept) and os.path.getmtime(kept) > os.path.getmtime(os.path.join(out, 'headers.txt')) else set()
    bare = lambda text: re.sub(r'\be\d+\b', '', text)
    # A name that the headers don't have anywhere is left out here. The compiler would look through all of their names for one that is
    # spelled like it, for each: that took it a quarter of an hour.
    with open(at, 'w') as f:
        f.write(head)
    run = subprocess.run([COMPILERS[bits], *FLAGS, '-E', '-P', '-dD', at], capture_output=True, text=True, errors='replace')
    if run.returncode:
        sys.exit('FAIL: the preprocessor: ' + run.stderr[:3000])
    there = set(re.findall(r'[A-Za-z_]\w*', run.stdout))
    entries = {e: text for e, text in entries.items() if bare(text) not in lacking and there.issuperset(re.findall(r'[A-Za-z_]\w*', bare(text)))}
    for _ in range(12):
        order = list(entries)
        with open(at, 'w') as f:
            f.write(head + ''.join(entries[s] + '\n' for s in order))
        run = subprocess.run([COMPILERS[bits], *FLAGS, '-S', at, '-o', at[:-3] + 's'], capture_output=True, text=True)
        if run.returncode == 0:
            break
        # Either the error itself or a note under it names the line of an entry.
        bad = {int(n) for n in re.findall(re.escape(at) + r':(\d+):\d+: +(?:error|required|  required)', run.stderr)}
        bad |= {int(n) for n in re.findall(re.escape(os.path.basename(at)) + r':(\d+):', run.stderr)}
        bad = {n - start for n in bad if n >= start}
        if not bad:
            sys.exit('FAIL: the compiler: ' + run.stderr[:3000])
        for n in bad:
            lacking.add(bare(entries.pop(order[n])))
        with open(kept, 'w') as f:
            f.write('\n'.join(sorted(lacking)))
    else:
        sys.exit('FAIL: the compiler never agreed')
    values, symbol = {}, None
    for line in open(at[:-3] + 's'):
        m = re.match(r'_{0,2}(e\d+):', line)
        if m:
            symbol = m.group(1)
            values[symbol] = b''
        elif symbol:
            m = re.match(r'\s+\.(quad|long|space|word|byte)\s+(-?\d+)', line)
            if m and m.group(1) == 'space':
                values[symbol] += b'\0' * int(m.group(2))
            elif m:
                size = {'quad': 8, 'long': 4, 'word': 2, 'byte': 1}[m.group(1)]
                values[symbol] += (int(m.group(2)) & (1 << 8 * size) - 1).to_bytes(size, 'little')
            elif not line.startswith('\t.align') and re.match(r'\s*\.(globl|section|text|data)', line):
                symbol = None
    return {s: [int.from_bytes(v[i:i + 8], 'little', signed=True) for i in range(0, len(v), 8)] for s, v in values.items() if s in entries}


def known():
    """The lines of `known`: SORT NAME REASON."""
    found = {}
    for line in open(os.path.join(HERE, 'known')):
        words = line.split('#')[0].split(None, 2)
        if words:
            found[words[0], words[1]] = words[2].strip() if len(words) > 2 else ''
    return found


def main():
    out, only = sys.argv[1], sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    found, exports, structures, narrow, messages = tables.main()
    excused, used, problems = known(), set(), list(narrow.problems)
    # Those that take the raw slots.
    for module in ('narrow_own', 'narrow_cxx'):
        names = set(re.findall(r'^pub fn (\w+)<S: Sys>\(s: &S, _?at: u64\) -> Answer', open(os.path.join(tables.ROOT, 'runtime/src', module + '.rt')).read(), re.M))
        narrow.own.update((dll, n) for dll in found for n in names if n in found[dll])

    def excuse(sort, name):
        if (sort, name) in excused:
            used.add((sort, name))
            return True
        return False

    # What to ask the compilers.
    entries, meaning = [], []

    def ask(text, about):
        entries.append(('e%d' % len(entries), text % ('e%d' % len(entries))))
        meaning.append(about)

    for s in structures.all.values():
        c = excused.get(('named', s.name))
        if c is not None:
            used.add(('named', s.name))
        c = c or s.name
        if excuse('own', s.name) or excuse('absent', s.name):
            continue
        if all(kind.partition('*')[0] in tables.SIZES and tables.SIZES[kind.partition('*')[0]][0] == tables.SIZES[kind.partition('*')[0]][1] for _, kind in s.fields) and not excuse('same', s.name):
            problems.append('%s is the same in both and needs no line' % s.name)
        ask('SIZE(%%s, %s)' % c, ('size', s.name))
        for field, _ in s.fields:
            if not excuse('field', s.name + '.' + field):
                ask('FIELD(%%s, %s, %s)' % (c, field), ('field', s.name, field))
    for _, _, name, number, _ in messages.messages:
        ask('VALUE(%%s, %s)' % name, ('message', name, number))
    for _, name, code, _, _ in messages.notifications:
        ask('VALUE(%%s, %s)' % name, ('message', name, code))
    functions = [r for dll in found if not only or dll in only for r in found[dll].values() if not r.guest]
    for r in functions:
        if re.match(r'[A-Za-z_]\w*$', r.name):
            ask('FACTS(%%s, %s)' % r.name, ('function', r))
    values = {bits: compiled(out, 'facts', entries, bits) for bits in (32, 64)}

    # Structures and numbers.
    checked = {'size': 0, 'field': 0, 'message': 0, 'function': 0}
    for i, about in enumerate(meaning):
        got = {bits: values[bits].get('e%d' % i) for bits in (32, 64)}
        if about[0] == 'function':
            continue
        missing = [b for b in got if not got[b]]
        name = '.'.join(str(a) for a in about[1:] if not isinstance(a, int))
        if missing:
            if not excuse('absent', name):
                problems.append('%s: the headers have no such %s' % (name, about[0]))
            continue
        checked[about[0]] += 1
        if about[0] == 'message':
            if got[32][0] & 0xFFFFFFFF != about[2] & 0xFFFFFFFF and not excuse('message', name):
                problems.append('%s is not %d but %d' % (about[1], about[2], got[32][0]))
            continue
        for bits in (32, 64):
            size, align, places = structures.layout(about[1], bits)
            mine = size if about[0] == 'size' else next((a, n) for f, a, n in places if f == about[2])
            theirs = got[bits][0] if about[0] == 'size' else tuple(got[bits])
            # The headers may have only one member of a union, which can be shorter.
            if about[0] == 'field' and dict(structures.all[about[1]].fields)[about[2]].startswith('union:'):
                mine, theirs = mine[0], theirs[0]
            if mine != theirs and not excuse('layout', name):
                problems.append('%s: in %d-bit Windows the table gives %s, the compiler %s' % (name, bits, mine, theirs))

    # Functions.
    undecided, rough = [], []
    for r in functions:
        key = (r.dll, r.name)
        said = narrow.said.get(key)
        wide = [a for a in r.arguments + [r.result] if a in ('u64', 'i64')]
        # A message, whose number says what the two after it are, as in tools/narrow.py.
        given = r.arguments
        message = any(given[i:i + 3] == ['u32', 'u64', 'i64'] and given[i - 1] in ('handle', 'i32', 'u32') and 'handle' in given[:i] for i in range(1, len(given) - 2))
        if wide and not message and not said and key not in narrow.wide and key not in narrow.own and key not in narrow.only64:
            undecided.append(r)
        if key in narrow.wide and not wide:
            problems.append('%s.%s: `size` for a row without u64 or i64' % key)
    asked = {about[1]: i for i, about in enumerate(meaning) if about[0] == 'function'}
    for r, i in asked.items():
        a, b = values[32].get('e%d' % i), values[64].get('e%d' % i)
        key = (r.dll, r.name)
        if key in narrow.only64 or key in narrow.own:
            continue
        if not a or not b:
            rough.append(r)
            continue
        checked['function'] += 1
        name = '%s %s' % key

        def say(text):
            at = re.match(r'argument (\d+)', text)
            if not excuse('function', r.name) and not (at and excuse('function', r.name + '.' + at.group(1))):
                problems.append('%s: %s' % (name, text))

        if a[0] != len(r.arguments):
            say('the row has %d arguments, the compiler counts %d' % (len(r.arguments), a[0]))
            continue
        cdecl = C_LIBRARIES.match(r.dll) and key not in narrow.special or r.dll in narrow.whole or key in narrow.cdecl
        if (a[1] in (1, 2)) != bool(cdecl) and a[1] != 3:
            say('it is %s' % ('cdecl' if a[1] in (1, 2) else 'not cdecl'))
        result, arguments = narrow.said.get(key, (r.result, r.arguments, ''))[:2]
        explicit, special = key in narrow.said, key in narrow.shared
        for n, (kind, row) in enumerate(zip([result] + list(arguments), [r.result] + r.arguments)):
            size32, what, to32, to = a[2 + 4 * n:6 + 4 * n]
            size64, _, to64, _ = b[2 + 4 * n:6 + 4 * n]
            at = 'the result' if n == 0 else 'argument %d' % (n - 1)
            if kind in ('u64', 'i64') and not explicit:
                kind = 'size'
            if n == 0 and (kind == 'void' or size32 == 0):
                continue
            if what & 4 and not kind.startswith('by:') and kind not in ('two', 'u64', 'i64') and size32 != 4:
                say('%s is a structure by value of %d bytes' % (at, size32))
                continue
            if kind == 'two':
                mine = 8, 8
            elif kind.startswith('sizeof:'):
                mine = (4, 4) if size64 == 4 else (4, 8)
            elif kind.startswith('by:'):
                mine = structures.layout(kind[3:], 32)[0], structures.layout(kind[3:], 64)[0]
            elif ':' in kind:
                mine = 4, 8
            else:
                mine = tables.SIZES[kind]
            # A row may have a whole word for a smaller number, whose function looks at its part alone.
            if size32 == size64 <= 4 and kind in ('ptr', 'size', 'long'):
                continue
            if mine != (size32, size64) and max(mine[0], size32, mine[1], size64) > 4:
                say('%s has %d and %d bytes, not %d and %d' % (at, size32, size64, *mine))
                continue
            if what & 8 and not kind.startswith('handle') and not special and n and kind != 'size':
                say('%s is a handle' % at)
            # What a stub gets it doesn't look at.
            if not what & 1 or special or what & 8 or r.stub:
                continue
            if what & 16:
                if (to32 != to64 or to == 1000) and not kind.startswith('cb:'):
                    say('%s is a callback that takes something that differs' % at)
            elif kind.startswith(('in:', 'out:', 'io:')):
                base = re.match(r'\w+:(\w+)', kind).group(1)
                sizes = tuple(structures.layout(base, bits)[0] for bits in (32, 64))
                if to32 and sizes != (to32, to64):
                    say('%s points to %d and %d bytes, not %d and %d' % (at, to32, to64, *sizes))
                if what & 64 and kind.startswith(('out', 'io')):
                    say('%s points to something constant' % at)
            elif to32 != to64 and to32 and to64 and not explicit and n:
                say('%s points to %d and %d bytes' % (at, to32, to64))
    print('structures: %d, with %d of their fields; messages: %d; functions: %d of %d' % (checked['size'], checked['field'], checked['message'], checked['function'], len(functions)))
    print('functions with u64 or i64 and no decision: %d' % len(undecided))
    with open(os.path.join(out, 'undecided.txt'), 'w') as f:
        f.write(''.join('%s %s %s(%s)\n' % (r.dll, r.name, r.result, ','.join(r.arguments)) for r in undecided))
    with open(os.path.join(out, 'unknown.txt'), 'w') as f:
        f.write(''.join('%s %s %s(%s)\n' % (r.dll, r.name, r.result, ','.join(r.arguments)) for r in rough))
    print('functions that the headers lack: %d, in %s' % (len(rough), os.path.join(out, 'unknown.txt')))
    if not only:
        problems += ['known: %s %s excuses nothing' % k for k in excused if k not in used]
    for p in problems:
        print('FAIL: ' + p)
    if undecided:
        print('FAIL: see ' + os.path.join(out, 'undecided.txt'))
    sys.exit(1 if problems or undecided else 0)


main()
