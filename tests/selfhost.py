"""An empty-PATH fixed point must also respond to compiler and runtime edits."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]


def run(*args, ok=True, stdin=b''):
    p = subprocess.run(args, cwd=tmp, input=stdin, env={'PATH': ''},
                       capture_output=True, timeout=15)
    assert (p.returncode == 0) == ok, (args, p)
    return p.stdout


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    compiler = (root / 'build/compiler.ork').read_bytes()
    runtime = (root / 'build/runtime.ork').read_bytes()
    (folder / 'cc.ork').write_bytes(compiler)
    (folder / 'rt.ork').write_bytes(runtime)
    run(root / 'orku', 'bootstrap', 'cc.ork', 'rt.ork', 'stage3')
    assert (folder / 'stage3').read_bytes() == (root / 'orku').read_bytes()
    (folder / 'cc.ork').write_bytes(compiler.replace(b'alpha.4-selfhost', b'probe'))
    run('./stage3', 'bootstrap', 'cc.ork', 'rt.ork', 'changed')
    assert b'probe' in run('./changed', '--version')
    (folder / 'cc.ork').write_bytes(compiler)
    (folder / 'rt.ork').write_bytes(runtime.replace(
        b'lineText(render(v))', b'lineText("runtime probe")'))
    run('./changed', 'bootstrap', 'cc.ork', 'rt.ork', 'changedrt')
    (folder / 'main.ork').write_text('out 42\n')
    assert run('./changedrt', 'run', 'main.ork') == b'runtime probe\n'
    assert run('./stage3', 'run', 'main.ork') == b'42\n'
    (folder / 'rt.ork').write_bytes(runtime)
    run('./changedrt', 'bootstrap', 'cc.ork', 'rt.ork', 'restored')
    assert (folder / 'restored').read_bytes() == (root / 'orku').read_bytes()
    (folder / 'main.ork').write_text('use system\np := alloc(64)\nstore(p, 37)\nout load(p)\nrelease(p,64)\n')
    assert run('./stage3', 'run', 'main.ork') == b'37\n'
    run('./stage3', 'build', 'main.ork', '-o', 'standalone')
    (folder / 'main.ork').unlink()
    assert run('./standalone') == b'37\n'
    for f in ('stage3', 'standalone'):
        headers = subprocess.check_output(['readelf', '-lW', folder / f])
        assert all(v not in headers for v in (b'INTERP', b'DYNAMIC', b'RWE'))
print("Self-host fixed point, compiler/runtime mutation, restoration and System ABI passed")

with tempfile.TemporaryDirectory() as tmp:
    tests = [
        ('out 9223372036854775808', 2, b'', b'E201'),
        ('out -9223372036854775809', 2, b'', b'E201'),
        ('out not 3', 2, b'', b'E200'),
        ('out 1 2', 2, b'', b'E010'),
        ('stop', 0, b'', b''),
        ('n: u64 := 18446744073709551615\nout n', 0, b'18446744073709551615\n', b''),
        ('n: u64 := 18446744073709551615\nout n+1', 1, b'', b'R302'),
    ]
    for source, status, expected, code in tests:
        Path(tmp, 'input.ork').write_text(source)
        proc = subprocess.run([root/'orku','run','input.ork'], cwd=tmp,
                              capture_output=True, env={'PATH': ''}, timeout=10)
        assert (proc.returncode, proc.stdout, proc.stderr[:4]) == (status, expected, code), proc
print('Integer limits, bare stop, boolean typing and syntax regressions passed')
