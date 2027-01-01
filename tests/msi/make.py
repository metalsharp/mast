#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""Writes the small packages of tests/msi/run.sh: make.py FOLDER ACTIONS64.DLL ACTIONS32.DLL

A writer of its own, so that the installer isn't tested with files that it wrote itself: the compound file by [MS-CFB],
the property set by [MS-OLEPS], cabinets by Microsoft's cabinet format document. How tables, the string pool and the names
of streams are encoded was seen in packages, see runtime/src/msi_db.rt."""
import struct, sys, zlib, os

# The compound file, version 3: sectors of 512 bytes, streams below 4096 bytes in the mini stream.
END, FREE, FATSECT, NONE = 0xFFFFFFFE, 0xFFFFFFFF, 0xFFFFFFFD, 0xFFFFFFFF
ROOT_CLASS = bytes.fromhex('84100c0000000000c000000000000046')      # {000C1084-0000-0000-C000-000000000046}, a package
def compound(streams):
    sectors, fat = [], []
    def put(data):
        if not data: return END
        first = len(sectors)
        parts = [data[i:i + 512].ljust(512, b'\0') for i in range(0, len(data), 512)]
        for k, p in enumerate(parts): sectors.append(p); fat.append(first + k + 1 if k + 1 < len(parts) else END)
        return first
    mini, mini_fat, entries = b'', [], []
    for units, data in streams.items():
        if len(data) >= 4096: start = put(data)
        elif not data: start = END
        else:
            start, n = len(mini_fat), (len(data) + 63) // 64
            mini_fat += [start + k + 1 for k in range(n - 1)] + [END]
            mini += data.ljust(64 * n, b'\0')
        entries.append((units, start, len(data)))
    # The tree of the root's entries: by length, then by upper case; balanced and all black.
    order = sorted(range(len(entries)), key=lambda i: (len(entries[i][0]), [ord(chr(c).upper()) for c in entries[i][0]]))
    links = {}
    def tree(low, high):
        if low >= high: return NONE
        k = (low + high) // 2
        links[order[k]] = (tree(low, k), tree(k + 1, high))
        return order[k] + 1
    top = tree(0, len(order))
    def entry(units, kind, left, right, child, clsid, start, size):
        name = struct.pack('<%dH' % len(units), *units)
        return name.ljust(64, b'\0') + struct.pack('<HBBIII', len(name) + 2, kind, 1, left, right, child) + clsid + bytes(20) + struct.pack('<IQ', start, size)
    mini_start = put(mini)
    d = entry([ord(c) for c in 'Root Entry'], 5, NONE, NONE, top, ROOT_CLASS, mini_start, len(mini))
    for i, (units, start, size) in enumerate(entries): d += entry(units, 2, *links[i], NONE, bytes(16), start, size)
    while len(d) % 512: d += entry([], 0, NONE, NONE, NONE, bytes(16), 0, 0)
    dir_start = put(d)
    mini_fat += [FREE] * (-len(mini_fat) % 128)
    mini_fat_start = put(struct.pack('<%dI' % len(mini_fat), *mini_fat))
    n = 0
    while n * 128 < len(fat) + n: n += 1
    at = len(fat)
    fat += [FATSECT] * n
    fat += [FREE] * (-len(fat) % 128)
    for k in range(n): sectors.append(struct.pack('<128I', *fat[128 * k:128 * k + 128]))
    assert n <= 109
    head = bytes.fromhex('d0cf11e0a1b11ae1') + bytes(16) + struct.pack('<HHHHH6xIIIIIIIIII', 0x3E, 3, 0xFFFE, 9, 6, 0, n, dir_start, 0, 4096,
        mini_fat_start, len(mini_fat) // 128, END, 0, at)
    head += struct.pack('<108I', *([at + k for k in range(1, n)] + [FREE] * (109 - n)))
    return head + b''.join(sectors)

# The database.
LETTERS = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
def coded(name, table):
    out, i = [0x4840] if table else [], 0
    while i < len(name):
        a = LETTERS.find(name[i])
        if a < 0: out.append(ord(name[i])); i += 1; continue
        b = LETTERS.find(name[i + 1]) if i + 1 < len(name) else -1
        if b < 0: out.append(0x4800 + a); i += 1
        else: out.append(0x3800 + a + (b << 6)); i += 2
    return tuple(out)
KEY, NULL = 0x2000, 0x1000
def s(n, extra=0): return 0x0D00 | n | extra
I2, I4, STREAM = 0x0502, 0x0104, 0x0900
def database(tables, streams, summary):
    texts, counts = {}, []
    def text(w):
        if w in (None, ''): return 0
        if w not in texts: texts[w] = len(texts) + 1; counts.append(0)
        counts[texts[w] - 1] += 1
        return texts[w]
    def cells(columns, rows):
        rows = [[text(v) if c & 0x800 and c & 0x400 else v for (_, c), v in zip(columns, r)] for r in rows]
        keys = [k for k, (_, c) in enumerate(columns) if c & KEY]
        rows.sort(key=lambda r: [r[k] or 0 for k in keys])
        out = b''
        for k, (_, c) in enumerate(columns):
            for r in rows:
                v = r[k]
                if c & 0x800 and c & 0x400: out += struct.pack('<H', v)
                elif c & 0x800: out += struct.pack('<H', 0 if v is None else 1)
                elif c & 0xFF == 4: out += struct.pack('<I', 0 if v is None else v + 0x80000000 & 0xFFFFFFFF)
                else: out += struct.pack('<H', 0 if v is None else v + 0x8000)
        return out
    out = {}
    for name, (columns, rows) in tables.items():
        for r in rows: assert len(r) == len(columns), (name, r)
        if rows: out[coded(name, True)] = cells(columns, rows)
    out[coded('_Tables', True)] = cells([('Name', s(64, KEY))], [[n] for n in tables])
    out[coded('_Columns', True)] = cells([('Table', s(64, KEY)), ('Number', I2 | KEY), ('Name', s(64)), ('Type', I2)],
        [[n, k + 1, c[0], c[1] - 0x8000 if c[1] >= 0x8000 else c[1]] for n, (columns, _) in tables.items() for k, c in enumerate(columns)])
    pool, data = struct.pack('<I', 1252), b''
    for w, n in zip(texts, counts):
        b = w.encode('cp1252')
        pool += struct.pack('<HH', len(b), n)
        data += b
    out[coded('_StringPool', True)], out[coded('_StringData', True)] = pool, data
    for name, b in streams.items(): out[coded(name, False)] = b
    out[tuple(map(ord, '\5SummaryInformation'))] = summary
    return compound(out)
def summary(title, template, code, words):
    items = [(1, 2, 1252), (2, 30, title), (4, 30, 'MetalSharp'), (7, 30, template), (9, 30, code), (14, 3, 200), (15, 3, words)]
    body, index = b'', b''
    for number, kind, v in items:
        index += struct.pack('<II', number, 8 + 8 * len(items) + len(body))
        if kind == 30: b = v.encode() + b'\0'; v = struct.pack('<II', 30, len(b)) + b.ljust(len(b) + 3 & ~3, b'\0')
        else: v = struct.pack('<Ii', kind, v)
        body += v
    section = struct.pack('<II', 8 + len(index) + len(body), len(items)) + index + body
    return struct.pack('<HHI16xI', 0xFFFE, 0, 0x2000A, 1) + bytes.fromhex('e0859ff2f94f6810ab9108002b27b3d9') + struct.pack('<I', 48) + section

# Cabinets.
def checksum(b, seed=0):
    n = len(b) & ~3
    for (v,) in struct.iter_unpack('<I', b[:n]): seed ^= v
    rest = b[n:]
    return seed ^ int.from_bytes(rest, 'big')
def mszip(data):
    before = b''
    for i in range(0, len(data), 32768):
        part = data[i:i + 32768]
        z = zlib.compressobj(9, zlib.DEFLATED, -15, zdict=before) if before else zlib.compressobj(9, zlib.DEFLATED, -15)
        yield b'CK' + z.compress(part) + z.flush(), len(part)
        before = part
def stored(data):
    for i in range(0, len(data), 32768): yield data[i:i + 32768], len(data[i:i + 32768])
def lzx(data):
    # One uncompressed block: no translation of calls (1 bit), type 3 (3 bits), the size (24 bits), then filled up to 16
    # bits, the three last distances and the bytes.
    bits = 3 << 28 | len(data) << 4
    head = struct.pack('<HH', bits >> 16, bits & 0xFFFF) + struct.pack('<III', 1, 1, 1)
    for i in range(0, len(data), 32768):
        part = data[i:i + 32768]
        yield (head if i == 0 else b'') + part + (b'\0' if len(part) & 1 else b''), len(part)
def cabinet(folders):
    kinds = {'stored': (0, stored), 'mszip': (1, mszip), 'lzx': (3 | 16 << 8, lzx)}
    records, blocks, files, count = [], [], b'', 0
    for k, (kind, members) in enumerate(folders):
        number, pack = kinds[kind]
        at = 0
        for name, b in members:
            files += struct.pack('<IIHHHH', len(b), at, k, (2026 - 1980) << 9 | 12 << 5 | 20, 12 << 11 | 34 << 5, 0x20) + name.encode() + b'\0'
            at += len(b); count += 1
        out = [struct.pack('<IHH', checksum(z, 0) ^ (len(z) | n << 16), len(z), n) + z for z, n in pack(b''.join(b for _, b in members))]
        records.append((number, len(out))); blocks.append(b''.join(out))
    first = 36 + 8 * len(folders)
    at = first + len(files)
    table = b''
    for (number, n), b in zip(records, blocks): table += struct.pack('<IHH', at, n, number); at += len(b)
    return b'MSCF' + struct.pack('<IIIIIBBHHHHH', 0, at, 0, first, 0, 3, 1, len(folders), count, 0, 0x1234, 0) + table + files + b''.join(blocks)

# The packages.
def guid(n): return '{%08X-1111-4222-8333-444455556666}' % n
def sequence(rows): return [('Action', s(72, KEY)), ('Condition', s(255, NULL)), ('Sequence', I2 | NULL)], rows
hello = b'Hello from a package.\r\n'
long_one = b''.join(b'line %d of a longer file\r\n' % i for i in range(9000))
odd = bytes(i * i >> 3 & 0xFF for i in range(70001))
def package(folder, name, number, version, dlls, more_actions=(), more_steps=(), dialogs=False, external=False, change=None, more=None):
    cab = cabinet([('mszip', [('hello', hello), ('long', long_one)]), ('lzx', [('odd', odd)]), ('stored', [('extra', b'extra')])])
    files = [('hello', 'c_main', 'hello.txt', hello), ('long', 'c_main', 'LONGER~1.TXT|A longer name.txt', long_one), ('odd', 'c_sub', 'odd.bin', odd), ('extra', 'c_extra', 'extra.txt', b'extra')]
    text72 = s(72)
    tables = {
        'Property': ([('Property', s(72, KEY)), ('Value', s(0))], [['ProductCode', guid(0x10000 + number)], ['ProductName', 'Small Product'], ['ProductVersion', version],
            ['Manufacturer', 'MetalSharp'], ['ProductLanguage', '1033'], ['UpgradeCode', guid(0x20000)], ['INSTALLLEVEL', '3'], ['ALLUSERS', '1'], ['GREETING', 'none'],
            ['SecureCustomProperties', 'OLDER;GREETING']] + ([['DefaultUIFont', 'Plain'], ['ErrorDialog', 'ErrorDlg'], ['CHOICE', 'b']] if dialogs else [])),
        'Directory': ([('Directory', s(72, KEY)), ('Directory_Parent', s(72, NULL)), ('DefaultDir', s(255))], [['TARGETDIR', None, 'SourceDir'], ['ProgramFiles64Folder', 'TARGETDIR', '.'],
            ['INSTALLDIR', 'ProgramFiles64Folder', 'SMALLP~1|Small Product'], ['SUB', 'INSTALLDIR', 'sub'], ['EMPTY', 'INSTALLDIR', 'empty'], ['ProgramMenuFolder', 'TARGETDIR', '.']]),
        'Component': ([('Component', s(72, KEY)), ('ComponentId', s(38, NULL)), ('Directory_', text72), ('Attributes', I2), ('Condition', s(255, NULL)), ('KeyPath', s(72, NULL))], [
            ['c_main', guid(0x30001), 'INSTALLDIR', 256, None, 'hello'], ['c_sub', guid(0x30002), 'SUB', 256, None, 'odd'], ['c_extra', guid(0x30003), 'INSTALLDIR', 256, None, 'extra'],
            ['c_never', guid(0x30004), 'INSTALLDIR', 256, 'VersionNT < 100', None], ['c_reg', guid(0x30005), 'EMPTY', 256 | 4, None, 'r1']]),
        'Feature': ([('Feature', s(38, KEY)), ('Feature_Parent', s(38, NULL)), ('Title', s(64, NULL)), ('Description', s(255, NULL)), ('Display', I2 | NULL), ('Level', I2), ('Directory_', s(72, NULL)), ('Attributes', I2)], [
            ['Main', None, 'Main', 'What is needed', 1, 1, 'INSTALLDIR', 0], ['Extra', 'Main', 'Extra', 'What is not', 3, 100, None, 0]]),
        'FeatureComponents': ([('Feature_', s(38, KEY)), ('Component_', s(72, KEY))], [['Main', 'c_main'], ['Main', 'c_sub'], ['Main', 'c_never'], ['Main', 'c_reg'], ['Extra', 'c_extra']]),
        'File': ([('File', s(72, KEY)), ('Component_', text72), ('FileName', s(255)), ('FileSize', I4), ('Version', s(72, NULL)), ('Language', s(20, NULL)), ('Attributes', I2 | NULL), ('Sequence', I2)],
            [[f, c, n, len(b), None, None, 512, i + 1] for i, (f, c, n, b) in enumerate(files)]),
        'Media': ([('DiskId', I2 | KEY), ('LastSequence', I2), ('DiskPrompt', s(64, NULL)), ('Cabinet', s(255, NULL)), ('VolumeLabel', s(32, NULL)), ('Source', s(72, NULL))],
            [[1, len(files), None, name + '.cab' if external else '#cab1', None, None]]),
        'Registry': ([('Registry', s(72, KEY)), ('Root', I2), ('Key', s(255)), ('Name', s(255, NULL)), ('Value', s(0, NULL)), ('Component_', text72)], [
            ['r1', 2, 'Software\\Small', 'Folder', '[INSTALLDIR]', 'c_reg'], ['r2', 2, 'Software\\Small', 'Number', '#42', 'c_reg'], ['r3', 2, 'Software\\Small', 'Bytes', '#x01ff', 'c_reg'],
            ['r4', 2, 'Software\\Small', 'Many', 'one[~]two', 'c_reg'], ['r5', 2, 'Software\\Small', 'Greeting', '[GREETING]', 'c_reg'], ['r6', 2, 'Software\\Small', 'File', '[#hello]', 'c_reg']]),
        'IniFile': ([('IniFile', s(72, KEY)), ('FileName', s(255)), ('DirProperty', s(72, NULL)), ('Section', s(96)), ('Key', s(128)), ('Value', s(255)), ('Action', I2), ('Component_', text72)],
            [['i1', 'small.ini', 'INSTALLDIR', 'one', 'version', '[ProductVersion]', 0, 'c_main']]),
        # A copy whose folder and name are the file's own, as in .NET's packages.
        'DuplicateFile': ([('FileKey', s(72, KEY)), ('Component_', text72), ('File_', text72), ('DestName', s(255, NULL)), ('DestFolder', s(72, NULL))], [['d1', 'c_main', 'hello', None, 'INSTALLDIR']]),
        'CreateFolder': ([('Directory_', s(72, KEY)), ('Component_', s(72, KEY))], [['EMPTY', 'c_reg']]),
        'Shortcut': ([('Shortcut', s(72, KEY)), ('Directory_', text72), ('Name', s(128)), ('Component_', text72), ('Target', s(72)), ('Arguments', s(255, NULL)), ('Description', s(255, NULL)),
            ('Hotkey', I2 | NULL), ('Icon_', s(72, NULL)), ('IconIndex', I2 | NULL), ('ShowCmd', I2 | NULL), ('WkDir', s(72, NULL))], [['s1', 'ProgramMenuFolder', 'SMALL|Small Product', 'c_main', '[#hello]', None, 'The text', None, None, None, None, 'INSTALLDIR']]),
        'Upgrade': ([('UpgradeCode', s(38, KEY)), ('VersionMin', s(20, KEY | NULL)), ('VersionMax', s(20, KEY | NULL)), ('Language', s(255, KEY | NULL)), ('Attributes', I4 | KEY), ('Remove', s(255, NULL)), ('ActionProperty', text72)],
            [[guid(0x20000), None, version, None, 0, None, 'OLDER']]),
        'LaunchCondition': ([('Condition', s(255, KEY)), ('Description', s(255))], [['NOT REFUSED', 'This was refused.'], ['VersionNT64', 'It needs 64-bit Windows.']]),
        'Binary': ([('Name', s(72, KEY)), ('Data', STREAM)], [['actions64', 1], ['actions32', 1]]),
        'CustomAction': ([('Action', s(72, KEY)), ('Type', I2), ('Source', s(72, NULL)), ('Target', s(255, NULL))], [['SetGreeting', 51, 'GREETING', 'Good day, [ProductName]'],
            ['Now64', 1, 'actions64', 'Now'], ['Now32', 1, 'actions32', 'Now'], ['Later64Data', 51, 'Later64', '[INSTALLDIR]later64.txt'], ['Later64', 1025, 'actions64', 'Later'],
            ['Later32Data', 51, 'Later32', '[INSTALLDIR]later32.txt'], ['Later32', 1025 + 0x800, 'actions32', 'Later'], ['Clean', 1025, 'actions64', 'Clean'], ['CleanData', 51, 'Clean', '[INSTALLDIR]']] + list(more_actions)),
        'InstallExecuteSequence': sequence([['FindRelatedProducts', None, 25], ['LaunchConditions', None, 100], ['ValidateProductID', None, 700], ['CostInitialize', None, 800], ['FileCost', None, 900],
            ['CostFinalize', None, 1000], ['SetGreeting', 'GREETING = "none"', 1010], ['Now64', 'NOT Installed', 1020], ['Now32', 'NOT Installed', 1030], ['InstallValidate', None, 1400],
            ['RemoveExistingProducts', None, 1450], ['InstallInitialize', None, 1500], ['ProcessComponents', None, 1600], ['UnpublishFeatures', None, 1800], ['RemoveRegistryValues', None, 2600],
            ['RemoveShortcuts', None, 3200], ['RemoveIniValues', None, 3300], ['CleanData', None, 3400], ['Clean', 'REMOVE = "ALL"', 3410], ['RemoveDuplicateFiles', None, 3450], ['RemoveFiles', None, 3500], ['DuplicateFiles', None, 4210], ['RemoveFolders', None, 3600], ['CreateFolders', None, 3700], ['InstallFiles', None, 4000],
            ['CreateShortcuts', None, 4500], ['WriteRegistryValues', None, 5000], ['WriteIniValues', None, 5100], ['Later64Data', None, 5800], ['Later64', 'NOT Installed', 5810], ['Later32Data', None, 5820],
            ['Later32', 'NOT Installed', 5830], ['RegisterUser', None, 6000], ['RegisterProduct', None, 6100], ['PublishFeatures', None, 6300], ['PublishProduct', None, 6400], ['InstallFinalize', None, 6600]] + list(more_steps)),
    }
    streams = {'cab1': cab, 'Binary.actions64': dlls[0], 'Binary.actions32': dlls[1]}
    if external:
        del streams['cab1']
        open(os.path.join(folder, name + '.cab'), 'wb').write(cab)
    if dialogs:
        c = [('Dialog_', s(72, KEY)), ('Control', s(50, KEY)), ('Type', s(20)), ('X', I2), ('Y', I2), ('Width', I2), ('Height', I2), ('Attributes', I4 | NULL), ('Property', s(50, NULL)), ('Text', s(0, NULL)), ('Control_Next', s(50, NULL)), ('Help', s(50, NULL))]
        tables['InstallUISequence'] = sequence([['CostInitialize', None, 800], ['FileCost', None, 900], ['CostFinalize', None, 1000], ['Prepare', None, 1050], ['First', 'NOT Installed', 1100], ['Progress', None, 1200], ['ExecuteAction', None, 1300], ['Last', None, -1], ['Stopped', None, -2], ['Stopped', None, -3]][:-1])
        tables['Dialog'] = ([('Dialog', s(72, KEY)), ('HCentering', I2), ('VCentering', I2), ('Width', I2), ('Height', I2), ('Attributes', I4 | NULL), ('Title', s(128, NULL)), ('Control_First', s(50)), ('Control_Default', s(50, NULL)), ('Control_Cancel', s(50, NULL))], [
            ['First', 50, 50, 260, 150, 3, '[ProductName] first', 'Name', 'Next', 'Cancel'], ['Second', 50, 50, 260, 150, 3, '[ProductName] second', 'Install', 'Install', 'Cancel'],
            ['Progress', 50, 50, 260, 100, 1, '[ProductName] progress', 'Cancel', 'Cancel', 'Cancel'], ['Last', 50, 50, 260, 100, 3, '[ProductName] last', 'Finish', 'Finish', 'Finish'],
            ['Stopped', 50, 50, 260, 100, 3, '[ProductName] stopped', 'Finish', 'Finish', 'Finish'], ['Sure', 50, 50, 200, 80, 3, '[ProductName] sure', 'No', 'No', 'No'],
            # Modeless, as WiX's PrepareDlg: First, which hasn't KeepModeless, destroys it.
            ['Prepare', 50, 50, 260, 100, 1, '[ProductName] prepare', 'Wait', None, None]])
        def buttons(d, names): return [[d, n, 'PushButton', 10 + 62 * i, 125 if d in ('First', 'Second') else 60, 56, 17, 3, None, '&' + n, names[(i + 1) % len(names)], None] for i, n in enumerate(names)]
        tables['Control'] = (c, [['First', 'Label', 'Text', 10, 10, 200, 12, 3, None, '{\\Big}What shall it say?', None, None], ['First', 'Name', 'Edit', 10, 30, 200, 16, 3, 'GREETING', '{40}', 'More', None],
            ['First', 'More', 'CheckBox', 10, 52, 200, 14, 3, 'WITHEXTRA', 'With the &extra', 'Choice', None], ['First', 'Choice', 'RadioButtonGroup', 10, 70, 200, 40, 3, 'CHOICE', None, 'Next', None]]
            + buttons('First', ['Next', 'Cancel'])[:1] + [['First', 'Cancel', 'PushButton', 72, 125, 56, 17, 3, None, '&Cancel', 'Name', None]]
            + [['Second', 'Label', 'Text', 10, 10, 240, 40, 3, None, 'It says [GREETING] and [CHOICE].', None, None], ['Second', 'Tree', 'SelectionTree', 10, 50, 240, 60, 3, 'PICKED', None, 'Install', None]]
            + buttons('Second', ['Install', 'Back', 'Cancel']) + [['Progress', 'Label', 'Text', 10, 10, 240, 12, 3, None, None, None, None], ['Progress', 'Bar', 'ProgressBar', 10, 30, 240, 12, 1, None, None, None, None]]
            + [['Prepare', 'Wait', 'Text', 10, 10, 240, 12, 3, None, 'Please wait', None, None]]
            + buttons('Progress', ['Cancel']) + buttons('Last', ['Finish']) + buttons('Stopped', ['Finish']) + buttons('Sure', ['Yes', 'No']))
        tables['RadioButton'] = ([('Property', s(72, KEY)), ('Order', I2 | KEY), ('Value', s(64)), ('X', I2), ('Y', I2), ('Width', I2), ('Height', I2), ('Text', s(64, NULL)), ('Help', s(50, NULL))],
            [['CHOICE', 1, 'a', 0, 0, 200, 14, 'The &first', None], ['CHOICE', 2, 'b', 0, 16, 200, 14, 'The &second', None]])
        tables['CheckBox'] = ([('Property', s(72, KEY)), ('Value', s(64, NULL))], [['WITHEXTRA', 'yes']])
        tables['TextStyle'] = ([('TextStyle', s(72, KEY)), ('FaceName', s(32)), ('Size', I2), ('Color', I4 | NULL), ('StyleBits', I2 | NULL)], [['Plain', 'Tahoma', 8, None, None], ['Big', 'Tahoma', 11, 0x800000, 1]])
        tables['ControlEvent'] = ([('Dialog_', s(72, KEY)), ('Control_', s(50, KEY)), ('Event', s(50, KEY)), ('Argument', s(255, KEY)), ('Condition', s(255, KEY | NULL)), ('Ordering', I2 | NULL)], [
            ['First', 'Next', 'NewDialog', 'Second', '1', 2], ['First', 'Next', 'AddLocal', 'Extra', 'WITHEXTRA', 1], ['First', 'Cancel', 'SpawnDialog', 'Sure', '1', 1], ['Sure', 'Yes', 'EndDialog', 'Exit', '1', 1],
            ['Sure', 'No', 'EndDialog', 'Return', '1', 1], ['Second', 'Back', 'NewDialog', 'First', '1', 1], ['Second', 'Install', 'EndDialog', 'Return', '1', 1], ['Second', 'Cancel', 'SpawnDialog', 'Sure', '1', 1],
            ['Progress', 'Cancel', 'SpawnDialog', 'Sure', '1', 1], ['Last', 'Finish', 'EndDialog', 'Return', '1', 1], ['Stopped', 'Finish', 'EndDialog', 'Exit', '1', 1]])
        tables['ControlCondition'] = ([('Dialog_', s(72, KEY)), ('Control_', s(50, KEY)), ('Action', s(50, KEY)), ('Condition', s(255, KEY))], [['First', 'Next', 'Disable', 'GREETING = ""'], ['First', 'Next', 'Enable', 'GREETING <> ""']])
        tables['EventMapping'] = ([('Dialog_', s(72, KEY)), ('Control_', s(50, KEY)), ('Event', s(50, KEY)), ('Attribute', s(50))], [['Progress', 'Label', 'ActionText', 'Text'], ['Progress', 'Bar', 'SetProgress', 'Progress']])
    if more: tables.update(more)
    # What is different in one of them: the tables' rows by their names, and the streams.
    if change: change({n: rows for n, (_, rows) in tables.items()}, streams)
    open(os.path.join(folder, name + '.msi'), 'wb').write(database(tables, streams, summary('Small Product', 'x64;1033', guid(0x40000 + number), 2)))

folder = sys.argv[1]
dlls = [open(p, 'rb').read() for p in sys.argv[2:4]]
package(folder, 'one', 1, '1.0.0', dlls)
package(folder, 'two', 2, '2.0.0', dlls, external=True)
package(folder, 'windows', 3, '1.0.0', dlls, dialogs=True)
# Its last deferred action fails: everything goes back, and the action for that runs.
package(folder, 'fails', 4, '1.0.0', dlls, [['Undo', 1281, 'actions64', 'Later'], ['UndoData', 51, 'Undo', 'C:\\undone.txt'], ['Fail', 1025, 'actions64', 'Fail']],
    [['UndoData', None, 3710], ['Undo', None, 3720], ['Fail', None, 5900]])

# Names that lead out of the folder which things are unpacked to, in a cabinet and in packages.
names = ['fine.txt', '../up1.txt', '..\\up2.txt', 'below/../../up3.txt', '/up4.txt', '\\up5.txt', 'C:/up6.txt', 'C:up7.txt', '.. /up8.txt', '.../up9.txt', 'below\\../..\\up10.txt', 'below/one.txt', 'below\\two.txt', 'last.txt']
open(os.path.join(folder, 'names.cab'), 'wb').write(cabinet([('mszip', [(n, n.encode()) for n in names])]))
def named(table, row, column, w):
    def change(rows, streams): rows[table][row][column] = w
    return change
package(folder, 'names1', 0x50 + 1, '1.0.0', dlls, change=named('File', 0, 2, 'UP1.TXT|..\\..\\up11.txt'))
package(folder, 'names2', 0x50 + 2, '1.0.0', dlls, change=named('File', 0, 2, '../../up12.txt'))
package(folder, 'names3', 0x50 + 3, '1.0.0', dlls, change=named('DuplicateFile', 0, 3, '..\\..\\up13.txt'))
package(folder, 'names4', 0x50 + 4, '1.0.0', dlls, change=named('Shortcut', 0, 2, 'UP|..\\..\\..\\..\\..\\..\\up14'))
package(folder, 'names5', 0x50 + 5, '1.0.0', dlls, change=named('IniFile', 0, 1, '..\\..\\up15.ini'))
package(folder, 'names6', 0x50 + 6, '1.0.0', dlls, change=named('Directory', 3, 2, '..\\..\\up16'))

# Packages that have nothing in common with the others: their components' and upgrade codes go by `n`.
def alone(rows, n):
    for i, r in enumerate(rows['Component']): r[1] = guid(0x100000 + 16 * n + i)
    for r in rows['Property']:
        if r[0] == 'UpgradeCode': r[1] = guid(0x21000 + n)
    rows['Upgrade'][0][0] = guid(0x21000 + n)
def step(rows, action, number, condition=None):
    rows['InstallExecuteSequence'][:] = [r for r in rows['InstallExecuteSequence'] if r[0] != action] + [[action, condition, number]]
def component(rows, name): return next(r for r in rows['Component'] if r[0] == name)
FAILS = [['Fail', 1025, 'actions64', 'Fail']], [['Fail', None, 5900]]
def place(rows, streams):
    alone(rows, 0x60)
    rows['DuplicateFile'][0][3] = 'twin.txt'
package(folder, 'place', 0x60, '1.0.0', dlls, change=place)
# An older and a newer one, and the older one is removed after the end of the newer one's installation, or in the middle of it.
def late(rows, streams):
    alone(rows, 0x61)
    rows['DuplicateFile'][0][3] = 'twin.txt'
    component(rows, 'c_sub')[3] |= 16
    step(rows, 'RemoveExistingProducts', 6700)
package(folder, 'late1', 0x61, '1.0.0', dlls, change=late)
package(folder, 'late2', 0x62, '2.0.0', dlls, change=late)
def early(rows, streams):
    alone(rows, 0x63)
    step(rows, 'RemoveExistingProducts', 1501)
package(folder, 'early1', 0x63, '1.0.0', dlls, change=early)
package(folder, 'early2', 0x64, '2.0.0', dlls, *FAILS, change=early)
package(folder, 'early3', 0x64, '2.0.0', dlls, change=early)
# Two packages of one product.
def minor(rows, streams):
    alone(rows, 0x65)
    rows['Property'][0][1] = guid(0x10065)
package(folder, 'minor1', 0x65, '1.0.0', dlls, change=minor)
package(folder, 'minor2', 0x66, '1.0.1', dlls, change=minor)
def keeps(rows, streams):
    alone(rows, 0x67)
    component(rows, 'c_main')[3] |= 128
package(folder, 'keeps', 0x67, '1.0.0', dlls, change=keeps)
# Three cabinets, with one file in all of them, and blocks that are cut where a cabinet ends.
def record(z, plain, number=None): return struct.pack('<IHH', checksum(z) ^ (len(z) | plain << 16), len(z), plain) + z
def one_of_set(number, before, after, folders, files):
    """`folders` has the kind and the blocks, `files` the size, the place, the folder and the name."""
    names = b''.join(n.encode() + b'\0\0' for n in (before, after) if n)
    listed = b''.join(struct.pack('<IIHHHH', size, at, k, (2026 - 1980) << 9 | 12 << 5 | 20, 12 << 11 | 34 << 5, 0x20) + n.encode() + b'\0' for size, at, k, n in files)
    first = 36 + len(names) + 8 * len(folders)
    at, table = first + len(listed), b''
    for kind, blocks in folders: table += struct.pack('<IHH', at, len(blocks), kind); at += sum(map(len, blocks))
    return b'MSCF' + struct.pack('<IIIIIBBHHHHH', 0, at, 0, first, 0, 3, 1, len(folders), len(files), (1 if before else 0) | (2 if after else 0), 0x77, number) + names + table + listed + b''.join(b for _, bs in folders for b in bs)
parts = list(mszip(hello + long_one + b'extra'))
def cut(k): z, n = parts[k]; return record(z[:len(z) // 3], 0), record(z[len(z) // 3:], n)
(a1, a2), (b1, b2) = cut(2), cut(5)
whole = lambda i, j: [record(z, n) for z, n in parts[i:j]]
size = len(long_one)
sets = {'d1.cab': one_of_set(0, None, 'd2.cab', [(0, [record(z, n) for z, n in stored(odd)]), (1, whole(0, 2) + [a1])], [(len(odd), 0, 0, 'odd'), (len(hello), 0, 1, 'hello'), (size, len(hello), 0xFFFE, 'long')]),
    'd2.cab': one_of_set(1, 'd1.cab', 'd3.cab', [(1, [a2] + whole(3, 5) + [b1])], [(size, len(hello), 0xFFFF, 'long')]),
    'd3.cab': one_of_set(2, 'd2.cab', None, [(1, [b2] + whole(6, len(parts)))], [(size, len(hello), 0xFFFD, 'long'), (5, len(hello) + size, 0, 'extra')])}
# Two that name themselves as the next one and as the one before.
rings = {'ring.cab': one_of_set(0, None, 'on.cab', [(1, whole(0, 2) + [a1])], [(size, len(hello), 0xFFFE, 'long')]),
    'on.cab': one_of_set(1, 'ring.cab', 'on.cab', [(1, [a2] + whole(3, 5) + [b1])], [(size, len(hello), 0xFFFF, 'long')]),
    'back.cab': one_of_set(2, 'back.cab', None, [(1, [b2] + whole(6, len(parts)))], [(size, len(hello), 0xFFFD, 'long'), (5, len(hello) + size, 0, 'extra')])}
for name, b in [*sets.items(), *rings.items()]: open(os.path.join(folder, name), 'wb').write(b)
def split(n, media, inside=False):
    def change(rows, streams):
        alone(rows, n)
        for r in rows['File']: r[7] = {'odd': 1, 'hello': 2, 'long': 3, 'extra': 4}[r[0]]
        rows['Media'][:] = [[i + 1, last, None, ('#' if inside else '') + name, None, None] for i, (last, name) in enumerate(media)]
        del streams['cab1']
        if inside: streams.update(sets)
    return change
package(folder, 'split1', 0x68, '1.0.0', dlls, change=split(0x68, [(3, 'd1.cab'), (3, 'd2.cab'), (4, 'd3.cab')]))
# The file is said to be in the last cabinet, and the middle one isn't in the table.
package(folder, 'split2', 0x69, '1.0.0', dlls, change=split(0x69, [(2, 'd1.cab'), (4, 'd3.cab')]))
package(folder, 'split3', 0x6C, '1.0.0', dlls, change=split(0x6C, [(3, 'd1.cab'), (3, 'd2.cab'), (4, 'd3.cab')], True))
package(folder, 'ring', 0x7A, '1.0.0', dlls, change=split(0x7A, [(4, 'ring.cab')]))
package(folder, 'back', 0x7A, '1.0.0', dlls, change=split(0x7A, [(4, 'back.cab')]))
def force(rows, streams):
    alone(rows, 0x6A)
    step(rows, 'InstallExecute', 5200)
    step(rows, 'ForceReboot', 5210, 'NOT AFTERREBOOT')
package(folder, 'force', 0x6A, '1.0.0', dlls, change=force)
# Components with conditions, of which one is asked again at a repair.
def again(rows, streams):
    alone(rows, 0x6B)
    component(rows, 'c_main')[4] = component(rows, 'c_sub')[4] = 'GONE <> "1"'
    component(rows, 'c_sub')[3] |= 64
package(folder, 'again', 0x6B, '1.0.0', dlls, change=again)
# What says that a program is there for others: classes, names, extensions, kinds of content.
C1, A1 = '{0000C001-1111-4222-8333-444455556666}', '{0000A001-1111-4222-8333-444455556666}'
def shown(rows, streams):
    alone(rows, 0x6D)
    streams['Icon.small.ico'] = b'not really an icon'
    for i, a in enumerate(['RegisterClassInfo', 'RegisterExtensionInfo', 'RegisterProgIdInfo', 'RegisterMIMEInfo']):
        rows['InstallExecuteSequence'] += [[a, None, 4600 + i], ['Unr' + a[1:], None, 2700 + i]]
package(folder, 'shown', 0x6D, '1.0.0', dlls, change=shown, more={
    'Class': ([('CLSID', s(38, KEY)), ('Context', s(32, KEY)), ('Component_', s(72, KEY)), ('ProgId_Default', s(255, NULL)), ('Description', s(255, NULL)), ('AppId_', s(38, NULL)), ('FileTypeMask', s(255, NULL)),
        ('Icon_', s(72, NULL)), ('IconIndex', I2 | NULL), ('DefInprocHandler', s(32, NULL)), ('Argument', s(255, NULL)), ('Feature_', s(38)), ('Attributes', I2 | NULL)],
        [[C1, 'LocalServer32', 'c_main', 'Small.Thing.1', 'A small thing', A1, '0,2,FFFF,4D41;2,2,,5354', 'small.ico', 3, '2', '/embed', 'Main', 1]]),
    'AppId': ([('AppId', s(38, KEY)), ('RemoteServerName', s(255, NULL)), ('LocalService', s(255, NULL)), ('ServiceParameters', s(255, NULL)), ('DllSurrogate', s(255, NULL)), ('ActivateAtStorage', I2 | NULL), ('RunAsInteractiveUser', I2 | NULL)],
        [[A1, None, 'SmallService', '-run', None, 1, 1]]),
    'ProgId': ([('ProgId', s(255, KEY)), ('ProgId_Parent', s(255, NULL)), ('Class_', s(38, NULL)), ('Description', s(255, NULL)), ('Icon_', s(72, NULL)), ('IconIndex', I2 | NULL)],
        [['Small.Thing.1', None, C1, 'A small thing', 'small.ico', 1], ['Small.Thing', 'Small.Thing.1', None, 'A small thing', None, None], ['Small.File', None, None, 'A small file', None, None]]),
    'Extension': ([('Extension', s(255, KEY)), ('Component_', s(72, KEY)), ('ProgId_', s(255, NULL)), ('MIME_', s(64, NULL)), ('Feature_', s(38))], [['smallfile', 'c_main', 'Small.File', 'small/file', 'Main']]),
    'Verb': ([('Extension_', s(255, KEY)), ('Verb', s(32, KEY)), ('Sequence', I2 | NULL), ('Command', s(255, NULL)), ('Argument', s(255, NULL))], [['smallfile', 'print', 3, '&Print', '/p "%1"'], ['smallfile', 'view', 1, None, '"%1"']]),
    'MIME': ([('ContentType', s(64, KEY)), ('Extension_', s(255)), ('CLSID', s(38, NULL))], [['small/file', 'smallfile', C1]]),
    'Icon': ([('Name', s(72, KEY)), ('Data', STREAM)], [['small.ico', 1]])})
