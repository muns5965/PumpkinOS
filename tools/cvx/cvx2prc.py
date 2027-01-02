#!/usr/bin/env python3
"""Wraps a CellVic application (.cvx) and the runtime into a Palm PRC.

    python3 cvx2prc.py runtime.bin app.cvx app.prc [data.cvd ...]

The .cvd files go into the PRC; their tables are made when it first runs.
"""
import os
import struct
import sys

def die(msg):
    sys.exit('cvx2prc: ' + msg)


def program(d):
    """Finds the a.out header (OMAGIC). A loader of a length which varies comes
    before it; the file header at 0x14 says where the resources start, which is
    after the program and its relocations."""
    if len(d) < 0x40:
        die('not a CellVic application')
    res_at = struct.unpack_from('>I', d, 0x14)[0]
    for at in range(0x40, min(len(d) - 32, 0x1000), 2):
        magic, text, data, bss, _, entry, trsize, drsize = struct.unpack_from('>8I', d, at)
        if magic == 0x20107 and not entry and at + 32 + text + data + trsize + drsize <= res_at:
            return at + 32, text, data, bss, trsize, drsize
    die('no program found: not a CellVic application')


def check_cvd(path):
    """The table file as it is, after seeing that all of it reads."""
    d = open(path, 'rb').read()
    try:
        fields, at = struct.unpack_from('<I', d, 20)[0], 24
        assert 0 < fields <= 32
        for _ in range(fields):
            assert d[at + 22] <= 3
            at += 23
        records, at = struct.unpack_from('<I', d, at + 1)[0], at + 5
        for _ in range(records):
            n, at = d[at], at + 1
            assert n <= 32
            for _ in range(n):
                kind, size = d[at + 1], struct.unpack_from('<I', d, at + 2)[0]
                assert kind <= 3 and size <= 16000 and (kind > 1 or size == 2 << kind)
                at += 6 + size
        assert at == len(d)
    except (AssertionError, IndexError, struct.error):
        die('%s: not a CVD file this can read' % path)
    if len(d) > 65000:
        die('%s: larger than one resource holds' % path)
    return d


def main(code_path, cvx_path, prc_path, cvd_paths=()):
    code = open(code_path, 'rb').read()
    d = open(cvx_path, 'rb').read()
    start, text, data, bss, trsize, drsize = program(d)
    relocs = d[start + text + data: start + text + data + trsize + drsize]
    res = d[struct.unpack_from('>I', d, 0x14)[0]:]
    if text + data > 0x80000 or trsize + drsize > 0xfff0:
        die('too large program')

    # resource directory: 4 zero bytes, then {kind, id, size, offset, 0}
    forms, pictures, menus = [], [], []
    at = 4
    while at + 16 <= len(res):
        kind, ident, size, off = struct.unpack_from('>HHII', res, at)
        if not kind:
            break
        if kind in (50, 52):        # 52: dialog boxes, laid out like forms
            forms.append((ident, res[off:off + size]))
        if kind == 51:
            menus.append((ident, res[off:off + size]))
        if kind == 55:
            pictures.append((ident, res[off:off + size]))
        at += 16
    ids = [i for i, _ in forms]
    if len(ids) != len(set(ids)):   # both kinds are looked up by number alone
        die('a form and a dialog box have the same number')
    if not forms:
        die('no form resource')

    named = d[struct.unpack_from('>I', d, 4)[0] - 0x70000:]
    name = named.split(b'\0')[0].decode('cp949', 'replace')
    version = named[:64].split(b'\0')[1:]
    version = next((v for v in version if v), b'')
    title = ('Cv ' + name).encode('cp949', 'replace')[:31]
    creator = ('Cv' + (name + 'xx')[:2]).encode('ascii', 'replace')[:4]
    app_id = struct.unpack_from('>I', d, 0)[0]
    meta = struct.pack('>6I', text, data, bss, trsize, drsize, app_id)
    entries = [(b'code', 0, struct.pack('>4I', 4, 4, 0, 0)), (b'code', 1, code),
               (b'tAIN', 1000, title + b'\0'),
               (b'CVXm', 1000, meta),
               *([(b'tver', 1000, version[:15] + b'\0')] if version.startswith(b'Ver') else []),
               (b'CVXr', 1000, relocs)] + [(b'CVXf', i, blob) for i, blob in forms]
    # a resource stops short of 64 KB: the program goes in 32 KB pieces
    image = d[start:start + text + data]
    entries += [(b'CVXt', 1000 + i, image[at:at + 0x8000])
                for i, at in enumerate(range(0, len(image), 0x8000))]
    entries += [(b'CVXb', i, blob) for i, blob in pictures]
    entries += [(b'CVXn', i, blob) for i, blob in menus]
    entries += [(b'CVXd', 1000 + i, check_cvd(path)) for i, path in enumerate(cvd_paths)]
    # optional colours, one line each:
    #   checksum WxH rrggbb*16          pictures of 16 greys (checksum 0: any)
    #   area x1 y1 x2 y2 white|black rrggbb
    #   area x1 y1 x2 y2 text rrggbb    (behind text drawn at a point in there)
    if os.environ.get('CVX_COLORS'):
        pics, areas = [], []
        for line in open(os.environ['CVX_COLORS']):
            f = line.split('#')[0].split()
            if not f:
                continue
            if f[0] == 'area':
                assert len(f) == 7 and f[5] in ('white', 'black', 'text'), line
                areas.append(struct.pack('>5B', *map(int, f[1:5]), ('white', 'black', 'text').index(f[5])) + bytes.fromhex(f[6]))
            else:
                assert len(f) == 18, line
                w, h = map(int, f[1].split('x'))
                pics.append(struct.pack('>HBB', int(f[0]), w, h) + bytes.fromhex(''.join(f[2:])))
        assert len(pics) <= 23, 'too many coloured pictures'
        entries.append((b'CVXp', 1000, struct.pack('>HH', len(pics), len(areas)) + b''.join(pics + areas)))
    head = title.ljust(32, b'\0') + struct.pack('>HHIIIIII4s4sIIH', 1, 1, 0, 0, 0, 0, 0, 0,
                                               b'appl', creator, 0, 0, len(entries))
    off = 78 + 10 * len(entries) + 2
    index = body = b''
    for t, i, blob in entries:
        index += struct.pack('>4sHI', t, i, off + len(body))
        body += blob
    open(prc_path, 'wb').write(head + index + b'\0\0' + body)
    print('%s: program %d+%d+%d bytes, %d relocations, %d form(s)'
          % (prc_path, text, data, bss, len(relocs) // 8, len(forms)))


if __name__ == '__main__':
    if len(sys.argv) < 4:
        die(__doc__)
    main(*sys.argv[1:4], sys.argv[4:])
