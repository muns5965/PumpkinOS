#!/usr/bin/env python3
"""Changes the font of an open memo with Options > Font to each of the seven
fonts and checks that the text and the lines are still drawn.

    test_fonts.py [name ...]
"""
import concurrent.futures, os, shutil, subprocess, sys
from PIL import Image

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "out")
os.makedirs(out, exist_ok=True)
FONT = {n: 97 + round(i * 30.5) for i, n in enumerate(("std", "bold", "largebold", "mono6x10", "mono8x14", "mono16x16", "mono8x16"))}
SHORT = "A한B글C\\n가나다라마바사아자차카타파하\\n홍익인간"
LONG = "\\n".join(f"{i} 한글 memo" for i in range(1, 21))
# rows of ruled lines and dark pixels: another font, or Korean drawn as Latin
# letters, gives other numbers
WANT = {"std": (22, 1529), "bold": (22, 2164), "largebold": (16, 2300), "mono6x10": (48, 1036), "mono8x14": (34, 1420),
        "mono16x16": (30, 1599), "mono8x16": (30, 1476), "long_end": (48, 4000)}
def choose(font, first):  # the menu bar opens with the menu that was used last
    return ["tap 50 10", "wait 700"] + (["tap 190 12", "wait 700"] if first else []) + ["tap 190 34", "wait 900", f"tap {FONT[font]} 247", "wait 400", "tap 50 293", "wait 900"]

tests = {n: (SHORT, ["mono8x14" if n == "std" else "std", n]) for n in FONT}
# the text gets shorter while the end of it is on the screen
tests["long_end"] = (LONG, ["largebold", "END", "mono6x10"])


def run(name, text, fonts):
    script = os.path.join(out, f"font_{name}.txt")
    lines = ["wait 6000", "tap 294 512", "wait 2500", "tap 37 305", "wait 700", "tap 101 465", "wait 500", "text " + text, f"wait {1500 + len(text) * 50}"]
    for i, f in enumerate(fonts): lines += ["tap 312 270", "wait 250"] * 25 if f == "END" else choose(f, i == 0)
    with open(script, "w") as f: f.write("\n".join(lines) + "\n")
    prc = os.path.join(out, f"font_{name}.prc")
    shutil.copy(os.path.join(here, "../../vfs/app_install/MemoPad.prc"), prc)
    env = dict(os.environ, PALM_LANG="ko_KR.UTF-8", FROM_LAUNCHER="1", TYPING=script)
    p = subprocess.run([os.path.join(here, "run_prc.sh"), prc, os.environ.get("SECS", "62" if name == "long_end" else "34")], env=env, capture_output=True, text=True)
    os.remove(prc)
    im = Image.open(os.path.join(out, f"font_{name}.png")).convert("L").crop((0, 30, 304, 288))
    px = im.load()
    rows = [[px[x, y] for x in range(im.width)] for y in range(im.height)]
    ruled = sum(sum(150 < v < 240 for v in r) > im.width * 0.4 for r in rows)
    ink = sum(v < 100 for r in rows for v in r)
    ok = p.returncode == 0 and abs(ruled - WANT[name][0]) <= 2 and abs(ink - WANT[name][1]) < WANT[name][1] * (0.3 if name == "long_end" else 0.03)
    print(("PASS" if ok else "FAIL") + f": font {name}, {ruled} lines, {ink} dark pixels", flush=True)
    return ok

subprocess.run(["cc", "-shared", "-fPIC", "-o", f"{out}/typing.so", f"{here}/typing.c", "-ldl", "-lSDL2"], check=True)
jobs = [(n, *t) for n, t in tests.items() if not sys.argv[1:] or n in sys.argv[1:]]
with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("JOBS", 8))) as pool:
    ok = list(pool.map(lambda j: run(*j), jobs))
print(f"{sum(ok)} of {len(ok)} font tests pass")
sys.exit(0 if all(ok) else 1)
