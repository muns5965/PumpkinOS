#!/usr/bin/env python3
"""Types into Memo Pad as an Android keyboard does and checks the bytes that
end up in the database. Run after the desktop build and MemoPad are made.

    test_typing.py [name ...]     only the tests with these names
"""
import concurrent.futures, glob, os, shutil, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "out")
# Memo Pad is opened from the Launcher: started directly it hid a bug
MEMO, KEYBOARD, NEW, DONE = "tap 294 512", "tap 101 465", "tap 37 305", "tap 28 305"


class Keyboard:
    """What SDLInputConnection sends for each change of the keyboard's text."""
    def __init__(self): self.sent, self.lines = "", []
    def set(self, text):
        n = 0
        while n < min(len(text), len(self.sent)) and text[n] == self.sent[n]: n += 1
        if len(self.sent) > n: self.lines.append(f"bs {len(self.sent) - n}")
        if text[n:]: self.lines.append("text " + utf8java(text[n:]).replace("\n", "\\n"))
        self.sent = text
        return self
    def steps(self, *texts):
        for t in texts: self.set(t)
        return self
    def do(self, line):
        self.lines.append(line); return self
    def tap(self, x, y):  # the app restarts the keyboard's input: a new text
        self.sent = ""; return self.do(f"tap {x} {y}")


def utf8java(s):  # JNI's UTF-8 has emoji as two surrogates of three bytes
    b = s.encode("utf-16-le", "surrogatepass")
    return "".join(chr(b[i] | b[i + 1] << 8) for i in range(0, len(b), 2))

K = Keyboard
long = "여러 줄 붙여넣기 시험입니다. ABC 123, 한글과 English가 섞인 긴 문장을 한 번에 넣습니다.\n둘째 줄 가나다라마바사\n셋째 줄 끝"
tests = {
    "guest": (K().steps("guest", "guestㅎ", "guest하", "guest한", "guest한ㄱ", "guest한그", "guest한글"), "guest한글"),
    "paste_mixed": (K().set("A한B글C"), "A한B글C"),
    "delete_hangul": (K().steps("guest한글", "guest한", "guest"), "guest"),
    "delete_mixed": (K().steps("a한b글c", "a한b글", "a한b", "a한"), "a한"),
    "delete_old_text": (K().set("가나a다").do("wait 300").tap(300, 200).do("bs 1").do("bs 1"), "가나"),
    "arrows": (K().set("가b나").do("key left").do("key left").do("text X").do("key left").do("key left").do("text Y").do("key right").do("text Z"), "Y가ZXb나"),
    "tap_while_composing": (K().steps("abc한글ㅎ").tap(2, 40).steps("ㄱ", "가"), "가abc한글ㅎ"),
    "tap_between": (K().set("한글한글").tap(26, 40).steps("a"), "한a글한글"),
    "paste": (K().set(long), long),
    "emoji": (K().steps("guest", "guest\U0001F600", "guest", "gues"), "gues"),
    "emoji_between": (K().steps("한\U0001F600글", "한\U0001F600", "한", ""), None),
    "unknown_composing": (K().steps("abc", "abc\u119e", "abc\u119e\u119e", "abc나"), "abc나"),
    # Options, Font, the fourth one: the text stays and the cursor is where the
    # new font has it: after the second of two characters, 6 and 6 wide.
    # The wait lets the text be drawn first: a tap released before the app has
    # seen it go down (nothing a finger does) does not open the menu
    "font_change": (K().set("한글한글").do("wait 500").do("tap 50 10").do("wait 700").do("tap 190 12").do("wait 700").do("tap 190 34")
        .do("wait 900").do("tap 198 247").do("wait 400").do("tap 50 293").do("wait 900").tap(32, 38).steps("a", "a나"), "한글a나한글"),
    # the large font that is not bold has syllables 12 wide: a tap after the
    # second one puts the cursor between the second and the third
    "large_cursor": (K().set("한글한글").do("wait 500").do("tap 50 10").do("wait 700").do("tap 190 12").do("wait 700").do("tap 190 34")
        .do("wait 900").do("tap 138 247").do("wait 400").do("tap 50 293").do("wait 900").tap(54, 42).steps("a", "a나"), "한글a나한글"),
    # the back arrow of the input area: the app gets a virtual key, which types
    # and deletes nothing
    "back_arrow": (K().set("한글").do("wait 300").do("tap 130 465").do("wait 300").steps("한글a"), "한글a"),
    "enter": (K().steps("한글\n", "한글\nab"), "한글\nab"),
    "replace_word": (K().steps("guest hangul", "guest 한글"), "guest 한글"),
}


def run(name, kb, want, lang="ko_KR.UTF-8"):
    script = os.path.join(out, f"typing_{name}.txt")
    lines = ["wait 6000", MEMO, "wait 2500", NEW, "wait 700", KEYBOARD, "wait 500"] + kb.lines + ["wait 6000" if name == "paste" else "wait 700"]
    empty = want is None
    if empty: lines += ["text x"]; want = "x"
    lines += [DONE, "wait 1500"]
    with open(script, "w", encoding="utf-8", errors="surrogatepass") as f: f.write("\n".join(lines) + "\n")
    env = dict(os.environ, PALM_LANG=lang, FROM_LAUNCHER="1", TYPING=script)
    prc = os.path.join(out, f"typing_{name}.prc")
    shutil.copy(os.path.join(here, "../../vfs/app_install/MemoPad.prc"), prc)
    p = subprocess.run([os.path.join(here, "run_prc.sh"), prc, "24" if name in ("font_change", "large_cursor", "paste") else "17"], env=env, capture_output=True, text=True)
    d = p.stdout.split("run directory: ")[1].split("\n")[0]
    os.remove(prc)
    recs = []
    for f in sorted(glob.glob(f"{d}/vfs/app_storage/MemoDB_*/*")): 
        b = open(f, "rb").read()
        recs.append((os.path.basename(f), b))
    want_b = want.encode("cp949")
    # Memo Pad may capitalize the first letter, as on a Palm. The second bytes of
    # CP949 can be letters too, so the text is compared, not the bytes
    ok = any(b.rstrip(b"\0").decode("cp949", "replace").lower() == want.lower() for _, b in recs) and "panic" not in p.stdout
    print(("PASS" if ok else "FAIL") + f": {name}", flush=True)
    if not ok:
        print("   want", want_b)
        for n, b in recs:
            if n[0].isdigit() or n[0] in "ABCDEF": print("   got ", n, b.rstrip(b"\0")[:200], b.rstrip(b"\0").decode("cp949", "replace")[:80])
    return ok

jobs = [(n, *t) for n, t in tests.items()]
# Korean must not depend on the phone's language
jobs += [("lang_" + l[:5].rstrip("."), *tests["guest"], l) for l in ("en_US.UTF-8", "ko.UTF-8", "ko_US.UTF-8")]
if sys.argv[1:]: jobs = [j for j in jobs if j[0] in sys.argv[1:]]
# mostly waiting, so several run at once
subprocess.run(["cc", "-shared", "-fPIC", "-o", f"{out}/typing.so", f"{here}/typing.c", "-ldl", "-lSDL2"], check=True)
with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("JOBS", 8))) as pool:
    ok = list(pool.map(lambda j: run(*j), jobs))
print(f"{sum(ok)} of {len(ok)} typing tests pass")
sys.exit(0 if all(ok) else 1)
