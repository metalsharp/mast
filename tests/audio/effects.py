# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# effects.py FILE.wav NAME: whether a tone of 1000 Hz at 0.25, of half a second and on the left only, came out of the
# DirectSound effect NAME as older.cpp set it; or for `late`, whether a tone of 3 s has no holes but the first.
import array, math, struct, sys

data, name = open(sys.argv[1], 'rb').read(), sys.argv[2]
at, rate, channels, samples = 12, 0, 0, None
while at + 8 <= len(data):
    kind, size = data[at:at + 4], struct.unpack_from('<I', data, at + 4)[0]
    if kind == b'fmt ': _, channels, rate = struct.unpack_from('<HHI', data, at + 8)
    if kind == b'data': samples = array.array('f', data[at + 8:at + 8 + min(size, len(data) - at - 8) // 4 * 4])
    at += 8 + size + (size & 1)
left, right = samples[0::channels], samples[1::channels]
start = next((i for i, v in enumerate(left) if abs(v) > 1e-3), None)
if start is None: sys.exit('nothing but silence')

def level(side, a, b, hz=1000):     # the amplitude of a frequency, from a to b milliseconds after the begin
    part = side[start + a * rate // 1000:start + b * rate // 1000]
    n = len(part)
    s = sum(v * math.sin(2 * math.pi * hz * i / rate) for i, v in enumerate(part)) * 2 / n
    c = sum(v * math.cos(2 * math.pi * hz * i / rate) for i, v in enumerate(part)) * 2 / n
    return math.hypot(s, c)
def loud(side, a, b):               # the largest sample
    return max(abs(v) for v in side[start + a * rate // 1000:start + b * rate // 1000])

seen, wrong = [], []
def near(what, got, want, by=0.03):
    seen.append('%s %.4f' % (what, got))
    if abs(got - want) > max(want * by, 0.002): wrong.append('%s should be %.4f' % (what, want))
def true(what, got, ok):
    seen.append('%s %.4f' % (what, got))
    if not ok: wrong.append(what + ' is wrong')

if name == 'gargle':                # on and off 20 times a second
    parts = [loud(left, t, t + 5) for t in range(0, 480, 5)]
    on = sum(p > 0.24 for p in parts) / len(parts)
    true('the part that sounds', on, 0.4 < on < 0.62)
    true('the rest', min(parts), min(parts) < 0.001)
elif name == 'chorus':              # half of it half a period late: nothing is left
    near('level', level(left, 100, 400), 0)
elif name == 'flanger':             # the same, but the delay swings by all of its length, twice a second
    parts = [level(left, t, t + 10) for t in range(20, 480, 10)]
    true('least', min(parts), min(parts) < 0.05)
    true('most', max(parts), max(parts) > 0.2)
elif name == 'echo':                # half as loud at once, again after 250 ms, and the next on the other side after 500
    near('at once', level(left, 20, 240), 0.125)
    near('with the echo', level(left, 260, 490), 0.25)
    near('the echo alone', level(left, 520, 740), 0.125)
    near('the other side', level(right, 520, 740), 0.0625)
    near('the other side before', level(right, 20, 480), 0)
elif name == 'distortion':          # the third harmonic is what the filter lets through
    a, b = level(left, 100, 400), level(left, 100, 400, 3000)
    true('1000 Hz', a, a < b)
    true('3000 Hz', b, b > 0.05)
elif name == 'compressor':          # what is above -20 dB is cut to about that
    near('level', level(left, 100, 400), 0.1, 0.15)
elif name == 'equalizer':           # 6 dB less at 1000 Hz
    near('level', level(left, 100, 400), 0.125)
elif name in ('room', 'waves'):     # it sounds on when the tone is over, and less and less, on both sides
    a, b, c = loud(left, 520, 600), loud(left, 880, 960), loud(right, 520, 600)
    true('after the tone', a, a > 0.003)
    true('later', b, 0 < b < a / 1.5)
    true('the other side', c, c > 0.003)
elif name == 'late':                # holes at the first of four stops at most: later ones are bridged
    parts = [loud(left, t, t + 2) for t in range(0, 2900, 2)]
    holes = [2 * i for i in range(1, len(parts)) if parts[i] < 0.02 <= parts[i - 1]]
    true('holes', len(holes), len(holes) <= 2 and (not holes or holes[-1] < 1300))
    print('  at', holes)
else: sys.exit('no such effect: ' + name)
print('  ' + ', '.join(seen))
if wrong: sys.exit('  ' + ', '.join(wrong))
