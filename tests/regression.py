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
add('list-ops', '''use list
xs := list.append([1, 2], 3)
ys := list.reverse(xs)
out ys[0]
mid := list.slice(xs, 1, 3) else {
    stop 1
}
out len(mid)
out list.sortInt([3, 1, 2])[0]
out list.sortString(["b", "a", "c"])[0]
out list.contains(xs, 2)
out list.contains(xs, 9)
part := list.slice(xs, 0, 9) else {
    out "slice gagal"
    stop 0
}
out len(part)''', '3\n2\n1\na\ntrue\nfalse\nslice gagal\n')
add('list-slice-bad', '''use list
xs := list.slice([1, 2], 2, 1)
out len(xs)''', '', 1, 'R306')
add('path-ops', '''use path
out path.join("a/", "/b")
out path.join("", "b")
out path.dirname("a/b/c.txt")
out path.dirname("file")
out path.basename("a/b/c.txt")
out path.ext("a/b/c.txt")
out path.ext("a/b/.hidden")
out path.isAbs("/a")
out path.isAbs("a")''', 'a/b\nb\na/b\n.\nc.txt\n.txt\n\ntrue\nfalse\n')
add('hex-ops', '''use hex
out hex.encode("hi")
out hex.encode("世界")
s := hex.decode("6869") else {
    out "decode gagal"
    stop 1
}
out s
w := hex.decode("e4b896e7958c") else {
    stop 2
}
out w
bad := hex.decode("6") else {
    out "hex gagal"
    stop 0
}
out "unreachable"''', '6869\ne4b896e7958c\nhi\n世界\nhex gagal\n')
add('hex-decode-bad', 'use hex\nx := hex.decode("zz")\nout x', '', 1, 'R306')
add('file-remove', '''use file
ok := file.write("hapus.txt", "x") else {
    stop 1
}
when file.exists("hapus.txt") { out "ada" } otherwise { out "tidak" }
ok = file.remove("hapus.txt") else {
    stop 2
}
out file.exists("hapus.txt")''', 'ada\nfalse\n')
add('os-cwd', '''use os
p := os.cwd() else {
    out "cwd gagal"
    stop 1
}
when len(p) > 0 { out "ok" } otherwise { out "bad" }''', 'ok\n')
add('os-env-missing', '''use os
v := os.env("ORKU_MISSING_ENV_XYZ") else {
    out "tidak ada"
    stop 0
}
out v''', 'tidak ada\n')
add('base64-ops', '''use base64
out base64.encode("hi")
out base64.encode("hello world")
d := base64.decode("aGVsbG8gd29ybGQ=") else {
    out "b64 gagal"
    stop 1
}
out d
empty := base64.decode("") else {
    stop 2
}
out len(empty)
out "kosong"''', 'aGk=\naGVsbG8gd29ybGQ=\nhello world\n0\nkosong\n')
add('base64-decode-bad', '''use base64
x := base64.decode("aGVsbG8")
out x''', '', 1, 'R306')
add('url-ops', '''use url
out url.encode("a b/世界?x=1")
u := url.decode("a%20b%2F%E4%B8%96%E7%95%8C%3Fx%3D1") else {
    out "url gagal"
    stop 1
}
out u
bad := url.decode("%zz") else {
    out "url bad"
    stop 0
}
out "unreachable"''', 'a%20b%2F%E4%B8%96%E7%95%8C%3Fx%3D1\na b/世界?x=1\nurl bad\n')
add('url-decode-bad', '''use url
x := url.decode("%")
out x''', '', 1, 'R306')
add('text-extra', '''use text
out text.indexOf("a世界b", "b")
out text.indexOf("abc", "z")
out text.count("aaaa", "aa")
out text.count("abc", "")
parts := text.chars("a世b")
out len(parts)
out parts[1]''', '3\n-1\n2\n0\n3\n世\n')
add('list-concat', '''use list
xs := list.concat([1, 2], [3, 4])
out len(xs)
out xs[3]
out list.concat(["a"], ["b"])[1]''', '4\n4\nb\n')
add('math-extra', '''use math
out math.powInt(2, 10)
out math.powInt(2, 62)
out math.powInt(0, 0)
out math.powInt(-3, 3)
out math.isqrt(144)
out math.isqrt(15)
out math.isqrt(0)''', '1024\n4611686018427387904\n1\n-27\n12\n3\n0\n')
add('math-pow-overflow', 'use math\nout math.powInt(2, 63)', '', 1, 'R302')
add('math-pow-negative', 'use math\nout math.powInt(2, -1)', '', 1, 'R302')
add('math-isqrt-negative', 'use math\nout math.isqrt(-1)', '', 1, 'R302')
add('text-repeat', '''use text
out text.repeat("ab", 3)
out len(text.repeat("x", 0))
out len(text.repeat("", 5))
out text.repeat("世", 2)''', 'ababab\n0\n0\n世世\n')
add('text-repeat-negative', 'use text\nout text.repeat("x", -1)', '', 1, 'R304')
add('list-extra', '''use list
out list.sum([1, 2, 3, 4])
empty: [Int] := []
out list.sum(empty)
flat := list.flatten([[1, 2], [3], []])
out len(flat)
out flat[2]
uniq := list.unique([1, 2, 2, 1, 3])
out len(uniq)
out uniq[2]
out list.indexOf(["a", "b", "c"], "b")
out list.indexOf(["a", "b", "c"], "z")
out list.indexOf([1.5, 2.5], 2.5)
out list.unique([1.5, 2.5, 1.5])[1]
out list.unique(["a", "b", "a"])[1]''', '10\n0\n3\n3\n3\n3\n1\n-1\n1\n2.5\nb\n')
add('list-sum-overflow', 'use list\nout list.sum([9223372036854775807, 1])', '', 1, 'R302')
add('file-extra', '''use file
out file.isDir(".")
out file.isDir("tidak-ada-xyz")
ok := file.write("rename-a.txt", "hello") else {
    out "write gagal"
    stop 1
}
sz := file.size("rename-a.txt") else {
    out "size gagal"
    stop 2
}
out sz
out file.isDir("rename-a.txt")
ok = file.rename("rename-a.txt", "rename-b.txt") else {
    out "rename gagal"
    stop 3
}
out file.exists("rename-a.txt")
out file.exists("rename-b.txt")
bad := file.rename("tidak-ada-xyz", "x") else {
    out "rename missing gagal"
    stop 0
}
out "unreachable"''', 'true\nfalse\n5\nfalse\nfalse\ntrue\nrename missing gagal\n')
add('file-size-missing', '''use file
x := file.size("tidak-ada-xyz")
out x''', '', 1, 'R306')
add('file-size-dir', '''use file
x := file.size(".")
out x''', '', 1, 'R306')

if __name__ == "__main__":
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} extra checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
