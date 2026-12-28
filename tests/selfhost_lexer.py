"""Compare Orku token boundaries to the C++ frontend, including compiler sources."""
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
]]


def invoke(*args, data=b''):
    return subprocess.run(args, cwd=work, input=data, capture_output=True, timeout=25)


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++20', ROOT / 'tests/lexer_reference.cpp',
                    '-o', work / 'reference'], check=True)
    subprocess.run([ROOT / 'orku', 'build', compiler / 'tokens.ork', '-o', work / 'tokens'], check=True)
    for name, source in samples:
        data = source.encode()
        (work / 'input.ork').write_bytes(data)
        ref = invoke('./reference', data=data)
        result = invoke('./tokens')
        assert ref.returncode in (0, 2) and result.returncode == ref.returncode, (name, result.stderr, source[:80])
        if ref.returncode:
            assert result.stdout.splitlines()[-1:] == ref.stdout.splitlines(), (name, result.stdout[-60:], ref.stdout)
        else:
            assert result.stdout == ref.stdout, (name, result.stdout[:160], ref.stdout[:160])
    print(f'Orku lexer matched C++ for {len(samples)} sources including its own implementation')
