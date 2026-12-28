"""Compare Orku token boundaries and syntax trees to the C++ frontend, including compiler sources."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

from regression import cases as extra
from run import ROOT

compiler = ROOT / 'bootstrap/compiler'
cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text())['cases'] + extra
samples = [(c['id'], c['source']) for c in cases]
for folder in [compiler, ROOT / 'bootstrap', ROOT / 'examples']:
    samples += [(p.name, p.read_text()) for p in sorted(folder.glob('*.ork'))]
samples += [('edge', s) for s in [
    '', '  // trailing comment', 'out 1 // trailing comment', 'out "世界🙂"\r\n',
    'out 2 +\n 3', 'out 2\n\n |> foo', 'f(\n 1,\n2\n)', 'out "a//b"',
    'out 1..2', 'out 1.0ms', 'out "no end', 'out "bad\\z"', 'pub f', 'unsafe',
    'out 5\n// ignored\nelse { stop 1 }', 'out 1\n\n', 'out 1\n    ',
    'out 1\n    // last line', 'out @', 'out 42abc', 'out 1.2.3', 'out 1\r', 'out 1\r\n',
    'out 1 < 2 < 3', 'out [1,]', 'x :=', 'when true {', 'a[T](v: T): T -> v',
    'x: Option[[Int]] := none()', 'check 5 { _ => { out 1 } }', 'out 1 + 2 * 3',
    'enum E { A, B }', 'out [[1]][0][0]', 'f(x) -> x\n1 |> f |> out',
    'try { raise "test" } catch msg { out msg }', 'together { out 1 }',
    'out A { b: B { c: 42 } }.b.c', 'out 1 +', 'together {\n' + 'f()\n' * 17 + '}',
]]


def invoke(*args, data=b''):
    return subprocess.run(args, cwd=work, input=data, capture_output=True, timeout=25)


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++20', ROOT / 'tests/lexer_reference.cpp',
                    '-o', work / 'reference'], check=True)
    for driver, opts in [('tokens', []), ('parse', ['tree'])]:
        subprocess.run([ROOT / 'orku', 'build', compiler / (driver + '.ork'), '-o', work / driver], check=True)
        for name, source in samples:
            data = source.encode()
            (work / 'input.ork').write_bytes(data)
            ref = invoke('./reference', *opts, data=data)
            result = invoke('./' + driver)
            assert ref.returncode in (0, 2) and result.returncode == ref.returncode, (
                driver, name, result.stderr, result.stdout[-80:], ref.stdout[-80:], source[:80])
            if ref.returncode:
                assert result.stdout.splitlines()[-1:] == ref.stdout.splitlines(), (name, result.stdout[-60:], ref.stdout)
            elif result.stdout != ref.stdout:
                actual, expected = result.stdout.splitlines(), ref.stdout.splitlines()
                offset = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b),
                              min(len(actual), len(expected)))
                raise AssertionError((driver, name, offset, actual[offset:offset+5], expected[offset:offset+5]))
        print(f'Orku {driver} matched C++ for {len(samples)} sources including its own implementation')
