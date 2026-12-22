# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tables.py TABLES OUT.cpp [NAMES [BITS]]: a Windows program that compares the interfaces of the bridge, as tables.cpp wrote them, with
# what the headers of the compiler say of each: its IID, and of each method its place in the vtable and its arguments.
# The headers are only compiled against. An interface that they don't have is counted, and named.
#
# A method that Mast gives a number at its end, such as CreateBitmap_1, is one of several of the same name.
import re, sys

headers = ['windows.h', 'initguid.h', 'wincodec.h', 'dwrite_3.h', 'd2d1_3.h', 'd2d1svg.h', 'd2d1effectauthor.h', 'dxgi1_2.h']
interfaces = []
for line in open(sys.argv[1]):
    word = line.split()
    if word[0] == 'interface': interfaces.append((word[1], word[2], []))
    # This handle is a number in the headers.
    if word[0] == 'method': interfaces[-1][2].append((word[1], int(word[2]), word[3].replace('k', 'Z') if word[1] == 'CreateDecoderFromFileHandle' else word[3]))

bits = int(sys.argv[4]) if len(sys.argv) > 4 else 64
# Mast's types as a list of arguments, without the object, and as the text that the program makes of the headers' types.
# Whatever is described in braces goes by a pointer.
def parts(types): return re.findall(r's\d+;|[FD]\d|.', re.sub(r'\{[^}]*\}|[SW]', 'p', types))
# Whatever has 64 bits without being a double goes the same way.
def plain(p):
    alike = {'o': 'p', 'O': 'p', 'Q': 'p', 'q': 'p', 'c': 'p', 'k': 'p', 'i': 'I', 'h': 'H', 'b': 'B'}
    # In 32-bit programs a structure's words and a number of 64 bits are apart from pointers.
    if bits == 32: return (alike | {'z': 'I', 'Z': 'I', 'l': 'L', 'F2': 's8;'}).get(p, p)
    return (alike | {'z': 'p', 'Z': 'p', 'l': 'p', 'L': 'p', 'F2': 'p', 's8;': 'p'}).get(p, p)
# Names that the headers spell in another way than the documentation.
spelled = {'DoesSupportChromakey': 'DoesSupportChromaKey'}

# Where the headers have two of a name with arguments that go alike, and only one of them is in the table.
exact = {('IDWriteFont3', 'IsColorFont'): '(BOOL (STDMETHODCALLTYPE I::*)())', ('ID2D1DeviceContext', 'DrawImage'): '(void (STDMETHODCALLTYPE I::*)(ID2D1Image *, const D2D1_POINT_2F *, const D2D1_RECT_F *, D2D1_INTERPOLATION_MODE, D2D1_COMPOSITE_MODE))'}

out = ['#define COBJMACROS_NOT', '#define _WIN32_WINNT 0x0A00', '#define NTDDI_VERSION 0x0A000006']
out += ['#include <%s>' % h for h in headers]
out += [r'''
#include <stdio.h>
#include <string.h>
#include <string>
#include <type_traits>
#include <new>
static int wrong, checked, absent, unsure;
template <class T> std::string letter() {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_void_v<U>) return "v";
    else if constexpr (std::is_pointer_v<U> || std::is_reference_v<U>) return "p";
    else if constexpr (std::is_enum_v<U>) return "I";
    else if constexpr (std::is_same_v<U, float>) return "f";
    else if constexpr (std::is_same_v<U, double>) return "d";
    else if constexpr (std::is_same_v<U, LARGE_INTEGER> || std::is_same_v<U, ULARGE_INTEGER>) return sizeof(void *) == 4 ? "L" : "p";
    else if constexpr (std::is_integral_v<U>) return sizeof(U) == 1 ? "B" : sizeof(U) == 2 ? "H" : sizeof(U) == 4 ? "I" : sizeof(void *) == 4 ? "L" : "p";
    else if constexpr (sizeof(U) == 8 && sizeof(void *) == 8) return "p";
    else return "s" + std::to_string(sizeof(U)) + ";";
}
struct Found { long slot; std::string types; };
template <class M, class R, class... A> Found found(M m) {
    long long bits[2] = {};
    memcpy(bits, &m, sizeof m);
    Found f;
    f.slot = bits[0] & 1 ? (long)((size_t)bits[0] / sizeof(void *)) : -1;
    f.types = letter<R>() + "p";
    ((f.types += letter<A>()), ...);
    return f;
}
// One that gives a structure gives it where its second argument says.
template <class R, class... A> std::string outward() { std::string s = "pp" "p"; ((s += letter<A>()), ...); return s; }
// What fits a method: one of several of its name, of which two can have arguments that go alike.
static int fits;
static bool right;
static std::string seen;
static void compare(const char *, const char *, long slot, const char *types, const Found &f, const std::string &other) {
    fits++;
    if (f.slot == slot && (f.types == types || other == types)) right = true;
    seen = "place " + std::to_string(f.slot) + " and types " + f.types;
}
static void judge(const char *type, const char *method, long slot, const char *types) {
    if (!fits) { unsure++; printf("%s::%s isn't in the headers with the types %s\n", type, method, types); }
    else if (checked++; !right) { wrong++; printf("%s::%s: place %ld and types %s, but the headers have %s\n", type, method, slot, types, seen.c_str()); }
    fits = 0;
    right = false;
}
template <class I> static GUID id() { return __uuidof(I); }
// One that the headers have without its IID.
template <> GUID id<ID2D1HwndRenderTarget>() { return GUID{}; }
template <class I> static void identity(const char *name, const char *iid) {
    GUID g = id<I>();
    char t[40];
    sprintf(t, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    if (g == GUID{}) printf("the headers have no IID for %s\n", name);
    else if (strcmp(t, iid)) { wrong++; printf("%s is %s, but the headers have %s\n", name, iid, t); }
}
''']
body = []
known = set(re.findall(r'\b(I[A-Z]\w+)\b', open(sys.argv[3]).read())) if len(sys.argv) > 3 else None
number = 0
# The headers' ID2D1Properties has templates of the same names, of which no pattern picks one: draw.cpp calls each.
templates = 0
for name, iid, methods in interfaces:
    if known is not None and name not in known:
        body.append('absent++; printf("the headers have no %s\\n");' % name)
        continue
    number += 1
    out.append('namespace { template <class I> struct T%d {' % number)
    calls = []
    # What it inherits is compared where it is declared: a method of the same name hides it here.
    inherited = max([len(m) for n, _, m in interfaces if n != name and len(m) < len(methods) and methods[:len(m)] == m and (known is None or n in known)] + [3 if methods[0][0] == 'QueryInterface' else 0])
    # One that adds nothing to what it inherits, or that inherits from one that the bridge doesn't name.
    alike = len(methods) if any(m == methods for n, _, m in interfaces[:[i[0] for i in interfaces].index(name)]) else 0
    for method, slot, types in methods:
        if slot < alike: continue
        # QueryInterface has a second one of the compiler's own, and the three are in every table alike.
        if slot < inherited: continue
        if name == 'ID2D1Properties':
            templates += 1
            continue
        base = re.sub(r'_\d+$', '', method)
        base = spelled.get(base, base)
        p = parts(types)
        result, arguments = p[0], p[2:]
        text = ''.join(plain(x) for x in p)
        # The arguments as a pattern, which picks one of several methods with a name.
        def pattern(args): return ', '.join('A%d' % i + (' *' if a in 'poOQck' else ' &' if a == 'q' else '') for i, a in enumerate(args))
        def names(args): return ', '.join('A%d' % i + (' *' if a in 'poOQck' else ' &' if a == 'q' else '') for i, a in enumerate(args))
        k = 'm%d' % slot
        given = exact.get((name, base), '')
        for tail in ('', ' const'):
            heads = ''.join(', class A%d' % i for i in range(len(arguments)))
            out.append('  template <class R%s> static void %s(R (STDMETHODCALLTYPE I::*m)(%s)%s, int) { compare("%s", "%s", %d, "%s", found<decltype(m), R%s>(m), std::string()); }'
                % (heads, k, pattern(arguments), tail, name, method, slot, text, ''.join(', ' + x for x in names(arguments).split(', ') if x)))
            if result == 'p' and arguments and arguments[0] == 'p':
                rest = arguments[1:]
                heads = ''.join(', class A%d' % i for i in range(len(rest)))
                out.append('  template <class R%s> static void %sr(R (STDMETHODCALLTYPE I::*m)(%s)%s, int) { compare("%s", "%s", %d, "%s", found<decltype(m), R%s>(m), std::is_class_v<R> ? outward<R%s>() : std::string()); }'
                    % (heads, k, pattern(rest), tail, name, method, slot, text, ''.join(', ' + x for x in names(rest).split(', ') if x), ''.join(', ' + x for x in names(rest).split(', ') if x)))
        tries = [k] + ([k + 'r'] if result == 'p' and arguments and arguments[0] == 'p' else [])
        test = ''
        # Some of the headers tell methods of one name apart by what follows the name.
        for b in dict.fromkeys([base, base + '_', base + '__', method]):
            test += ' else '.join('if constexpr (requires { %s(%s&J::%s, 0); }) %s(%s&J::%s, 0);' % (t, given, b, t, given, b) for t in tries) + ' '
        test += 'judge("%s", "%s", %d, "%s");' % (name, method, slot, text)
        calls.append('    [&]<class J>(J *) { %s }((I *)nullptr);' % test)
    out.append('  static void all() {')
    out += calls
    out.append('  } }; }')
    body.append('identity<%s>("%s", "%s"); T%d<%s>::all();' % (name, name, iid, number, name))
out.append('int main() {')
out += ['  ' + b for b in body]
out.append('  printf("tables: %d methods compared, %d differ, %d not found, %d interfaces not in the headers\\n", checked, wrong, unsure, absent);')
out.append('  return wrong || unsure ? 1 : 0;')
out.append('}')
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
