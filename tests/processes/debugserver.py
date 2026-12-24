#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""debugserver.py MAST PROGRAM: `mast debug` as a client of GDB's remote protocol sees it, see runtime/src/debugserver.rt."""
import re, socket, struct, subprocess, sys, time

mast, program = sys.argv[1:3]
checks = failed = 0
def check(good, what):
    global checks, failed
    checks += 1
    if not good: failed += 1; print('FAIL: ' + what)

def exports(path):
    """The addresses of what the program exports, from its image's base."""
    b = open(path, 'rb').read(); pe = struct.unpack_from('<I', b, 0x3C)[0]; wide = struct.unpack_from('<H', b, pe + 24)[0] == 0x20B
    count, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
    sections = [struct.unpack_from('<IIII', b, pe + 24 + opt + 40 * i + 8) for i in range(count)]
    def at(rva): return next(rva - v + o for size, v, raw, o in sections if v <= rva < v + max(size, raw))
    d = at(struct.unpack_from('<I', b, pe + 24 + (112 if wide else 96))[0])
    n, functions, names, ordinals = struct.unpack_from('<IIII', b, d + 24)
    def text(o): return b[o:b.index(b'\0', o)].decode()
    return wide, {text(at(struct.unpack_from('<I', b, at(names) + 4 * i)[0])): struct.unpack_from('<I', b, at(functions) + 4 * struct.unpack_from('<H', b, at(ordinals) + 2 * i)[0])[0] for i in range(n)}
wide, places = exports(program)
word = 8 if wide else 4

class Client:
    def __init__(self, *arguments):
        self.p = subprocess.Popen([mast, 'debug', '--port', '0', program, *arguments], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        line = b''
        while b'gdb-remote ' not in line:
            line = self.p.stderr.readline()
            if not line: raise SystemExit('mast debug ended before it had a port')
        self.port = int(re.search(rb'gdb-remote (\d+)', line)[1])
        self.s = socket.create_connection(('127.0.0.1', self.port), 5); self.s.settimeout(30); self.have = b''; self.told = b''; self.quiet = False
    def send(self, text):
        data = text.encode(); self.s.sendall(b'$' + data + b'#%02x' % (sum(data) & 255))
    def packet(self):
        while True:
            m = re.search(rb'\$([^#]*)#(..)', self.have, re.S)
            if m:
                self.have = self.have[m.end():]
                check(sum(m[1]) & 255 == int(m[2], 16), 'the sum of a packet')
                if not self.quiet: self.s.sendall(b'+')
                return re.sub(rb'}(.)', lambda e: bytes([e[1][0] ^ 32]), m[1], flags=re.S)
            more = self.s.recv(65536)
            if not more: return None
            self.have += more
    def ask(self, text): self.send(text); return self.packet().decode('latin1')
    def go(self, text):
        self.send(text)
        while True:
            r = self.packet()
            if r and r[:1] == b'O' and r != b'OK': self.told += bytes.fromhex(r[1:].decode()); continue
            return (r or b'').decode('latin1')
    def whole(self, what):
        out = ''
        while True:
            r = self.ask('qXfer:%s:%x,200' % (what, len(out))); out += r[1:]
            if r[:1] != 'm': return out
    def register(self, name): return int.from_bytes(bytes.fromhex(self.ask('p%x' % self.names.index(name))), 'little')
    def number(self, at): return int.from_bytes(bytes.fromhex(self.ask('m%x,4' % at)), 'little')
    def begin(self):
        first = self.ask('?'); check(first.startswith('T05thread:'), 'the first stop: ' + first)
        check('qXfer:features:read+' in self.ask('qSupported:swbreak+'), 'qSupported')
        check(self.ask('QStartNoAckMode') == 'OK', 'QStartNoAckMode'); self.quiet = True
        xml = self.whole('features:read:target.xml'); self.names = re.findall(r'reg name="(\w+)"', xml); sizes = [int(n) // 8 for n in re.findall(r'bitsize="(\d+)"', xml)]
        check(len(self.names) == (59 if wide else 43) and ('i386:x86-64' in xml) == wide, 'the registers\' description')
        check(len(self.ask('g')) == 2 * sum(sizes), 'as many bytes as registers')
        libraries = dict((a.rsplit('/', 1)[-1].lower(), int(b, 16)) for a, b in re.findall(r'name="([^"]*)"><segment address="0x(\w+)"', self.whole('libraries:read:')))
        own = program.rsplit('/', 1)[-1].lower()
        check(own in libraries and 'kernel32.dll' in libraries, 'the DLLs: ' + ' '.join(libraries))
        self.base = libraries[own] - 0x1000
        check(self.whole('exec-file:read:').endswith(program.rsplit('/', 1)[-1]), 'the program\'s path')
        check(self.ask('m%x,2' % self.base) == '4d5a', 'the image begins with MZ')
        return first
    def end(self):
        self.s.close()
        out, _ = self.p.communicate(timeout=60)
        return self.p.returncode, out.decode().replace('\r', '')

pc, sp = ('rip', 'rsp') if wide else ('eip', 'esp')

c = Client('steps'); c.begin()
at = c.base + places['times']
check(c.ask('Z0,%x,1' % at) == 'OK', 'a breakpoint')
check(c.ask('Z2,%x,4' % at) == '', 'a watchpoint, which there is none of')
stop = c.go('vCont;c'); check(stop.startswith('T05') and 'swbreak:' in stop, 'at the breakpoint: ' + stop)
check(b'a text for the debugger' in c.told, 'OutputDebugString\'s text: %r' % c.told)
check(c.register(pc) == at, 'the program counter is at the breakpoint')
back = int.from_bytes(bytes.fromhex(c.ask('m%x,%x' % (c.register(sp), word))), 'little')
given = c.register('rcx') if wide else c.number(c.register(sp) + 4)
check(given == 5, 'the argument: %d' % given)
check(c.ask('z0,%x,1' % at) == 'OK', 'the breakpoint away')
steps = 0
while c.register(pc) != back and steps < 40: check('T05' in c.go('vCont;s:%s' % stop.split('thread:')[1].split(';')[0]), 'a step'); steps += 1
check(1 < steps < 40, 'steps to the end of the function: %d' % steps)
check(c.register('rax' if wide else 'eax') == 10, 'its result')
check(c.ask('P%x=%s' % (c.names.index('rax' if wide else 'eax'), (100).to_bytes(word, 'little').hex())) == 'OK', 'another result')
check(c.ask('M%x,4:%s' % (c.base + places['factor'], (3).to_bytes(4, 'little').hex())) == 'OK' and c.number(c.base + places['factor']) == 3, 'memory')
stop = c.go('vCont;c'); check(stop.startswith('T0b'), 'the fault: ' + stop)
check(c.register('rcx' if wide else 'ecx') == 16, 'what the fault was at')
check('permissions:r' in c.ask('qMemoryRegionInfo:%x' % at) and c.ask('m10,4') == 'E14', 'memory that is and isn\'t there')
check(c.go('vCont;C0b') == 'W1f', 'the end, after the program took it')
code, out = c.end(); check((code, out) == (31, '118 1\n'), 'its output: %s' % ((code, out),))

c = Client('runs'); c.begin()
c.send('c'); time.sleep(0.7); c.s.sendall(b'\x03')
stop = c.packet().decode(); check(stop.startswith('T02'), 'a stop that the client asked for: ' + stop)
threads = c.ask('qfThreadInfo')[1:].split(','); check(len(threads) >= 2 and c.ask('qsThreadInfo') == 'l', 'threads: ' + ' '.join(threads))
turns = c.base + places['turns']; before = c.number(turns); time.sleep(0.1)
check(before > 5 and c.number(turns) == before, 'they stand still')
check(all(c.ask('Hg' + t) == 'OK' and c.register(sp) for t in threads), 'each thread\'s registers')
check(c.ask('M%x,4:09000000' % (c.base + places['factor'])) == 'OK' and c.ask('D') == 'OK', 'it lets go')
code, _ = c.end(); check(code == 9, 'the program goes on without a debugger: %d' % code)

c = Client('runs'); c.begin(); check(c.ask('vKill;1') == 'OK', 'its end'); code, _ = c.end(); check(code == 1, 'ended: %d' % code)
print('debugserver, %d bits: %d checks, %d failed' % (8 * word, checks, failed))
sys.exit(failed != 0)
