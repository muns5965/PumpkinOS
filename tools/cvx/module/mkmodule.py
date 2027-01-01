#!/usr/bin/env python3
"""mkmodule.py version module.bin runtime.bin CellVic.prc [colors ...]: the
module application, with the runtime and the colours as its resources. A
colour file names its program in a line "# app <id in hex>"."""
import struct
import sys

version = int(sys.argv[1])
code, runtime = open(sys.argv[2], 'rb').read(), open(sys.argv[3], 'rb').read()
entries = [(b'code', 0, struct.pack('>4I', 4, 4, 0, 0)), (b'code', 1, code),
           (b'tAIN', 1000, '셀빅'.encode('cp949') + b'\0'), (b'CVXR', 1000, runtime)]
count = 0
for path in sys.argv[5:]:
    app, pics, areas = None, [], []
    for line in open(path):
        if line.startswith('# app '):
            app = int(line.split()[2], 16)
        f = line.split('#')[0].split()
        if not f:
            continue
        if f[0] == 'area':
            areas.append(struct.pack('>5B', *map(int, f[1:5]), ('white', 'black', 'text').index(f[5])) + bytes.fromhex(f[6]))
        else:
            w, h = map(int, f[1].split('x'))
            pics.append(struct.pack('>HBB', int(f[0]), w, h) + bytes.fromhex(''.join(f[2:])))
    if app is not None:
        entries.append((b'CVCC', 1000 + count, struct.pack('>IHH', app, len(pics), len(areas)) + b''.join(pics + areas)))
        count += 1
head = b'CellVic'.ljust(32, b'\0') + struct.pack('>HHIIIIII4s4sIIH', 1, version, 0, 0, 0, 0, 0, 0,
                                                 b'appl', b'CvMd', 0, 0, len(entries))
off = 78 + 10 * len(entries) + 2
index = body = b''
for t, i, blob in entries:
    index += struct.pack('>4sHI', t, i, off + len(body))
    body += blob
open(sys.argv[4], 'wb').write(head + index + b'\0\0' + body)
