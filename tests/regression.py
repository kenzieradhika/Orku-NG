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
# These cases exercise lowering and widths in the self-hosted compiler.
frontend_cases = cases.copy()
# Failed conversions return a null result until consumed or handled by else.
for name, src in [
    ('read', 'out [7][int("bad")]'),
    ('write', 'xs := [7]\nxs[int("bad")] = 9'),
    ('overflow', 'out [7][int("9223372036854775808")]'),
    ('base', 'use list\nout list.slice([7], 0, 2)[0]'),
    ('field', 'use list\ntype Row { xs [Int] }\nr := Row { xs: list.slice([7], 0, 2) }\nout r.xs[0]'),
    ('item', 'xs := [int("bad")]\nout len(xs)'),
    ('left', 'out int("bad") + 1'),
    ('right', 'out 1 + int("bad")'),
    ('negate', 'out -int("bad")'),
    ('length', 'use list\nout len(list.slice([7], 0, 2))'),
    ('times', 'int("bad") times { out 1 }'),
    ('option', 'out some(int("bad"))'),
    ('stop', 'stop int("bad")'),
]:
    add('missing-' + name, src, '', 1, 'R306')
add('index-min', 'out [7][int("-9223372036854775808")]', '', 1, 'R303')
add('index-max-write', 'xs := [7]\nxs[9223372036854775807] = 9', '', 1, 'R303')
add('index-valid', 'xs := [7, 8]\nxs[int("1")] = 9\nout xs[1]', '9\n')
add('index-recover', 'i := int("bad") else { out "fallback"\nstop 0 }\nout [7][i]', 'fallback\n')

add('boolean-method', 'always(a: Bool): Bool -> true\nout not false.always()', 'false\n')
add('line-boundary', 'out 2\n-1 |> out', '2\n-1\n')
add('method-precedence', 'dua(n: Int): Int -> n * 2\nout 1 + 2.dua()', '5\n')
add('string-method', 'twice(s: String): String -> s + s\nout "a" + "b".twice()', 'abb\n')
add('duration-limit', 'out 9223372036854775s', '9223372036854775000ms\n')
add('duration-overflow', 'out 9223372036854776s', '', 2, 'E201')
add('unsigned-div', '''n: u64 := 18446744073709551615
d: u64 := 9223372036854775808
out n / 3
out n % 3
out n / d
out n % d
out d / n
out d % n
out n / 1
out n % 9223372036854775807''',
    '6148914691236517205\n0\n1\n9223372036854775807\n0\n9223372036854775808\n18446744073709551615\n1\n')
add('unsigned-zero', 'n: u64 := 18446744073709551615\nout n / 0', '', 1, 'R301')
# Day 2. Invalid operands must fail before executing any output.
for name, source in [
    ('times-bool', 'true times { break }'),
    ('times-text', '"x" times { break }'),
    ('each-bool', 'true each n { break }'),
    ('index-bool', 'out [1,2][true]'),
    ('index-write-bool', 'x := [1,2]\nx[false] = 9'),
    ('unary-bool', 'out -true'),
    ('bool-sum', 'out true + true'),
    ('bool-order', 'out true < false'),
    ('and-skipped', 'out false and 1'),
    ('or-skipped', 'out true or 1'),
    ('and-left', 'out 1 and true'),
    ('float-modulo', 'out 1.5 % 1.0'),
]:
    add(name, 'out "hidden"\n' + source, '', 2, 'E200')
add('eof-operand', 'out 1 +', '', 2, 'E010')
add('eof-body', 'when true {', '', 2, 'E010')
add('eof-group', 'out (1', '', 2, 'E010')
add('underflow', 'x: u64 := 0\nout x - 1', '', 1, 'R302')
add('min-rem', 'out -9223372036854775808 % -1', '0\n')
add('min-div', 'out -9223372036854775808 / -1', '', 1, 'R302')
add('loop-state', '''0 times { out 0 }
2 times {
    [4,5] each n { out n }
}
9223372036854775806..9223372036854775807 each n { out n }''',
    '4\n5\n4\n5\n9223372036854775806\n9223372036854775807\n')
add('lifetime-scalar', '''n := 0
old := n
100 times {
    temp := [n, n+1]
    n = temp[1]
}
out old
out n''', '0\n100\n')
add('lifetime-range', '''s := 0
1..100 each n { s = s + n }
out s''', '5050\n')
add('lifetime-escape', '''type Row { text String }
rows := [Row {text: "first"}]
prev := rows
3 times { rows[0].text = rows[0].text + "!" }
out prev[0].text
out rows[0].text''', 'first\nfirst!!!\n')
add('lifetime-option', '''x := some([1])
3 times { x = some([5,9]) }
y := valueOr(x,[0])
out y[1]''', '9\n')
add('lifetime-function', '''sum(n: Int): Int -> {
    result := 0
    n times { result = result + 1 }
    give result
}
out sum(11) + sum(5)''', '16\n')
add('lifetime-multiple', '''x := 1
y := 2
4 times {
    y = x
    x = x + 1
}
out x
out y''', '5\n4\n')

add('lifetime-recursion', '''count(n: Int): Int -> {
    when n == 0 { give 0 }
    x := 0
    10 times { x = x + 1 }
    give x + count(n - 1)
}
out count(12)''', '120\n')
add('lifetime-exit', '''n := 0
10 times {
    n = n + 1
    when n == 3 { next }
    when n == 6 { break }
}
out n''', '6\n')

if __name__ == "__main__":
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} extra checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
