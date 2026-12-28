from run import test, ROOT

cases = []


def add(name, src, out='', status=0, diag=None, stdin=''):
    cases.append(dict(id=name, source=src, stdout=out, status=status,
                      diagnostic=diag, stdin=stdin))


add('example-kasir', (ROOT/'examples/kasir.ork').read_text(),
    'Jumlah buku? Gratis ongkir\nTotal Rp20000\n', stdin='4\n')
add('example-nilai', (ROOT/'examples/nilai.ork').read_text(),
    'Raka mendapat 85\nAyu mendapat 92\n')
add('example-hello', (ROOT/'examples/hello.ork').read_text(), 'Halo dari Orku!\n')
add('nested-break', '''x := 0
loop {
    when true {
        x = 5
        break
    }
}
out x''', '5\n')
add('snapshot', '''xs := [1,2]
xs each x {
    xs[1] = 5
    out x
}
out xs[1]''','1\n2\n5\n')
add('list-write', 'x := [[1]]\nx[0][0] = 9\nout x[0][0]', '9\n')
add('constant-record', 'type A { n Int }\na :: A { n: 1 }\na.n = 5', '', 2, 'E103')
add('overflow', 'out 9223372036854775807 + 1', '', 1, 'R302')
add('division', 'out -9223372036854775808 / -1', '', 1, 'R302')
add('unsigned', 'n: u64 := 18446744073709551615\nout n * n', '', 1, 'R302')
add('pipeline', 'use math\n4\n |> math.max(8)\n |> out', '8\n')
add('early-error', 'out "hidden"\nwhen false { out 1 + true }', '', 2, 'E200')
add('no-side-effects', 'out "hidden"\nstop 10', 'hidden\n', 10)
add('const-short', 'a :: false and (2 / 0 == 1)\nout a', 'false\n')
add('invalid-use', 'use unknown', '', 2, 'E101')
add('bad-input', 'n := ask "" |> int else { stop 5 }\nout n', '', 5, stdin='+-1\n')
add('crlf', '\ufeffout "Halo"\r\nout "世界"\r\n','Halo\n世界\n')
add('comment', 'out "//test" // comment', '//test\n')
add('cyclic', 'type A { item [A] }', '', 2, 'E202')
add('type-error-unused', 'x(a: Int): Int -> false', '', 2, 'E200')
add('builtin-str', '''out str(42)
out str(true)
out str(1.5)
out str(500ms)
out "x" |> str''', '42\ntrue\n1.5\n500ms\nx\n')
add('text-ops', '''use text
out text.trim("  Halo  ")
out text.upper("abc世界")
out text.lower("ABC世界")
out text.contains("halo dunia", "dunia")
out text.starts("halo", "ha")
out text.ends("halo", "lo")
parts := text.split("a,b,c", ",")
out len(parts)
out text.join(parts, "|")
out text.replace("satu dua satu", "satu", "1")''',
    'Halo\nABC世界\nabc世界\ntrue\ntrue\ntrue\n3\na|b|c\n1 dua 1\n')
add('text-split-empty', '''use text
parts := text.split("abc", "") else {
    out "gagal"
    stop 0
}
out len(parts)''', 'gagal\n')
add('file-io', '''use file
ok := file.write("data.txt", "halo") else {
    out "write gagal"
    stop 1
}
ok = file.append("data.txt", "\\n世界") else {
    out "append gagal"
    stop 2
}
when file.exists("data.txt") { out "ada" } otherwise { out "tidak" }
out file.exists("nope.txt")
data := file.read("data.txt") else {
    out "read gagal"
    stop 3
}
out data''', 'ada\nfalse\nhalo\n世界\n')
add('file-write-fail', '''use file
ok := file.write("missing/data.txt", "x") else {
    out "gagal"
    stop 0
}
out "berhasil"''', 'gagal\n')
add('math-extra', '''use math
out math.gcd(48, 18)
out math.gcd(-12, 18)
out math.lcm(4, 6)
out math.lcm(0, 7)
out math.sign(-9)
out math.sign(0)''', '6\n6\n12\n0\n-1\n0\n')
add('math-lcm-overflow', 'use math\nout math.lcm(9223372036854775807, 2)',
    '', 1, 'R302')
add('time-ok', '''use time
a := time.now()
b := time.monotonic()
when a > 0 and b >= 0 { out "ok" } otherwise { out "bad" }''', 'ok\n')
add('str-bad-arg', 'out str([1])', '', 2, 'E200')
add('time-no-import', 'out time.now()', '', 2, 'E101')

if __name__ == "__main__":
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} extra checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
