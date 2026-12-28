"""Check the Orku frontend without executing the programs that it examines."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from regression import cases as extra
from run import ROOT

compiler = ROOT / 'bootstrap/compiler'
cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text())['cases'] + extra
samples = [(c['id'], c['source']) for c in cases]
samples += [(name, (ROOT / 'examples' / (name + '.ork')).read_text()) for name in ['order', 'wasm', 'tasks']]
samples += [('types', s) for s in [
    'out 1 + true', 'when false { out 1 + true }', 'when false { out missing }',
    'n: u64 := 18446744073709551616', 'out -9223372036854775808', 'out -9223372036854775809',
    'n: i8 := -129', 'x: u16 := 65535', 'x: i32 := 2147483648', 'x: u32 := 4294967296',
    'a := [1] + [false]', 'x: [Int] := []', 'x := 5\nout x[1]', 'out [1][true]',
    'out "{missing}"', 'x := true\nx = "bad"', 'a :: 3\nb :: 1 / (a - 3)',
    'f(a: Int): Int -> false', 'f(x: Int): Int -> { when x > 0 { give 2 } otherwise { give x } }',
    'a := int("2") else { out "no" }', 'out int("2")', 'give 1', 'out none()',
    'enum A { X, Y }\ncheck A.X { A.X => out 1 }', 'enum A { X, X }',
    'enum A { X }\nout A.Y', 'enum A { X }\nenum B { X }\nout A.X == B.X',
    'enum A { X }\ncheck A.X {\nA.X => out 1\nA.X => out 2\n}',
    'enum A { X }\na := A.X\nout a.X', 'x: Option[Int] := some(true)',
    'out valueOr(some(1), false)', 'out present([1])', 'sama[T](a: T, b: T): T -> a\nout sama(1, true)',
    'id[T](x: T): T -> true\nout id(1)', 'struct A { x Int }\nf(a: A) -> a.x\nout true.f()',
    'salah[T](a: Int): Int -> a', 'x: Option[u8] := some(255)\nout valueOr(x, 0)',
    'pilih[T](v: T): T -> {\n salinan: T := v\n give salinan\n}\nout pilih(42)',
    'use file\nout file.create("forbidden", "side effect")',
    'use "lib/util.ork"\nout twice(4)', 'use "cycle.ork"', 'use "side.ork"',
]]


def verify(label, source):
    (work / 'input.ork').write_bytes(source.encode())
    ref = subprocess.run([ROOT / 'orku', 'check', 'input.ork'], cwd=work,
                         capture_output=True, timeout=20)
    actual = subprocess.run([work / 'checker'], cwd=work, env={'PATH': ''},
                            capture_output=True, timeout=120)
    expected = ref.stderr.split()[:1]
    assert ref.returncode in (0, 2)
    assert actual.returncode == ref.returncode and not actual.stderr and actual.stdout.split() == expected, (
        label, source[:150], ref.stderr[:160], actual.stdout[:160], actual.stderr[:160])
    assert not (work / 'forbidden').exists()


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    subprocess.run([ROOT / 'orku', 'build', compiler / 'check.ork', '-o', work / 'checker'], check=True)
    (work / 'lib').mkdir()
    (work / 'lib/util.ork').write_text('use "inner.ork"\ntwice(n: Int): Int -> add(n, n)')
    (work / 'lib/inner.ork').write_text('add(a: Int, b: Int): Int -> a + b')
    (work / 'cycle.ork').write_text('use "input.ork"')
    (work / 'side.ork').write_text('out "not a definition"')
    for name, source in samples:
        verify(name, source)
    print(f'Orku checker matched C++ on {len(samples)} inputs including {len(cases)} Core and regression cases')
    for path in compiler.glob('*.ork'):
        shutil.copy(path, work)
    verify('checker', (compiler / 'check.ork').read_text())
    print('Orku checker verified its own modular source')
