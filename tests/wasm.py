"""Differential tests for the direct WebAssembly emitter and JS host."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
cli = root / 'orku'
runner = root / 'tools/run-wasm.mjs'


def run(*args, status=0, env=None, stdin=""):
    p = subprocess.run(args, cwd=work, capture_output=True, text=True, timeout=10, env=env, input=stdin)
    assert p.returncode == status, (args, p)
    return p


def compile_wasm(*opts, status=0):
    return run(cli, 'build', '--target', 'wasm', 'sample.ork', *opts, status=status, env={'PATH': ''})


def parity(program, status=0):
    source.write_text(program)
    ref = run(cli, 'run', source, status=status)
    compile_wasm()
    assert target.read_bytes().startswith(b'\0asm\1\0\0\0')
    actual = run('node', runner, target, status=status)
    assert actual.stdout == ref.stdout, (program, ref, actual)
    assert actual.stderr.strip() == (ref.stderr.split()[0] if ref.stderr else ''), (ref, actual)


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    source = work / 'sample.ork'
    target = work / 'sample.wasm'
    parity("""xs := [[1], [2]]
ys := xs + xs
ys[0][0] = 9
out xs[0][0]
out ys[0][0]
out ys[2][0]
empty: [[Int]] := []
ys = empty + ys + []
out len(ys)
""")
    parity((root / 'examples/wasm.ork').read_text())
    parity('''out "Halo 🌍"
nama := "Magelang"
out "Kota {nama}"
out nama + "!" == "Magelang!"
out "" != nama
out "é" != "é"
out "\ufeffhalo"
''')
    parity('''jumlah := 0
3 times {
    1 .. 4 each n {
        when n == 2 { next }
        when n == 4 { break }
        jumlah = jumlah + n
    }
}
loop {
    when jumlah <= 10 { break }
    jumlah = jumlah - 1
}
out jumlah
3 .. 1 each n { out n }
9223372036854775806 .. 9223372036854775807 each n { out n }
''')
    parity('''fib(n: Int): Int -> {
    when n < 2 { give n }
    give fib(n - 1) + fib(n - 2)
}
salin[T](x: T): T -> x
out fib(12)
out salin("Halo")
out salin(false)
out salin(64)
''')
    parity('''b := false
out b and (1 / 0 == 0)
out not b or (1 / 0 == 0)
b = not b
out "{b}"
check b {
    true => out "iya"
    _ => out "tidak"
}
''')
    parity('''x := -27
y := 5
out x + y
out x - y
out x * y
out x / y
out x % y
out -x
out x < y
out x <= y
out x > y
out x >= y
out x != y
out x == y
out -9223372036854775808 % -1
''')
    parity('out "selesai"\nstop 12\nout 17', 12)
    parity('out "' + '🙂' * 17000 + '"')
    for bad in ['out 9223372036854775807 + 1', 'out -9223372036854775808 - 1',
                'out -9223372036854775808 / -1', 'out 9223372036854775807 * 2',
                'x := -9223372036854775808\nout -x', 'out 7 / 0', 'out 3 % 0',
                '(-1) times { out 1 }', 'stop 126']:
        parity(bad, 1)

    previous = target.read_bytes()
    for unsupported in ['wait 1ms', 'raise "stop"']:
        source.write_text(unsupported)
        assert 'E021' in compile_wasm(status=2).stderr
        assert target.read_bytes() == previous
    source.write_text('out 42')
    compile_wasm('-o', 'other.wasm')
    compile_wasm()
    assert target.read_bytes() == (work / 'other.wasm').read_bytes()
    run(cli, 'build', 'sample.ork')
    for path in ['sample', 'sample.ork', 'unrelated', 'link']:
        if path == 'unrelated':
            (work / path).write_text('untouched')
        if path == 'link':
            (work / path).symlink_to(target)
        before = (work / path).read_bytes()
        compile_wasm('-o', path, status=1)
        assert (work / path).read_bytes() == before
    run(cli, 'build', 'sample.ork', '-o', 'sample.wasm', status=1)
    assert not list(work.glob('.orku-*'))
    print('WebAssembly parity, runtime errors, deterministic builds and output guards passed')

    parity('''use math
use string
out math.sign(-3)
out math.sign(0)
out math.sign(8)
out math.abs(-32)
out math.min(9, -18)
out math.max(9, -18)
out string.at("a🙂b", 1)
out string.trim("  kopi  ")
out string.lower("ABCÉ")
out string.upper("abcé")
out string.contains("kopi", "pi")
out 12ms
''')
    parity('use string\nout string.at("🙂", 1)', 1)
    parity('use math\nout math.abs(-9223372036854775808)', 1)

    for name in ['nilai', 'order']:
        parity((root / f'examples/{name}.ork').read_text())
    parity("""struct Grup { daftar [Int] }
a := [Grup { daftar: [2, 3] }]
b := a
b[0].daftar[1] = 9
out a[0].daftar[1]
out b[0].daftar[1]
a[0].daftar each n {
    a[0].daftar[1] = 10
    out n
}
out len(a)
x: Option[[Int]] := none()
out present(x)
x = some([1, 9])
out valueOr(x, [0])[1]
out present(x)
""")
    parity("""a := 1.5
b := -2.25
out a + b
out a - b
out a * b
out a / b
out -b
out a >= b
out a < b
out a == b
out a != b
out 0.00000001
out 123456789012345678901.0
out -0.0
""")
    parity('out 1.0 / -0.0', 1)
    parity('a := 1' + '0' * 200 + '.0\nout a * a', 1)
    parity('n: u64 := 18446744073709551615\nout n\nout n > 2\nout n / 3')
    parity('n: i8 := -128\nout -n', 1)
    parity('n: u16 := 0\nout n - 1', 1)
    parity('x := [[0]]\nx[0][-1] = 5', 1)
    parity('x := int("+-1")', 1)
    parity('x := int("9223372036854775808")', 1)
    parity('x := int("+0008")\nout x')

    import json
    cases = json.loads((root / 'tests/Orku-cases-v0.1.json').read_text())['cases']
    executed = rejected = 0
    for case in cases:
        source.write_text(case['source'])
        if (case['diagnostic'] or '').startswith('E'):
            assert compile_wasm(status=2).stderr.startswith(case['diagnostic'] + ' '), case['id']
            rejected += 1
        else:
            compile_wasm()
            flags = []
            for name, contents in case['files'].items():
                assert Path(name).name == name
                (work / name).write_text(contents)
                flags.extend(['--file', name])
            result = run('node', runner, target, *flags, status=case['status'], stdin=case['stdin'])
            assert result.stdout == case['stdout'] and result.stderr.strip() == (case['diagnostic'] or ''), (case['id'], result)
            executed += 1
    assert executed + rejected == len(cases)
    print(f'Core suite in Wasm: {executed} executed, {rejected} static diagnostics')
