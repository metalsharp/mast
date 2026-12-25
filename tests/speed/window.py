#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""tests/speed/window.py FRAMEWORK [ROUNDS] [PATH...]: how long a window takes in Mast, and what memory it holds while idle.

One program for each way to draw, the triangles of the engines' own tests with stamps added, and `window`, which only paints. The clock
starts before the program is started. `main`: its own code runs, with the DLLs that it imports loaded. `window`: its window is shown.
`present`: the first Present, SwapBuffers or painting has returned; the triangles have read the picture back by then, so it is drawn.
Memory is the footprint, as Activity Monitor has it, of all processes of the runtime, 3 seconds after the last of 120 frames, and again
2 seconds after the program ended. OTHER=PROGRAM names a Wine that gets the same programs, with its wineserver beside it.
Windows open while it runs. Nothing else of either runtime may run."""
import ctypes, os, re, signal, statistics, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build/tests/window')
STAMP = r'''
#include <windows.h>
#include <cstring>
#include <cstdlib>
static void stamp(const char *what) { char t[64]; wsprintfA(t, "@%s\n", what); DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &n, nullptr); }
static void rest() {
    stamp("idle");
    for (DWORD end = GetTickCount() + atoi(__argv[2]); (int)(end - GetTickCount()) > 0; Sleep(20)) { MSG m; while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { DispatchMessageA(&m); } }
}
'''
WINDOW = r'''
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m != WM_PAINT) return DefWindowProcA(w, m, a, b);
    PAINTSTRUCT p; HDC d = BeginPaint(w, &p); RECT r; GetClientRect(w, &r);
    HBRUSH h = CreateSolidBrush(RGB(0, 90, 160)); FillRect(d, &r, h); DeleteObject(h); TextOutA(d, 20, 20, "A window", 8); EndPaint(w, &p); GdiFlush();
    static bool once; if (!once) { once = true; stamp("present"); }
    return 0;
}
int main() {
    stamp("main");
    WNDCLASSA k{}; k.lpfnWndProc = proc; k.lpszClassName = "w"; k.hCursor = LoadCursorA(nullptr, (LPCSTR)IDC_ARROW); RegisterClassA(&k);
    HWND w = CreateWindowA("w", "Window", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 656, 519, nullptr, nullptr, nullptr, nullptr);
    ShowWindow(w, SW_SHOW); stamp("window"); UpdateWindow(w);
    rest(); DestroyWindow(w); return 0;
}
'''
# Name, source, libraries, what chooses it in Mast and in Wine, and what is loaded then.
PATHS = [
    ('Plain window', None, '-lgdi32', None, None),
    ('Direct3D 9, Mullion', 'mullion/mast-tests/d3d9.cpp', '-ld3d9', None, 'dxmt'),
    ('Direct3D 11, Mullion', 'mullion/mast-tests/d3d11.cpp', '-ld3d11', None, 'dxmt'),
    ('Direct3D 12, Mullion', 'mullion/mast-tests/d3d12.cpp', '-ld3d12 -ldxgi', None, 'dxmt'),
    ('Direct3D 11, DXVK', 'mullion/mast-tests/d3d11.cpp', '-ld3d11', 'DXVK,MetalVulkan', 'vkd3d'),
    ('Direct3D 12, VKD3D', 'mullion/mast-tests/d3d12.cpp', '-ld3d12 -ldxgi', 'DXVK,MetalVulkan', 'vkd3d'),
    ('Vulkan', 'metalvulkan/mast-tests/vulkan.cpp', None, None, None),
    ('OpenGL', 'winemetalgl/mast-tests/gl.cpp', '-lglu32 -lopengl32 -lgdi32', None, None)]


def once(text, old, new):
    if text.count(old) != 1: sys.exit('%d times: %s' % (text.count(old), old))
    return text.replace(old, new)


def build(source, libraries):
    """The program with stamps, from copies: the engines' sources stay as they are."""
    folder = os.path.join(OUT, 'programs'); os.makedirs(folder, exist_ok=True)
    name = 'window' if not source else re.sub(r'\W', '-', source.split('/')[-1][:-4])
    cpp, exe, more = os.path.join(folder, name + '.cpp'), os.path.join(folder, name + '.exe'), []
    if not source: text = STAMP + WINDOW
    else:
        there = os.path.dirname(os.path.join(ROOT, 'src', source))
        text = open(os.path.join(ROOT, 'src', source)).read()
        text = re.sub(r'(int\s+main\(int argc, char \*\*argv\) \{)', r'\1 stamp("main"); argc = 2;', text, count=1)
        after = lambda n: ' if (%s == 0) stamp("present"); if (%s == 119) rest();' % (n, n)
        shared = {'mullion': 'test.h', 'winemetalgl': 'window.h'}.get(source.split('/')[0])
        if shared:
            h = open(os.path.join(there, shared)).read()
            h = once(h, 'ShowWindow(window, SW_SHOW);', 'ShowWindow(window, SW_SHOW); stamp("window");')
            if shared == 'test.h': h = once(h, '    draw(frame++);', '  { draw(frame);' + after('frame') + ' frame++; }')
            else: h = once(h, '        done++;', '       ' + after('done') + ' done++;')
            open(os.path.join(folder, shared), 'w').write(h)
        else:
            text = once(text, 'ShowWindow(window, SW_SHOW);', 'ShowWindow(window, SW_SHOW); stamp("window");')
            text = once(text, '\t\tframe++;\n', '\t\t' + after('frame') + ' frame++;\n')
            more = ['-isystem', os.path.join(there, '../build/mast-sources/MoltenVK/External/Vulkan-Headers/include'), os.path.join(there, 'build/libvulkan-1.a')]
        more += ['-I', folder, '-I', there]
        text = STAMP + text
    open(cpp, 'w').write(text)
    subprocess.run(['x86_64-w64-mingw32-g++', '-std=c++20', '-O2', '-w', '-static', '-s', '-D_WIN32_WINNT=0x0A00', cpp, '-o', exe] + more + (libraries or '').split(), check=True)
    return exe


libc = ctypes.CDLL('/usr/lib/libproc.dylib')


def ours(places):
    """The processes whose program is in one of the folders: number, name, footprint in bytes."""
    found = []
    room = (ctypes.c_int * 8192)()
    for pid in room[:libc.proc_listallpids(room, ctypes.sizeof(room))]:
        path = ctypes.create_string_buffer(4096)
        if pid <= 0 or libc.proc_pidpath(pid, path, 4096) <= 0: continue
        where = path.value.decode(errors='replace')
        if not any(where.startswith(p) for p in places): continue
        # RUSAGE_INFO_V4, whose ri_phys_footprint is the eighth number after the UUID.
        use = (ctypes.c_uint64 * 64)()
        if libc.proc_pid_rusage(pid, 4, ctypes.byref(use)) == 0: found.append((pid, os.path.basename(where), use[2 + 7]))
    return found


def total(found): return sum(f for _, _, f in found) / 1048576


def start(command, env, rest, places, want=None):
    # As arguments: Mast gives a program none of the Mac's variables.
    command = command + ['120', str(rest)]
    begin = time.monotonic()
    # One that never ends isn't waited for.
    p = subprocess.Popen(['perl', '-e', 'alarm shift; exec @ARGV', '60'] + command, env=env, cwd=os.path.join(OUT, 'programs'), stdout=subprocess.PIPE, stderr=open(os.path.join(OUT, 'errors.txt'), 'w'), stdin=subprocess.DEVNULL)
    seen, lines = {}, []
    for line in p.stdout:
        now = time.monotonic() - begin
        line = line.decode(errors='replace').strip()
        if not line.startswith('@'): lines.append(line); continue
        seen[line[1:]] = now * 1000
        if line == '@idle' and rest:
            time.sleep(3)
            idle = ours(places)
            seen['memory'], seen['who'] = total(idle), idle
            if want: seen['loaded'] = want([i[0] for i in idle])
    code = p.wait()
    seen['code'], seen['lines'] = code, lines
    if code or 'present' not in seen: print('  FAILED (%s): %s %s' % (code, ' | '.join(lines)[-300:], open(os.path.join(OUT, 'errors.txt')).read()[-400:]))
    return seen


def loaded(pids):
    if not pids: return []
    text = subprocess.run(['lsof', '-w', '-a', '-p', ','.join(map(str, pids)), '-d', 'txt', '-Fn'], capture_output=True, text=True).stdout
    names = {l.split('/')[-1] for l in text.split('\n')}
    return sorted(n for n in names if re.search(r'mullion|winemetal|dxvk|vkd3d|d3d\d|dxgi|MoltenVK|metalvulkan|metalgl|opengl32|vulkan', n, re.I))


def main():
    if len(sys.argv) < 2: sys.exit(__doc__)
    framework, rounds = os.path.realpath(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 5
    only, other = sys.argv[3:], os.environ.get('OTHER')
    os.makedirs(OUT, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MAST_', 'MTL_', 'OTHER'))}
    mast = dict(env, MAST_CHOICES='none', MAST_LOGS='none', MAST_AUDIO='null', MAST_CONTAINERS=OUT + '/containers', MAST_BUNDLES=OUT + '/apps', MAST_AGENTS=OUT + '/agents',
                MAST_TRANSLATIONS=OUT + '/translations', MAST_CACHES=OUT + '/caches')
    for f in ('containers', 'apps', 'agents', 'translations', 'caches'): os.makedirs(os.path.join(OUT, f), exist_ok=True)
    sides = [('Mast', [framework + '/'], lambda exe, choice: ([framework + '/Helpers/mast', 'run', exe], dict(mast, **({'MAST_BRIDGES': choice} if choice else {}))), None)]
    if other:
        app = os.path.dirname(os.path.dirname(os.path.realpath(other))) + '/'
        server = os.path.join(os.path.dirname(other), 'wineserver')
        sides.append(('Wine', [app], lambda exe, choice: ([other, exe], dict(env, **({'GRAPHICS_BACKEND': choice} if choice else {}))), server))

    def quiet(side):
        """Until nothing of this side runs any more."""
        _, places, _, server = side
        if server: subprocess.run([server, '-k'], env=env, stderr=subprocess.DEVNULL)
        # Mast's helper that keeps what was translated waits 45 seconds after a start, and then ends by itself.
        for _ in range(1200):
            if not ours(places): return
            time.sleep(0.1)
        sys.exit('still running: %s' % ours(places))

    for side in sides:
        if ours(side[1]): sys.exit('already running: %s' % ours(side[1]))
    results = {}
    for name, source, libraries, choice, others in PATHS:
        if only and not any(o.lower() in name.lower() for o in only): continue
        exe = build(source, libraries)
        for side in sides:
            command, with_ = side[2](exe, choice if side[0] == 'Mast' else others)
            # Two that don't count: what is translated, compiled and kept once is there afterwards.
            for _ in range(2): start(command, with_, 0, side[1]); quiet(side)
            all_ = []
            for r in range(rounds): all_.append(start(command, with_, 0, side[1])); quiet(side)
            held = []
            for r in range(3):
                held.append(start(command, with_, 5000, side[1], loaded))
                time.sleep(2)
                held[-1]['after'], held[-1]['stay'] = total(ours(side[1])), ours(side[1])
                quiet(side)
            warm = []
            if side[3]:
                # With its server and services there already, as while another program is open.
                subprocess.run([side[3], '-p'], env=env)
                start(command, with_, 0, side[1])
                for r in range(rounds): warm.append(start(command, with_, 0, side[1]))
                quiet(side)
            get = lambda rows, k: [x[k] for x in rows if k in x]
            row = {k: statistics.median(get(all_, k)) if get(all_, k) else None for k in ('main', 'window', 'present')}
            row['spread'] = (min(get(all_, 'present'), default=0), max(get(all_, 'present'), default=0))
            row['warm'] = {k: statistics.median(get(warm, k)) for k in ('main', 'window', 'present')} if get(warm, 'present') else None
            row['memory'] = statistics.median(get(held, 'memory')) if get(held, 'memory') else None
            row['after'] = statistics.median(get(held, 'after'))
            results[name, side[0]] = row
            ms = lambda v: '   missing' if v is None else '%7.0f ms' % v
            print('%-22s %-5s main %s  window %s  present %s (%.0f to %.0f)  idle %s  2 s after the end %.0f MB' % (name, side[0], ms(row['main']), ms(row['window']), ms(row['present']),
                  *row['spread'], 'missing' if row['memory'] is None else '%.0f MB' % row['memory'], row['after']))
            if row['warm']: print('%-28s with its server running: main %s  window %s  present %s' % ('', *(ms(row['warm'][k]) for k in ('main', 'window', 'present'))))
            print('%-28s %s' % ('', ', '.join('%s %.0f' % (n, f / 1048576) for _, n, f in held[-1].get('who', []))))
            if held[-1].get('loaded'): print('%-28s loaded: %s' % ('', ' '.join(held[-1]['loaded'])))
            for l in held[-1]['lines']: print('%-28s %s' % ('', l[:200]))
            sys.stdout.flush()


main()
