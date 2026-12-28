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

if __name__ == "__main__":
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} extra checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
