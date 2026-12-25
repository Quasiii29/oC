"""Programs that are wrong in one place: a name that does not exist, put somewhere into a program
of tests/parity or examples. The compiler must reject every one of them. It used to ignore what
stood in front of the dot in a call, in an array's length, and an assignment to an unknown name."""

import glob
import os
import random
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOKEN = re.compile(r'//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|\d[\w.]*|\.\.'
                   r'|[-+*/%<>=!&|^]=|&&|\|\||->|=>|<<|>>|\S')
STD = re.compile(r'^import "(?:\.\./)*std/', re.M)
FORMS = ["zz.", "zz", ".zz", "(zz)", "[zz]", "+ zz", ", zz", "as zz", ".as(zz)", "<zz>", "(zz, 1)", "!zz",
         "{ zz }", "zz;", ": zz", "..zz", "= zz", "&zz", "zz = 1;"]


def load():
    out = []
    for name in sorted(glob.glob(os.path.join(ROOT, "tests", "parity", "*.oc")) + glob.glob(os.path.join(ROOT, "examples", "*.oc"))):
        with open(name, encoding="utf-8-sig") as f:
            src = STD.sub('import "std/', f.read())
        if len(src) < 12000 and not re.search(r'^import "(?!std/)', src, re.M):
            out.append(src)
    return out


PROGRAMS = load()


def generate(seed):
    rnd = random.Random(seed)
    while True:
        src = rnd.choice(PROGRAMS)
        at = rnd.choice([m.start() for m in TOKEN.finditer(src) if not m[0].startswith("//")])
        form = rnd.choice(FORMS)
        if form in ("zz", ", zz") and re.search(r"\benum\s+\w+\s*\{[^}]*$", src[:at]):
            continue # one more variant
        if form == ", zz" and re.search(r"\bfor\s+\w+\s*$", src[:at]):
            continue # for index, value in: right if nothing uses it
        if form == "<zz>" and re.search(r"\b(fn|struct)\s+\w+\s*$", src[:at]):
            continue # generic, and right if nothing uses it
        if form == "as zz" and re.search(r'^import\s+"[^"]*"\s*\Z', src[:at], re.M):
            continue # a named import, and right if nothing uses that file
        return src[:at] + " " + form + " " + src[at:]
