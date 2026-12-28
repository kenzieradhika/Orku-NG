from run import test, ROOT

cases = []


def add(name, src, out='', status=0, diag=None, stdin='', args=None):
    cases.append(dict(id=name, source=src, stdout=out, status=status,
                      diagnostic=diag, stdin=stdin, args=args or []))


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
add('text-slice-lines', '''use text
s := text.slice("a世界b", 1, 3) else { stop 1 }
out s
empty := text.slice("abc", 3, 3) else { stop 2 }
out len(empty)
ls := text.lines("a\\r\\nb\\n")
out len(ls)
out ls[0]
out ls[1]
out len(text.lines(""))
z := text.lines("\\n")
out len(z)
out len(z[0])
bad := text.slice("abc", 2, 1) else {
    out "slice bad"
    stop 0
}
out "unreachable"''', '世界\n0\n2\na\nb\n0\n1\n0\nslice bad\n')
add('text-slice-bad', '''use text
x := text.slice("abc", 0, 4)''', '', 1, 'R306')
add('file-dir-ops', '''use file
ok := file.mkdir("orku-dir") else { stop 1 }
out file.isDir("orku-dir")
ok = file.write("orku-dir/b.txt", "b") else { stop 2 }
ok = file.write("orku-dir/a.txt", "a") else { stop 3 }
names := file.listDir("orku-dir") else { stop 4 }
out len(names)
out names[0]
out names[1]
ok = file.remove("orku-dir/a.txt") else { stop 5 }
ok = file.remove("orku-dir/b.txt") else { stop 6 }
ok = file.removeDir("orku-dir") else { stop 7 }
out file.exists("orku-dir")''', 'true\n2\na.txt\nb.txt\nfalse\n')
add('file-remove-dir-nonempty', '''use file
ok := file.mkdir("dir-err") else { stop 1 }
ok = file.write("dir-err/a", "a") else { stop 2 }
x := file.removeDir("dir-err")''', '', 1, 'R306')
add('file-list-dir-missing', '''use file
x := file.listDir("no-such-dir-xyz")''', '', 1, 'R306')
add('json-parse', r'''use json
doc := json.parse("{{\"name\":\"Kenzie\",\"age\":18,\"score\":9.5,\"ok\":true,\"none\":null,\"tags\":[\"a\",\"b\"],\"nested\":{{\"x\":1}}}}") else {
    out "parse gagal"
    stop 1
}
out json.kind(doc)
out json.len(doc)
out json.has(doc, "age")
out json.has(doc, "missing")
name := json.asString(json.get(doc, "name")) else { stop 2 }
out name
age := json.asInt(json.get(doc, "age")) else { stop 3 }
out age
score := json.asFloat(json.get(doc, "score")) else { stop 4 }
out score
ok := json.asBool(json.get(doc, "ok")) else { stop 5 }
out ok
out json.kind(json.get(doc, "none"))
tags := json.get(doc, "tags")
out json.len(tags)
tag := json.asString(json.at(tags, 1)) else { stop 6 }
out tag
x := json.asInt(json.get(json.get(doc, "nested"), "x")) else { stop 7 }
out x
out json.get(doc, "missing")
out json.stringify(doc)''', 'object\n7\ntrue\nfalse\nKenzie\n18\n9.5\ntrue\nnull\n2\nb\n1\nnull\n{"age":18,"name":"Kenzie","nested":{"x":1},"none":null,"ok":true,"score":9.5,"tags":["a","b"]}\n')
add('json-array', r'''use json
arr := json.parse("[1, 2, {{\"a\": \"世\"}}]") else { stop 1 }
out json.kind(arr)
out json.len(arr)
out json.stringify(arr)
v := json.parse("3") else { stop 2 }
f := json.asFloat(v) else { stop 3 }
out f''', 'array\n3\n[1,2,{"a":"世"}]\n3.0\n')
add('json-unicode', r'''use json
s := json.parse("\"a\\nb\\u4e16\\u754c\"") else { stop 1 }
txt := json.asString(s) else { stop 2 }
out txt
out json.stringify(s)''', 'a\nb世界\n"a\\nb世界"\n')
add('json-parse-bad', '''use json
x := json.parse("{{bad}}") else {
    out "parse gagal"
    stop 0
}
out x''', 'parse gagal\n')
add('json-parse-fail', '''use json
x := json.parse("[1,]")''', '', 1, 'R306')
add('json-as-int-fail', '''use json
v := json.parse("1.5") else { stop 1 }
x := json.asInt(v)''', '', 1, 'R306')
add('text-pad-words', '''use text
a := text.padStart("42", 5, "0") else { stop 1 }
out a
b := text.padEnd("ab", 5, "世界") else { stop 2 }
out b
c := text.padStart("x", 4) else { stop 3 }
out c
d := text.padStart("long", 2, "!") else { stop 4 }
out d
ws := text.words("  satu dua\\t tiga\\n世界  ")
out len(ws)
out ws[0]
out ws[3]''', '00042\nab世界世\n   x\nlong\n4\nsatu\n世界\n')
add('text-pad-bad', '''use text
x := text.padStart("a", 3, "")''', '', 1, 'R306')
add('text-pad-neg', '''use text
x := text.padEnd("a", -1)''', '', 1, 'R306')
add('file-copy-lines', '''use file
ok := file.write("src.txt", "a\\r\\nb\\n") else { stop 1 }
ok = file.copy("src.txt", "dst.txt") else { stop 2 }
ls := file.lines("dst.txt") else { stop 3 }
out len(ls)
out ls[0]
out ls[1]
out file.exists("dst.txt")''', '2\na\nb\ntrue\n')
add('file-copy-missing', '''use file
ok := file.copy("no-such-src", "dst.txt")''', '', 1, 'R306')
add('file-lines-missing', '''use file
ls := file.lines("no-such-file")''', '', 1, 'R306')

add('math-float', '''use math
out math.floor(2.7)
out math.ceil(2.1)
out math.round(2.5)
out math.round(-2.5)
out math.trunc(-2.9)
out math.abs(-2.5)
out math.min(1.5, 2.5)
out math.max(1.5, 2.5)
out math.clamp(15, 0, 10)
out math.clamp(-0.5, 0.0, 1.0)
r := math.sqrt(9.0) else { stop 1 }
out r
p := math.pow(2.0, 10.0) else { stop 2 }
out p
q := math.pow(2.0, 0.5) else { stop 3 }
out math.round(q * 1000000.0) / 1000000.0
bad := math.sqrt(-1.0) else {
    out "sqrt bad"
    stop 0
}
out "unreachable"''', '2.0\n3.0\n3.0\n-3.0\n-2.0\n2.5\n1.5\n2.5\n10\n0.0\n3.0\n1024.0\n1.414214\nsqrt bad\n')
add('math-pow-fail', '''use math
x := math.pow(-2.0, 0.5)''', '', 1, 'R306')
add('math-pow-domain', '''use math
x := math.pow(0.0, -1.0)''', '', 1, 'R306')
add('time-iso', '''use time
out time.iso(0)
out time.iso(1001)
out time.iso(-1)
ms := time.parseIso("1970-01-01T00:00:01.001Z") else { stop 1 }
out ms
out time.iso(ms)
ms2 := time.parseIso("2024-02-29T23:59:59.000Z") else { stop 2 }
out ms2
out time.iso(ms2)
ms3 := time.parseIso("2024-02-29T23:59:59Z") else { stop 3 }
out ms3
bad := time.parseIso("2023-02-29T00:00:00Z") else {
    out "parse bad"
    stop 0
}
out "unreachable"''', '1970-01-01T00:00:00.000Z\n1970-01-01T00:00:01.001Z\n1969-12-31T23:59:59.999Z\n1001\n1970-01-01T00:00:01.001Z\n1709251199000\n2024-02-29T23:59:59.000Z\n1709251199000\nparse bad\n')
add('time-sleep', '''use time
time.sleep(2)
out time.nowSeconds() > 0''', 'true\n')
add('time-parse-fail', '''use time
x := time.parseIso("not-a-date")''', '', 1, 'R306')
add('text-advanced', r'''use text
out text.trimStart("  a  ")
out text.trimEnd("  a  ")
out text.replaceFirst("a-b-a", "a", "X")
out text.replaceAll("a-b-a", "a", "X")
out text.normalize("  a \t b\n c  ")
out text.compare("a", "b")
out text.compare("b", "a")
out text.compare("a", "a")
out text.equalsIgnoreCase("AbC", "aBc")
out text.equalsIgnoreCase("AbC", "ab")
ls := text.splitLines("x\r\ny\n")
out len(ls)
out ls[0]
out ls[1]
a := text.slice("abcde", -3, -1) else { stop 1 }
out a''', 'a  \n  a\nX-b-a\nX-b-X\na b c\n-1\n1\n0\ntrue\nfalse\n2\nx\ny\ncd\n')
add('list-advanced', '''use list
a := list.min([3, 1, 2]) else { stop 1 }
out a
b := list.max([3, 1, 2]) else { stop 2 }
out b
c := list.min([3.5, 1.5, 2.5]) else { stop 3 }
out c
d := list.max([3.5, 1.5, 2.5]) else { stop 4 }
out d
ins := list.insert([1, 3], 1, 2) else { stop 5 }
out ins[1]
rem := list.removeAt([1, 2, 3], 1) else { stop 6 }
out rem[1]
ch := list.chunk([1, 2, 3, 4, 5], 2) else { stop 7 }
out len(ch)
out len(ch[2])
out ch[2][0]
out list.sortFloat([2.5, 1.5, 3.5])[0]
out list.sortIntDesc([3, 1, 2])[0]
out list.sortStringDesc(["b", "a", "c"])[0]
out list.sortFloatDesc([2.5, 1.5, 3.5])[0]
out list.binarySearch([1, 3, 5, 7], 5)
out list.binarySearch([1, 3, 5, 7], 4)
xs: [Int] := []
bad := list.min(xs) else {
    out "empty min"
    stop 0
}
out "unreachable"''', '1\n3\n1.5\n3.5\n2\n3\n3\n1\n5\n1.5\n3\nc\n3.5\n2\n-1\nempty min\n')
add('list-chunk-fail', '''use list
x := list.chunk([1, 2], 0)''', '', 1, 'R306')
add('list-insert-fail', '''use list
x := list.insert([1, 2], 3, 9)''', '', 1, 'R306')
add('list-remove-fail', '''use list
x := list.removeAt([1, 2], 2)''', '', 1, 'R306')
add('os-args', '''use os
xs := os.args()
out len(xs)
out xs[0]
out xs[1]''', '2\nalpha\nbeta\n', args=['alpha', 'beta'])
add('os-env', '''use os
ok := os.setEnv("ORKU_TEST_ENV", "hello") else { stop 1 }
out ok
v := os.env("ORKU_TEST_ENV") else { stop 2 }
out v
ok = os.unsetEnv("ORKU_TEST_ENV") else { stop 3 }
missing := os.env("ORKU_TEST_ENV") else {
    out "env unset"
    stop 0
}
out "unreachable"''', 'true\nhello\nenv unset\n')
add('os-env-bad', '''use os
ok := os.setEnv("BAD=NAME", "x")''', '', 1, 'R306')
add('random-seeded', '''use random
out random.seed(42)
a := random.int(1, 10) else { stop 1 }
out a
b := random.int(1, 10) else { stop 2 }
out b
c := random.int(-5, 5) else { stop 3 }
out c
out random.bool()
out random.float()
out random.float()''', 'true\n4\n2\n-3\nfalse\n0.03803016854024621\n0.8682280765465323\n')
add('random-int-fail', '''use random
out random.seed(1)
x := random.int(5, 1)''', 'true\n', 1, 'R306')
add('file-walk-glob', '''use file
ok := file.mkdir("tree") else { stop 1 }
ok = file.mkdir("tree/sub") else { stop 2 }
ok = file.write("tree/a.txt", "x") else { stop 3 }
ok = file.write("tree/sub/b.txt", "y") else { stop 4 }
ok = file.write("tree/c.md", "z") else { stop 5 }
w := file.walk("tree") else { stop 6 }
out len(w)
out w[0]
out w[1]
out w[2]
out w[3]
g := file.glob("tree/*.txt") else { stop 7 }
out len(g)
out g[0]
g2 := file.glob("tree/sub/*.txt") else { stop 8 }
out len(g2)
out g2[0]
g3 := file.glob("tree/*") else { stop 9 }
out len(g3)
out g3[0]''', '4\ntree/a.txt\ntree/c.md\ntree/sub\ntree/sub/b.txt\n1\ntree/a.txt\n1\ntree/sub/b.txt\n3\ntree/a.txt\n')
add('file-walk-fail', '''use file
w := file.walk("no-such-dir")''', '', 1, 'R306')
add('file-glob-fail', '''use file
w := file.glob("no-such-dir/*.txt")''', '', 1, 'R306')
add('os-chdir', '''use os
use file
ok := file.mkdir("d") else { stop 1 }
ok = os.chdir("d") else { stop 2 }
ok = file.write("x.txt", "ok") else { stop 3 }
out file.exists("x.txt")''', 'true\n')
add('os-chdir-fail', '''use os
ok := os.chdir("no-such-dir")''', '', 1, 'R306')

add('compound-assign', '''type R { n Int }
type Box { items [Int] }
x := 1
x += 2
x *= 3
x -= 1
x /= 2
x %= 3
out x
s := "a"
s += "b"
s += "c"
out s
f := 1.5
f += 0.25
f *= 2.0
out f
r := R { n: 4 }
r.n += 5
out r.n
b := Box { items: [1, 2, 3] }
b.items[1] += 10
out b.items[1]
c := b
c.items[2] += 5
out b.items[2]
out c.items[2]
n := 1
n += int("4") else {
    out "fail"
    stop 1
}
out n''', '1\nabc\n3.5\n9\n12\n3\n8\n5\n')
add('compound-else-fail', '''x := 1
x += int("bad") else {
    out "gagal"
    stop 3
}
out x''', 'gagal\n', 3)
add('compound-unhandled', '''x := 1
x += int("bad")''', '', 1, 'R306')
add('compound-const', '''K :: 1
K += 1''', '', 2, 'E103')
add('compound-type', '''x := 1
x += 1.0''', '', 2, 'E200')

add('compound-order', '''type Box { xs [Int] }
step(i: Int) -> {
    out i
    give i
}
b := Box { xs: [10, 20] }
b.xs[step(1)] += 5
out b.xs[0]
out b.xs[1]''', '1\n10\n25\n')
add('compound-else-visible', '''x := 1
x += int("bad") else {
    out x
    stop 3
}
out x''', '1\n', 3)
add('compound-else-missing-stop', '''x := 1
x += int("bad") else {
    out x
}''', '', 2, 'E203')
add('error-caret-crlf', '\ufeffx := 1\r\nout\tx / 0\r\n', '', 1, 'R301')

if __name__ == "__main__":
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} extra checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
