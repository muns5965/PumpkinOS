#!/usr/bin/env python3
"""A Memo Pad database with CP949 text, like one from a Korean Palm."""
import struct, sys
memos = [
    "한글 메모 시험\nPumpkinOS에서 팜 메모장이 한글을 보여 줍니다. 긴 줄은 낱말 단위로 줄바꿈되고, 한 글자가 반으로 잘리지 않아야 합니다.\n\n가나다라마바사 아자차카타파하\nABC 123 ①②③ ㄱㄴㄷ ㅏㅑㅓ\n똠방각하 펲시콜라 뷁",
    "장보기 목록\n사과, 우유 2개, 달걀",
    "Plain English memo\nNothing special here.",
    "띄어쓰기없이아주길게이어지는한글문장도화면너비에서글자단위로잘려야합니다가나다라마바사아자차카타파하",
]
recs = [m.encode("cp949") + b"\0" for m in memos]
cats = [b"Unfiled", b"Business", b"Personal"] + [b""] * 13
app = struct.pack(">H", 0) + b"".join(c.ljust(16, b"\0") for c in cats) + bytes(range(16)) + b"\x0f\0" + struct.pack(">HBB", 0, 0, 0)
head = 78 + 8 * len(recs) + 2
off = head + len(app)
now = 3900000000
out = b"MemoDB".ljust(32, b"\0") + struct.pack(">HHIIIIII4s4sIIH", 0, 0, now, now, 0, 0, head, 0, b"DATA", b"memo", 0, 0, len(recs))
for i, r in enumerate(recs):
    out += struct.pack(">I", off) + bytes([0]) + (i + 1).to_bytes(3, "big")
    off += len(r)
open(sys.argv[1], "wb").write(out + b"\0\0" + app + b"".join(recs))
