"""Rebuild the compiler from Orku sources and run programs without the C++ CLI."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import json
import os
import shutil
import subprocess
import sys

from regression import cases as regressions
from run import ROOT

node = shutil.which("node")
assert node, "Node.js is required"
sources = ROOT / "bootstrap/compiler"
runtime = ROOT / "runtime/orku-runtime.cjs"
cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text())['cases']


def execute(cwd, *args, data=b'', timeout=30):
    return subprocess.run(args, cwd=cwd, input=data, capture_output=True,
                          env={'PATH': '', 'HOME': str(cwd)}, timeout=timeout)


def compile_source(cwd, *args, timeout=30):
    result = execute(cwd, *args, data=b'compiler.ork\n', timeout=timeout)
    assert result.returncode == 0 and not result.stderr, (result.stdout[:160], result.stderr[:600])
    assert result.stdout.startswith(b'"use strict";'), result.stdout[:160]
    return result.stdout


def bootstrap(work):
    # Only the first step needs the existing Orku compiler.
    for path in sources.glob('*.ork'):
        shutil.copyfile(path, work / path.name)
    shutil.copyfile(runtime, work / runtime.name)
    stage0 = work / 'stage0'
    subprocess.run([ROOT / 'orku', 'build', sources / 'compiler.ork', '-o', stage0],
                   cwd=work, timeout=45, check=True)
    first = compile_source(work, stage0, timeout=180)
    stage0.unlink()
    previous = work / 'stage1.cjs'
    previous.write_bytes(first)
    for generation in (2, 3):
        code = compile_source(work, node, previous)
        assert code == first, f'compiler changed at generation {generation}'
        previous = work / f'stage{generation}.cjs'
        previous.write_bytes(code)
    print('Stage 1/2/3 identical:', len(first), 'bytes, SHA-256', hashlib.sha256(first).hexdigest(), flush=True)
    # Ensure the bootstrap is actually sensitive to the emitter source.
    emitter = work / 'emit.ork'
    original = emitter.read_text()
    modified = original.replace('const $=require', 'const  $=require')
    assert modified != original
    emitter.write_text(modified)
    alternate = compile_source(work, node, previous)
    assert alternate != first and b'const  $=require' in alternate
    emitter.write_text(original)
    (work / 'alternate.cjs').write_bytes(alternate)
    # The changed compiler still emits its modified header while rebuilding
    # the original source. That rebuilt compiler then restores byte parity.
    restored = compile_source(work, node, work / 'alternate.cjs')
    assert restored == first.replace(b'const $=require', b'const  $=require', 1)
    (work / 'restored.cjs').write_bytes(restored)
    assert compile_source(work, node, work / 'restored.cjs') == first
    print('Modified emitter rebuilt and restored the original compiler')
    return previous


def verify(compiler, case):
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        (work / 'input.ork').write_bytes(case['source'].encode())
        for name, contents in case.get('files', {}).items():
            assert Path(name).name == name
            (work / name).write_bytes(contents.encode())
        result = execute(work, node, compiler, data=b'input.ork\n')
        code = case.get('diagnostic') or ''
        if code.startswith('E'):
            assert (result.returncode, result.stdout, result.stderr) == (2, (code+'\n').encode(), b''), (
                case['id'], result.stdout[:120], result.stderr[:300])
            return False
        assert result.returncode == 0 and not result.stderr, (case['id'], result.stdout[:120], result.stderr[:300])
        (work / 'program.cjs').write_bytes(result.stdout)
        (work / 'input.ork').unlink()
        shutil.copyfile(runtime, work / runtime.name)
        actual = execute(work, node, work / 'program.cjs', data=case.get('stdin', '').encode())
        assert (actual.returncode, actual.stdout, actual.stderr) == (
            case['status'], case['stdout'].encode(), (code+'\n').encode() if code else b''), (
                case['id'], actual.returncode, actual.stdout[:150], actual.stderr[:400])
        return True


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    compiler = bootstrap(work)
    for title, suite in [('Core', cases), ('regression', regressions)]:
        ran = sum(verify(compiler, case) for case in suite)
        print(f'{title}: {ran} executed, {len(suite) - ran} rejected as required', flush=True)
    more = [
        dict(id='order', source=(ROOT / 'examples/order.ork').read_text(),
             status=0, stdout='Buku\nSudah dibayar\n20000\n17500\n'),
        dict(id='import', source='use "twice.ork"\nout twice(9)',
             files={'twice.ork': 'twice(n: Int): Int -> n * 2'}, status=0, stdout='18\n'),
        dict(id='escape', source=r'out "🧋 ${{n}} \"quoted\""',
             status=0, stdout='🧋 ${n} "quoted"\n'),
        dict(id='narrow-reassignment', source='n: u8 := 0\nn = 255\nout n + 1',
             status=1, stdout='', diagnostic='R302'),
        dict(id='nested-copy', source='a := [[1]]\nb := a + a\nb[0][0] = 3\nout a[0][0]\nout b[1][0]',
             status=0, stdout='1\n1\n'),
        dict(id='unsupported', source='wait 1ms', status=2, stdout='', diagnostic='E020'),
    ]
    for case in more:
        verify(compiler, case)
    print('Imports, methods, Option, enum, escaping, narrowing, value semantics and target rejection passed')
    if len(sys.argv) == 2:
        dest = Path(sys.argv[1])
        dest.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(compiler, dest / 'orku.cjs')
        shutil.copyfile(runtime, dest / runtime.name)
