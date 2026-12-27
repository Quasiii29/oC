"""Every operation on every kind of value: indexing, reading through, arithmetic, conditions and
assignments on numbers, strings, slices, arrays, structs, pointers, enums and error unions, that
come from variables, calls with inferred types, fields and pointers. Most programs are wrong. What
the compiler accepts without `unsafe` has to build on both backends, end without a crash and print
the same. The native backend used to take a number for an address in x[i] and *x."""

import random

HEAD = """import "std/mem.oc";
enum E { No, Yes }
struct P { a: i64, b: [2]i32, s: []i32 }
struct G<T> { v: T }
fn same<T>(v: T) -> T { return v; }
fn view<T>(v: []T) -> []T { return v; }
fn wrap<T>(v: T) -> G<T> { return G<T> { v: v }; }
fn may(v: i64) -> i64!E { if v > 6 { return Err(E.No); } return Ok(v); }
fn take(a: i64, b: i64) -> i64 { return a + b; }
fn name(e: E) -> string { match e { No => { return "no"; } Yes => { return "yes"; } } }
fn main() {
    let mut nums: [4]i32 = [4, 5, 6, 7];
    let mut raw: [4]u8 = [65, 66, 67, 68];
    let mut n: i32 = 3;
    let mut p0: P = P { a: 1, b: [2, 3], s: nums[1..] };
    let text: string = "word";
"""
KINDS = [("i64", "5"), ("u8", "5"), ("i32", "1"), ("usize", "1"), ("f64", "1.5"), ("f32", "0.5"), ("bool", "true"),
         ("string", '"abc"'), ("[]i32", "nums[..]"), ("[3]i32", "[4, 5, 6]"), ("[4]u8", "raw"), ("P", "p0"),
         ("G<i64>", "wrap(5)"), ("G<[]i32>", "wrap(nums[1..])"), ("E", "E.Yes"), ("i64!E", "may(3)"), ("*i32", "&n"),
         ("*mut i32", "&mut n"), ("*mut [4]i32", "&mut nums"), ("*[4]u8", "&raw"), ("*P", "&p0"), ("*string", "&text"),
         ("*[]i32", "&p0.s"), ("MutBytes", "bytes_from_array(&mut raw)")]
FORMS = ["%s[1]", "%s[0]", "%s[9]", "%s[0..1]", "%s[1..]", "%s[..]", "*%s", "(*%s)", "(%s)", "-%s", "~%s", "!%s", "%s.a", "%s.b",
         "%s.s", "%s.v", "%s.len", "%s.ptr", "&%s", "&mut %s", "same(%s)", "view(%s)", "wrap(%s).v", "same<i64>(%s)",
         "take(%s, 1)", "(may(%s) catch 2)", "(%s catch 3)", "nums[%s]", "text[%s..]", "(%s + 1)", "(%s * 2)", "(%s < 2)",
         "(%s == 1)", "(%s & 1)", "(%s << 1)", "(%s && true)", "(1.5 * %s)", "%s.as(i32)", "%s.as(u8)", "%s.as(f64)",
         "%s.as(bool)", "%s.as(string)", "%s.as(E)", "%s.as(*i64)", "%s.as(*mut u8)", "%s.as([]i32)"]
PLACES = ["print(@);", "print(@, 1, @);", 'write("v", @);', "let y = @; print(1);", "let y: i64 = @; print(y);", "let y: E = @; print(name(y));", "print(name(@));", "let y: i32 = @; print(y);", "let y: string = @; print(y);",
          "let y: []i32 = @; print(y.len);", "let y: *i64 = @; print(*y);", "let y: *i32 = @; print(*y);", "let y: *u8 = @; print(*y);",
          "@ = 1; print(1);", "@ = @; print(1);", "@ = 0.5; print(1);", '@ = "s"; print(1);', "if @ { print(1); }",
          "while @ { print(1); break; }", "for c in @ { print(c); }", "for i in 0..@ { print(i); if i > 5 { break; } }",
          "match @ { Yes => { print(1); } No => { print(2); } }", "match @ { Ok(v) => { print(v); } Err(e) => { print(9); } }",
          "defer print(@);", "nums[1] = @; print(nums[1]);", "p0.a = @; print(p0.a);", "let q: P = P { a: @, b: [1, 2], s: nums[..] }; print(q.a);",
          "let q: [2]i64 = [@, 1]; print(q[0]);", "let q = same(@); print(q);", "let q = view(@); print(q[1]);", "print(@ == @);", "print(take(1, @));",
          "let y = @; print(y[9]);", "let y = @; print(y.len);", "let y = @; for c in y { print(c); }", "let y = @; let z = y[1..]; print(z[0]);",
          "let mut y = @; y[0] = 9; print(@[0]);", "let mut y = @; y.a = 9; print(@.a);"]


def generate(seed, attempt):
    rnd = random.Random(seed * 100 + attempt)
    kind, value = rnd.choice(KINDS)
    x = "x"
    for _ in range(rnd.choice([1, 1, 2, 2, 3])):
        x = rnd.choice(FORMS) % x
    first = rnd.choice(["let mut x: %s = %s;" % (kind, value)] * 2 + ["let x = same<%s>(%s);" % (kind, value), "let mut x = %s;" % value])
    return HEAD + "    " + first + "\n    " + rnd.choice(PLACES).replace("@", x) + "\n}\n"
