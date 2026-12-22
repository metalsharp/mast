# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# check.py FILE.wav HZ LEVEL SECONDS [PURITY [FLOOR]]: whether the file has a tone of that frequency and level (its amplitude,
# or 0 for any), for about that long, and how far everything else in it is below the tone, in dB. What is below FLOOR
# is silence.
import array, math, struct, sys

path, hz, level, seconds = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
purity = float(sys.argv[5]) if len(sys.argv) > 5 else 40
data = open(path, 'rb').read()
at, rate, channels, samples = 12, 0, 0, None
while at + 8 <= len(data):
    kind, size = data[at:at + 4], struct.unpack_from('<I', data, at + 4)[0]
    if kind == b'fmt ': _, channels, rate = struct.unpack_from('<HHI', data, at + 8)
    if kind == b'data': samples = array.array('f', data[at + 8:at + 8 + min(size, len(data) - at - 8) // 4 * 4])
    at += 8 + size + (size & 1)
left = samples[0::channels]
floor = float(sys.argv[6]) if len(sys.argv) > 6 else 1e-3
sounding = [i for i, v in enumerate(left) if abs(v) > floor]
if not sounding: sys.exit('nothing but silence')
first, last = sounding[0], sounding[-1]
length = (last - first + 1) / rate
# The middle of it, a whole number of periods, against a sine and a cosine.
n = int((last - first) * 0.8)
n = int(round(n * hz / rate) * rate / hz)
part = left[first + (last - first - n) // 2:][:n]
w = 2 * math.pi * hz / rate
s = sum(v * math.sin(w * i) for i, v in enumerate(part)) * 2 / n
c = sum(v * math.cos(w * i) for i, v in enumerate(part)) * 2 / n
got = math.hypot(s, c)
rest = math.sqrt(sum((v - s * math.sin(w * i) - c * math.cos(w * i)) ** 2 for i, v in enumerate(part)) / n)
below = 20 * math.log10(got / math.sqrt(2) / max(rest, 1e-9)) if got else 0
print('  %.0f Hz at %.4f for %.3f s, the rest %.1f dB below' % (hz, got, length, below))
wrong = []
if level and abs(got - level) > level * 0.03: wrong.append('the level should be %.4f' % level)
if abs(length - seconds) > 0.03 + seconds * 0.02: wrong.append('it should last %.3f s' % seconds)
if below < purity: wrong.append('it should be %.0f dB above the rest' % purity)
if wrong: sys.exit('  ' + ', '.join(wrong))
