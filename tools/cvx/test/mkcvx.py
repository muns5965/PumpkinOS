#!/usr/bin/env python3
"""Wraps the code of a test program as a CellVic .cvx: mkcvx.py code.bin out.cvx ID name"""
import struct
import sys

code = open(sys.argv[1], 'rb').read()
code += b'\0' * (-len(code) & 3)
name = sys.argv[4].encode('cp949') + b'\0'
name += b'\0' * (-len(name) & 3)
aout = struct.pack('>8I', 0x20107, len(code), 0, 0, 0, 0, 0, 0) + code
res_at = 0x60 + len(aout)
head = sys.argv[3].encode('ascii')[:4] + struct.pack('>I', 0x70000 + 0x20) + b'\0' * 12
head += struct.pack('>I', res_at)
head = head.ljust(0x20, b'\0') + name
head = head.ljust(0x60, b'\0')
form = b'\0' * 48
# 4 zero bytes, one entry of the directory, its end
res = b'\0' * 4 + struct.pack('>HHIII', 50, 1000, len(form), 36, 0) + b'\0' * 16 + form
open(sys.argv[2], 'wb').write(head + aout + res)
