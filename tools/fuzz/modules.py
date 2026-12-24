"""Programs of several files. The model knows which names each file sees (docs/syntax.html, chapter 10):
it says what a program prints, or which errors the compiler must report, and for every use of a name
in which file the declaration is that it means."""

import copy
import json
import posixpath
import random
import re

# Names mean the same thing in every file or something else in each: n0 is a function here and an enum
# there. g0 is always a generic struct, h0 a generic function. str_eq is also a function of std/str.oc.
KINDS = ["fn", "let", "struct", "enum"]
PATHS = ["x.oc", "y.oc", "a/x.oc", "a/y.oc", "b/x.oc", "b/c/x.oc", "b/c/y.oc"]
STD = "std/str.oc"
TYPES = {"struct", "enum"}
BEFORE_DOT = {"enum", "let"}
# What a declaration cannot have the name of, if an imported file offers it.
CLASH = {"fn": {"fn", "let", "struct"}, "let": set(KINDS), "struct": set(KINDS), "enum": {"let", "struct", "enum"}}


class File:
    def __init__(self, path):
        self.path = path
        self.imports = []   # [file, passed on with `pub`, name or None]
        self.decls = {}     # name -> (kind, public)
        self.uses = []      # [form, name of an import or None, name, type argument: the same pair or None]
        self.own_main = False


def loaded(files):
    """The files of the program: those that the first one reaches."""
    out, todo = [], [0]
    while todo:
        i = todo.pop()
        if i not in out:
            out.append(i)
            todo += [j for j, _, _ in files[i].imports]
    return sorted(out)


def passed_on(files, todo):
    """The files in todo and those whose names they pass on."""
    out = []
    while todo:
        j = todo.pop(0)
        if j not in out:
            out.append(j)
            todo += [k for k, public, _ in files[j].imports if public]
    return out


def sees(files, i):
    return [j for j in passed_on(files, [j for j, _, name in files[i].imports if name is None]) if j != i]


def clashes(files, i):
    """The names that file i declares although an imported file offers them."""
    return [name for name, (kind, _) in files[i].decls.items()
            if any(name in files[j].decls and files[j].decls[name][1] and files[j].decls[name][0] in CLASH[kind] for j in sees(files, i))]


def lookup(files, i, module, name, want):
    """What a name in file i means, as one of the kinds in want: the file that declares it, an error
    (its kind, the name, and the file for a missing import), or None if the program has no such
    declaration."""
    def has(j):
        return name in files[j].decls and files[j].decls[name][0] in want

    def offers(js):
        return [j for j in js if has(j) and files[j].decls[name][1]]

    if module:
        target = next(j for j, _, n in files[i].imports if n == module)
        found = offers(passed_on(files, [target]))
        if len(found) == 1:
            return found[0]
        return ("two" if found else "private" if has(target) else "not public", name, None)
    if has(i):
        return i
    found = offers(sees(files, i))
    if found:
        return found[0] if len(found) == 1 else ("two", name, None)
    if want == BEFORE_DOT: # an enum is the likelier one
        as_enum = lookup(files, i, None, name, {"enum"})
        return as_enum if as_enum is not None else lookup(files, i, None, name, {"let"})
    public = offers(loaded(files))
    if len(public) > 1:
        return "declared twice", name, None
    if public:
        named = any(public[0] in passed_on(files, [j]) for j, _, n in files[i].imports if n)
        return ("needs the import's name", name, None) if named else ("not imported", name, public[0])
    return ("private", name, None) if any(has(j) for j in loaded(files)) else None


def lookups(form):
    """The kinds of declaration that each occurrence of the name in a use can mean."""
    return {"call": [{"fn"}], "generic call": [{"fn"}], "constant": [{"let"}], "variant": [BEFORE_DOT],
            "match": [TYPES, BEFORE_DOT, {"enum"}], "literal": [TYPES, {"struct"}], "generic": [TYPES, {"struct"}],
            "type": [TYPES], "public type": [TYPES], "public field": [TYPES], "hidden": [], "taken": []}[form]


def meaning(files, i, use):
    """The file whose declaration a use means, a list of errors, or None if the use makes no sense."""
    form, module, name, arg = use
    found = [lookup(files, i, module, name, want) for want in lookups(form)]
    if form == "hidden":
        return i
    if form == "taken":
        return [("name of an import", module, None)]
    errors = [f for f in found if isinstance(f, tuple)]
    if arg:
        inner = meaning(files, i, ["literal", arg[0], arg[1], None])
        if inner is None:
            return None
        errors += inner if isinstance(inner, list) else []
    if None in found or len(set(f for f in found if not isinstance(f, tuple))) > 1:
        return None
    if form == "variant" and not errors and files[found[0]].decls[name][0] != "enum":
        return None
    if form in ("match", "literal", "generic") and not errors:
        if files[found[0]].decls[name][0] != ("enum" if form == "match" else "struct"):
            return None
    if form in ("public type", "public field") and found[0] == i and not files[i].decls[name][1]:
        errors.append(("private in public", name, None))
    return errors or found[0]


def clean(files):
    """Without the uses that make no sense, after a change."""
    for i in range(len(files)):
        modules = {n for _, _, n in files[i].imports if n}
        files[i].uses = [u for u in files[i].uses if (u[1] is None or u[1] in modules) and (not u[3] or u[3][0] is None or u[3][0] in modules)
                         and (i not in loaded(files) or meaning(files, i, u) is not None)]
    return files


def generate(seed):
    rnd = random.Random(seed)
    n = rnd.randint(2, 6)
    calm = rnd.random() < 0.6   # fewer names and more `pub`: often a program without errors
    names = ["n%d" % k for k in range(rnd.randint(2, 5))] + ["g0", "h0", "str_eq"]
    files = [File(p) for p in ["app.oc"] + rnd.sample(PATHS, n - 1)] + [File(STD)]
    files[n].decls["str_eq"] = ("fn", True)
    for i, f in enumerate(files[:n]):
        free = ["m0", "m1", "m2", "m3"]
        rnd.shuffle(free)
        for j in rnd.sample(range(n + 1), n + 1):
            again = rnd.random() < 0.05
            if (j != i and rnd.random() < (0.35 if i else 0.6)) or (j != i and again):
                for _ in range(2 if again else 1):
                    name = free.pop() if free and rnd.random() < 0.4 else None
                    f.imports.append([j, name is None and rnd.random() < 0.3, name])
        for name in names:
            if rnd.random() < 0.5:
                kind = {"g": "struct", "h": "fn", "s": "fn"}.get(name[0]) or rnd.choice(KINDS)
                f.decls[name] = (kind, rnd.random() < (0.4 if calm else 0.6))
        f.own_main = i > 0 and rnd.random() < 0.2
    for i in loaded(files) if calm else ():
        for name in clashes(files, i):
            if i != n and rnd.random() < 0.97:
                del files[i].decls[name]
    for i in loaded(files):
        if i == n:
            continue
        f = files[i]
        modules = [m for _, _, m in f.imports if m]

        def pick(wanted):
            """A name for a use, mostly one that some declaration of the wanted kind has."""
            known = sorted({m for g in files for m, d in g.decls.items() if d[0] in wanted} or names)
            return [rnd.choice(modules) if modules and rnd.random() < 0.45 else None, rnd.choice(known)]

        for _ in range(rnd.randint(1, 3 if calm else 7)):
            for _ in range(8 if calm else 1): # a calm program mostly uses names that it can use
                form = rnd.choice(["call"] * 3 + ["constant"] * 2 + ["variant"] * 2 + ["match", "literal", "literal", "generic", "generic call",
                                   "type", "public type", "public field", "hidden"] + ["taken"] * (modules != [] and rnd.random() < 0.2))
                module, name = pick(lookups(form)[-1] if lookups(form) else KINDS)
                if form == "literal" and name == "g0":
                    form = "generic"
                if form == "call" and name == "h0":
                    form = "generic call"
                if form in ("generic", "generic call"):
                    name = "g0" if form == "generic" else "h0"
                if name == "g0" and form != "generic" or form == "taken" and not module:
                    continue
                arg = pick({"struct"}) if form == "generic" and rnd.random() < 0.5 else None
                if arg and arg[1] == "g0":
                    arg = None
                use = [form, None if form == "hidden" else module, name, arg]
                known = meaning(files, i, use)
                if known is not None and (not isinstance(known, list) or not calm or rnd.random() < 0.05):
                    f.uses.append(use)
                    break
    return files


# --- the text of a program ----------------------------------------------------------------------

def declaration(name, kind, public, i):
    text = {"fn": "fn %s() -> i64 { return %d; }" % (name, 200 + i), "let": "let %s: i64 = %d;" % (name, 100 + i),
            "struct": "struct %s { v%d: i64 }" % (name, i),
            "enum": "enum %s { %sV }" % (name, "".join("A%d, " % k for k in range(i)))}[kind]
    if name == "g0":
        text = "struct g0<T> { w%d: T }" % i
    if name == "h0":
        text = "fn h0<T>(x: T, n: i64) -> i64 { return n + %d; }" % (500 + i)
    return ("pub " if public else "") + text


def use_text(files, i, k):
    """(top-level text, statement, what it adds to t) of use k of file i. A use with an error still
    has to look right: any file stands for the one that the name does not have."""
    form, module, name, arg = files[i].uses[k]
    j = meaning(files, i, files[i].uses[k])
    j = i if isinstance(j, list) else j
    q = (module + "." if module else "") + name
    if form == "call" and files[j].path == STD:
        return "", 'if %s("a", "a") { t = t + 7; }' % q, 7
    if form == "call":
        return "", "t = t + %s();" % q, 200 + j
    if form == "generic call":
        return "", 't = t + %s<string>("a", 1);' % q, 501 + j
    if form == "constant":
        return "", "t = t + %s;" % q, 100 + j
    if form == "variant":
        return "", "t = t + %s.V.as(i64);" % q, j
    if form == "match":
        return "", "{ let e: %s = %s.V; match e { %s.V => { t = t + 1; } _ => { t = t + 1000; } } }" % (q, q, q), 1
    if form == "literal":
        return "", "{ let s: %s = %s { v%d: 3 }; t = t + s.v%d; }" % (q, q, j, j), 3
    if form == "generic" and arg:
        a = (arg[0] + "." if arg[0] else "") + arg[1]
        v = meaning(files, i, ["literal", arg[0], arg[1], None])
        v = i if isinstance(v, list) else v
        return "", "{ let b: %s<%s> = %s<%s> { w%d: %s { v%d: 4 } }; t = t + b.w%d.v%d; }" % (q, a, q, a, j, a, v, j, v), 4
    if form == "generic":
        return "", "{ let b: %s<i64> = %s<i64> { w%d: 5 }; t = t + b.w%d; }" % (q, q, j, j), 5
    if form == "type":
        return "fn take%d(x: *%s) -> i32 { return 1; }\n" % (k, q), "", 0
    if form == "public type":
        return "pub fn give%d_%d(x: *%s) -> i32 { return 1; }\n" % (i, k, q), "", 0
    if form == "public field":
        return "pub struct Keep%d_%d { x: *%s }\n" % (i, k, q), "", 0
    if form == "hidden":
        return "", "{ let %s: i64 = 6; t = t + %s; }" % (name, name), 6
    return "", "{ let %s: i64 = 1; t = t + %s; }" % (module, module), 1


def runs(files, i):
    """The files whose run function that of file i calls, with the name of the import."""
    out = {}
    for j, _, name in files[i].imports:
        if j > i and files[j].path != STD:
            out.setdefault(j, name)
    return sorted(out.items())


def render(files):
    """path -> text of every file of the program."""
    out = {}
    for i in loaded(files):
        f = files[i]
        if f.path == STD:
            continue
        text = ""
        for j, public, name in f.imports:
            path = STD if files[j].path == STD else posixpath.relpath(files[j].path, posixpath.dirname(f.path) or ".")
            text += '%simport "%s"%s;\n' % ("pub " if public else "", path, " as " + name if name else "")
        text += "".join(declaration(name, kind, public, i) + "\n" for name, (kind, public) in f.decls.items())
        uses = [use_text(files, i, k) for k in range(len(f.uses))]
        text += "".join(top for top, _, _ in uses)
        text += "pub fn run%d() {\n    let mut t: i64 = 0;\n" % i + "".join("    %s\n" % s for _, s, _ in uses if s) + "    print(t);\n"
        text += "".join("    %srun%d();\n" % (name + "." if name else "", j) for j, name in runs(files, i)) + "}\n"
        if i == 0:
            text += "fn main() { run0(); }\n"
        elif f.own_main:
            text += 'fn main() { print("not this main"); }\n'
        out[f.path] = text
    return out


# --- what the compiler must say ---------------------------------------------------------------

def errors(files):
    """{(file, kind of error, name, file of a missing import)} of the whole program."""
    out = set()
    for i in loaded(files):
        f = files[i]
        if f.path == STD:
            continue
        out.update((i, "defined twice", name, None) for name in clashes(files, i))
        for use in f.uses:
            found = meaning(files, i, use)
            if isinstance(found, list):
                out.update((i,) + e for e in found)
    return out


def output(files, i=0):
    """What the program prints."""
    out = "%d\n" % sum(use_text(files, i, k)[2] for k in range(len(files[i].uses)))
    return out + "".join(output(files, j) for j, _ in runs(files, i))


MESSAGES = [("defined twice", r"'(\w+)' is already defined at"), ("two", r"'(\w+)' can mean two declarations here"),
            ("declared twice", r"'(\w+)' is declared at"), ("not public", r"'(\w+)' is no public"),
            ("needs the import's name", r"'(\w+)' is a name of an import here; write m"),
            ("not imported", r"'(\w+)' is in (\S+), which this file does not import"), ("private", r"'(\w+)' is private to"),
            ("name of an import", r"'(\w+)' is the name of an import here; give this one another name"),
            ("private in public", r"the public '\w+' uses '(\w+)', which is private to this file")]


def reported(files, text):
    """(the errors in the compiler's output as errors() gives them, lines that are none of them)."""
    number = {f.path: i for i, f in enumerate(files)}

    def file_of(path):
        path = posixpath.normpath(path.replace("\\", "/"))
        return number.get(STD if path.endswith("/" + STD) else path)

    found, other = set(), []
    for line in text.splitlines():
        m = re.match(r"(\S+?):\d+:\d+: error: (.*)", line)
        for kind, pattern in MESSAGES if m else ():
            e = re.match(pattern, m[2])
            if e:
                found.add((file_of(m[1]), kind, e[1], file_of(e[2]) if kind == "not imported" else None))
                break
        else:
            other.append(line)
    return found, other


def same_errors(want, got):
    """Each error that the compiler reports is right. It reports a name once per file, and a missing
    import as well."""
    return got <= want and all(any(g[0] == w[0] and (g[2] == w[2] or g[1] == w[1] and g[3] == w[3] is not None) for g in got) for w in want)


def references(files):
    """{(file, name, file of its declaration)} for every use of a global name."""
    out = set()
    for i in loaded(files):
        for form, module, name, arg in files[i].uses:
            if form not in ("hidden", "taken"):
                out.add((i, name, meaning(files, i, [form, module, name, arg])))
            if arg:
                out.add((i, arg[1], meaning(files, i, ["literal", arg[0], arg[1], None])))
    return out


def indexed(files, text):
    """The same out of the JSON of `occ check --symbols`."""
    data = json.loads(text)
    number = {f.path: i for i, f in enumerate(files)}
    paths = [posixpath.normpath(p.replace("\\", "/")) for p in data["files"]]
    names = {name for f in files for name in f.decls}
    out = set()
    for s, f, _, _ in data["refs"]:
        sym = data["symbols"][s]
        if paths[f] in number and paths[f] != STD and sym["parent"] == -1 and sym["name"] in names:
            at = paths[sym["at"][0]]
            out.add((number[paths[f]], sym["name"], number[STD if at.endswith("/" + STD) else at]))
    return out


def smaller(files):
    """The program without one import, declaration or use."""
    for i, f in enumerate(files):
        if f.path == STD: # the compiler reads the real one
            continue
        for part in ("imports", "decls", "uses"):
            for k in list(getattr(f, part)) if part == "decls" else range(len(getattr(f, part))):
                less = copy.deepcopy(files)
                del getattr(less[i], part)[k]
                yield clean(less)
