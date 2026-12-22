# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# sound.py FILE.wav: whether music and effects are in what a game played: that most of its seconds have sound of many
# frequencies, without gaps in the middle of the sound and without clipping. A Mac's ears are a person's; this isn't.
import array, math, struct, sys
d = open(sys.argv[1], 'rb').read()
at, form, data = 12, None, b''
while at + 8 <= len(d):
    kind, n = d[at:at + 4], struct.unpack_from('<I', d, at + 4)[0]
    if kind == b'fmt ': form = struct.unpack_from('<HHIIHH', d, at + 8)
    if kind == b'data': data = d[at + 8:at + 8 + n] if n and n < len(d) else d[at + 8:]; break
    at += 8 + n + (n & 1)
channels, rate, bits = form[1], form[2], form[5]
s = array.array('f' if bits == 32 else 'h'); s.frombytes(data[:len(data) // (bits // 8 * channels) * (bits // 8 * channels)])
scale = 1.0 if bits == 32 else 1 / 32768
mono = s[::channels]
seconds = len(mono) // rate
level = [math.sqrt(sum((mono[i] * scale) ** 2 for i in range(k * rate, (k + 1) * rate, 7)) / (rate // 7)) for k in range(seconds)]
loud = [k for k, v in enumerate(level) if v > 0.003]
top = max((abs(v) for v in mono[::3]), default=0) * scale
# Silence of 5 to 200 ms between sound on both sides: what a stream that ran dry leaves.
gaps = run = 0
if loud:
    last = False
    for i in range(loud[0] * rate, min((loud[-1] + 1) * rate, len(mono))):
        if mono[i] == 0: run += 1
        else:
            if rate // 200 < run < rate // 5 and last: gaps += 1
            run, last = 0, True
# How often the sound crosses zero, second by second: music varies, a hum doesn't.
cross = [sum(1 for i in range(k * rate, (k + 1) * rate - 1, 1) if (mono[i] < 0) != (mono[i + 1] < 0)) for k in loud[:40]]
kinds = len({c // 100 for c in cross})
print('  %d s at %d Hz, %d with sound, loudest %.2f, %d gaps, %d kinds of seconds' % (seconds, rate, len(loud), top, gaps, kinds))
sys.exit(0 if len(loud) >= 10 and 0.02 < top <= 1.0 and gaps <= 2 and kinds >= 4 else 1)
