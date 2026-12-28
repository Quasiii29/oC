"""References to the locals of nested blocks, copied through pointers, slices, structs with two of
them, arrays and calls, in branches and loops. A place of the model is a variable or a field; it has
the locals it may lead to on any path. An assignment is wrong if one of them ends before the variable.
The checker used to look at the first reference in a value only, and at the variable a reference was
copied from instead of the local it leads to (#267)."""

import random

SAFE, ESCAPE = "safe", "escape"

HEAD = """struct S { a: *i64, b: *i64 }
fn same(p: *i64) -> *i64 { return p; }
fn pick(a: *i64, b: *i64, c: bool) -> *i64 { if c { return a; } return b; }
fn pair(a: *i64, b: *i64) -> S { return S { a: a, b: b }; }
fn tail(s: []i64) -> []i64 { return s[0..]; }
fn main() {
"""
TYPES = {"p": "*i64", "s": "S", "r": "[2]*i64", "l": "[]i64"}


class Gen:
    """Expressions are (text, places): ("&", x) an address, (v, field) what a place leads to; for a
    struct a pair of such lists. Names start with their kind: x number, c array, and those of TYPES."""

    def __init__(self, rng):
        self.rng, self.n = rng, 0

    def name(self, kind):
        self.n += 1
        return "%s%d" % (kind, self.n)

    def some(self, names, kind):
        found = [v for v in names if v[0] == kind]
        return self.rng.choice(found) if found else None

    def pointer(self, names, depth=0):
        rng = self.rng
        way = rng.choice(["p", "p", "s", "s", "r", "x", "x", "same", "pick"])
        if way in ("same", "pick") and depth < 2:
            t, e = self.pointer(names, depth + 1)
            if way == "same":
                return "same(%s)" % t, e
            u, f = self.pointer(names, depth + 1)
            return "pick(%s, %s, %s)" % (t, u, rng.choice(["true", "false"])), e + f
        v = self.some(names, way)
        if way == "s" and v:
            f = rng.choice("ab")
            return "%s.%s" % (v, f), [(v, f)]
        if way in "pr" and v:
            return (v, [(v, "")]) if way == "p" else ("%s[%d]" % (v, rng.randrange(2)), [(v, "")])
        x = self.some(names, "x")
        return "&" + x, [("&", x)]

    def value(self, names, kind):
        rng = self.rng
        if kind == "p":
            return self.pointer(names)
        if kind == "l":
            v = self.some(names, rng.choice("lc")) or self.some(names, "c")
            if v[0] == "c":
                return v + rng.choice(["[..]", "[0..1]"]), [("&", v)]
            return rng.choice(["%s", "%s[0..]", "tail(%s)"]) % v, [(v, "")]
        v = self.some(names, "s")
        if kind == "s" and v and rng.random() < 0.35:
            return v, ([(v, "a")], [(v, "b")])
        (t, e), (u, f) = self.pointer(names), self.pointer(names)
        if kind == "r":
            return "[%s, %s]" % (t, u), e + f
        return rng.choice(["S { a: %s, b: %s }", "pair(%s, %s)"]) % (t, u), (e, f)

    def block(self, names, depth):
        rng, out, names = self.rng, [], list(names)
        for kind, text in (("x", "let %s: i64 = 5;"), ("c", "let mut %s: [2]i64 = [1, 2];")):
            if kind == "x" or depth == 1 or rng.random() < 0.4:
                v = self.name(kind)
                out.append(("local", v, text % v))
                names.append(v)
        for _ in range(rng.randint(2, 5)):
            way = rng.randrange(12)
            if way < 4:
                kind = rng.choice("pslr")
                v = self.name(kind)
                out.append(("let", v, "") + self.value(names, kind))
                names.append(v)
            elif way < 9:
                v = self.some(names, rng.choice("ppssslr"))
                if v and v[0] == "s" and rng.random() < 0.4:
                    out.append(("set", v, rng.choice("ab")) + self.pointer(names))
                elif v and v[0] == "r":
                    out.append(("set", v, rng.choice(["[0]", "[1]"])) + self.pointer(names))
                elif v:
                    out.append(("set", v, "") + self.value(names, v[0]))
            elif depth < 4:
                if way == 9:
                    out.append(("for", self.name("i"), self.block(names, depth + 1)))
                else:
                    other = self.block(names, depth + 1) if rng.random() < 0.4 else []
                    out.append(("if", self.some(names, "x"), self.block(names, depth + 1), other))
        return out


def render(block, ind="    "):
    out = []
    for s in block:
        if s[0] == "local":
            out.append(ind + s[2])
        elif s[0] == "let":
            out.append("%slet mut %s: %s = %s;" % (ind, s[1], TYPES[s[1][0]], s[3]))
        elif s[0] == "set":
            out.append("%s%s%s = %s;" % (ind, s[1], "." + s[2] if s[2] in ("a", "b") else s[2], s[3]))
        elif s[0] == "for":
            out += ["%sfor %s in 0..2 {" % (ind, s[1])] + render(s[2], ind + "    ") + [ind + "}"]
        else:
            out += ["%sif %s > 3 {" % (ind, s[1])] + render(s[2], ind + "    ")
            out += ([ind + "} else {"] + render(s[3], ind + "    ") if s[3] else []) + [ind + "}"]
    return out


def escapes(block, st, depths, depth, whole):
    """Whether an assignment stores a reference that ends too early. st: place -> locals, changed.
    whole: a struct is one place, as the checker sees it."""
    def leads_to(places):
        return frozenset().union(*[{v} if k == "&" else st[(k, "" if whole else v)] for k, v in places])

    for s in block:
        if s[0] == "local":
            depths[s[1]] = depth
        elif s[0] in ("let", "set"):
            v, field, value = s[1], s[2], s[4]
            if s[0] == "let":
                depths[v] = depth
            if isinstance(value, tuple) and not whole:
                new = {(v, "a"): leads_to(value[0]), (v, "b"): leads_to(value[1])}
            else:
                got = leads_to(value[0] + value[1] if isinstance(value, tuple) else value)
                part = field[:1] == "[" or (whole and field)      # the rest of v stays
                new = {(v, "" if part or whole else field): got | (st[(v, "")] if part else frozenset())}
            if any(depths[t] > depths[v] for got in new.values() for t in got):
                return True
            st.update(new)
        elif s[0] == "if":
            other = dict(st)
            if escapes(s[2], st, depths, depth + 1, whole) or escapes(s[3], other, depths, depth + 1, whole):
                return True
            st.update({k: st[k] | other[k] for k in st if k in other})
        else:
            while True:
                after = dict(st)
                if escapes(s[2], after, depths, depth + 1, whole):
                    return True
                if all(after[k] <= st[k] for k in st):
                    break
                st.update({k: st[k] | after[k] for k in list(st)})
    return False


def generate(seed):
    """(source, label, whether the checker may refuse it: a struct as a whole holds one that ends too early)."""
    block = Gen(random.Random(seed)).block([], 1)
    label = ESCAPE if escapes(block, {}, {}, 1, False) else SAFE
    return HEAD + "\n".join(render(block)) + "\n}\n", label, escapes(block, {}, {}, 1, True)
