# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# unicode.py > unicode.inc: what the text of dwrite.dll needs to know of each character, from the Unicode Character
# Database that Python has: its class for the bidirectional algorithm (UAX #9), the brackets that belong together, and
# its script, which is told by the character's name.
import re
import unicodedata as u

scripts = [  # as text.hpp has them: ISO 15924's code and number, what the names of its characters begin with
    ('Zyyy', 998, ''), ('Zinh', 994, ''), ('Latn', 215, 'LATIN|FULLWIDTH LATIN'), ('Grek', 200, 'GREEK'), ('Cyrl', 220, 'CYRILLIC'),
    ('Armn', 230, 'ARMENIAN'), ('Hebr', 125, 'HEBREW'), ('Arab', 160, 'ARABIC'), ('Syrc', 135, 'SYRIAC'), ('Thaa', 170, 'THAANA'),
    ('Nkoo', 165, 'NKO'), ('Samr', 123, 'SAMARITAN'), ('Deva', 315, 'DEVANAGARI'), ('Beng', 325, 'BENGALI'), ('Guru', 310, 'GURMUKHI'),
    ('Gujr', 320, 'GUJARATI'), ('Orya', 327, 'ORIYA'), ('Taml', 346, 'TAMIL'), ('Telu', 340, 'TELUGU'), ('Knda', 345, 'KANNADA'),
    ('Mlym', 347, 'MALAYALAM'), ('Sinh', 348, 'SINHALA'), ('Thai', 352, 'THAI'), ('Laoo', 356, 'LAO'), ('Tibt', 330, 'TIBETAN'),
    ('Mymr', 350, 'MYANMAR'), ('Geor', 240, 'GEORGIAN'), ('Hang', 286, 'HANGUL|HALFWIDTH HANGUL'), ('Ethi', 430, 'ETHIOPIC'), ('Cher', 445, 'CHEROKEE'),
    ('Cans', 440, 'CANADIAN SYLLABICS'), ('Ogam', 212, 'OGHAM'), ('Runr', 211, 'RUNIC'), ('Khmr', 355, 'KHMER'), ('Mong', 145, 'MONGOLIAN'),
    ('Hira', 410, 'HIRAGANA'), ('Kana', 411, 'KATAKANA|HALFWIDTH KATAKANA'), ('Bopo', 285, 'BOPOMOFO'), ('Hani', 500, 'CJK UNIFIED|CJK COMPATIBILITY IDEOGRAPH|CJK RADICAL|KANGXI|IDEOGRAPHIC ITERATION|IDEOGRAPHIC NUMBER'),
    ('Yiii', 460, 'YI '), ('Brai', 570, 'BRAILLE'), ('Copt', 204, 'COPTIC'), ('Goth', 206, 'GOTHIC'), ('Tfng', 120, 'TIFINAGH'),
    ('Vaii', 470, 'VAI '), ('Tglg', 370, 'TAGALOG'), ('Java', 361, 'JAVANESE'), ('Bali', 360, 'BALINESE'), ('Sund', 362, 'SUNDANESE'),
    ('Cham', 358, 'CHAM '), ('Lana', 351, 'TAI THAM'), ('Tale', 353, 'TAI LE'), ('Talu', 354, 'NEW TAI LUE'), ('Lisu', 399, 'LISU'),
    ('Adlm', 166, 'ADLAM'), ('Glag', 225, 'GLAGOLITIC'), ('Zmth', 995, 'MATHEMATICAL (?!RIGHT|LEFT)'), ('Zsym', 996, ''),
]
match = [(re.compile(s[2]), i) for i, s in enumerate(scripts) if s[2]]
classes = ['L', 'R', 'AL', 'EN', 'ES', 'ET', 'AN', 'CS', 'NSM', 'BN', 'B', 'S', 'WS', 'ON', 'LRE', 'LRO', 'RLE', 'RLO', 'PDF', 'LRI', 'RLI', 'FSI', 'PDI']

def direction(c):
    d = u.bidirectional(chr(c))
    if d: return d
    # Those of characters that aren't there yet.
    if 0x590 <= c <= 0x5FF or 0x7C0 <= c <= 0x85F or 0xFB1D <= c <= 0xFB4F or 0x10800 <= c <= 0x10CFF or 0x1E800 <= c <= 0x1EC6F or 0x1EF00 <= c <= 0x1EFFF: return 'R'
    if 0x600 <= c <= 0x7BF or 0x860 <= c <= 0x8FF or 0xFB50 <= c <= 0xFDCF or 0xFDF0 <= c <= 0xFDFF or 0xFE70 <= c <= 0xFEFF or 0x1EC70 <= c <= 0x1EEFF: return 'AL'
    if 0x20A0 <= c <= 0x20CF: return 'ET'
    if c & 0xFFFE == 0xFFFE or 0xE0000 <= c <= 0xE0FFF: return 'BN'
    return 'L'
def script(c):
    name, kind = u.name(chr(c), ''), u.category(chr(c))
    for r, i in match:
        if r.match(name): return 0 if 0xFF01 <= c <= 0xFF20 else i
    if kind in ('Mn', 'Me'): return 1
    if kind == 'Cn' and 0x3400 <= c <= 0x9FFF: return 38
    if 0x20000 <= c <= 0x3FFFD: return 38
    if 0x1F000 <= c <= 0x1FAFF or 0x2600 <= c <= 0x27BF: return len(scripts) - 1
    return 0
def ranges(f, last):
    out = []
    for c in range(last + 1):
        v = f(c)
        if out and out[-1][2] == v: out[-1][1] = c
        else: out.append([c, c, v])
    return out
def table(name, type, rows):
    print('static const %s %s[] = {' % (type, name))
    line = '   '
    for r in rows:
        if len(line) + len(r) > 200: print(line); line = '   '
        line += ' ' + r + ','
    print(line)
    print('};')

print('// Copyright 2026 MetalSharp')
print('// SPDX-License-Identifier: AGPL-3.0-only')
print('//')
print("// Made by unicode.py from the Unicode Character Database, version %s." % u.unidata_version)
table('script_names', 'struct { char iso[5]; uint16_t number; }', ['{ "%s", %d }' % s[:2] for s in scripts])
table('directions', 'struct { uint32_t first; uint8_t kind; }', ['{0x%X,%d}' % (r[0], classes.index(r[2])) for r in ranges(direction, 0x10FFFF)])
table('script_ranges', 'struct { uint32_t first; uint8_t script; }', ['{0x%X,%d}' % (r[0], r[2]) for r in ranges(script, 0x10FFFF)])
pairs = []
for c in range(0x10000):
    name = u.name(chr(c), '')
    if u.category(chr(c)) == 'Ps' and u.bidirectional(chr(c)) == 'ON' and u.mirrored(chr(c)):
        try: other = ord(u.lookup(name.replace('LEFT', 'RIGHT').replace('OPENING', 'CLOSING')))
        except KeyError: other = c + 1
        if other == c: other = c + 1
        if u.category(chr(other)) == 'Pe': pairs.append('{0x%X,0x%X}' % (c, other))
table('bracket_pairs', 'struct { uint16_t open, close; }', pairs)
