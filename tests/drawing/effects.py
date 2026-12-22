# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# effects.py EFFECTS.cpp FOLDER: whether each effect of Direct2D's in the bridge has the CLSID that the compiler knows by
# its name. Those that its headers haven't are listed.
import re, subprocess, sys
table = re.findall(r'guid_of\("([0-9A-F-]{36})"\), "([^"]+)", "', open(sys.argv[1]).read())
# As the symbols spell what the effects are called.
def symbol(n):
    n = n.replace(' Lighting', '').replace('DPI', 'Dpi').replace('RGB', 'Rgb').replace(' and ', ' ')
    return ''.join(w[0].upper() + w[1:] for w in re.split('[ -]', n))
if len(table) < 40: sys.exit('only %d effects found in the table' % len(table))
def build(names):
    text = '#define INITGUID\n#include <windows.h>\n#include <d2d1_3.h>\n#include <d2d1effects_2.h>\n#include <stdio.h>\nstatic bool is(const char *n, const GUID &g, const char *w) { char t[40]; snprintf(t, 40, "%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]); if (strcmp(t, w)) printf("%s is %s, not %s\\n", n, t, w); return !strcmp(t, w); }\nint main() { int wrong = 0;\n'
    text += ''.join('wrong += !is("%s", CLSID_D2D1%s, "%s");\n' % (n, symbol(n), i) for i, n in names)
    text += 'printf("effects: %d compared, %%d wrong\\n", wrong); return wrong != 0; }\n' % len(names)
    open(sys.argv[2] + '/effects.cpp', 'w').write(text)
    return subprocess.run(['x86_64-w64-mingw32-g++', '-std=c++20', '-static', '-fmax-errors=0', sys.argv[2] + '/effects.cpp', '-o', sys.argv[2] + '/effects.exe', '-luuid'], capture_output=True, text=True).stderr
missing = set(re.findall(r"'CLSID_D2D1(\w+)' was not declared", build(table)))
if missing: print('the headers have no CLSID for', ', '.join(sorted(missing)))
left = build([(i, n) for i, n in table if symbol(n) not in missing])
if left: sys.exit(left)
