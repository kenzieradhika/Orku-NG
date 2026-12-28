"""Run the portable CLI on its own target OS. Pass the absolute or relative executable path."""
from pathlib import Path
import json
import platform
import subprocess
import sys
import tempfile

from regression import cases as regressions
from run import ROOT

cli = Path(sys.argv[1]).resolve()
cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text(encoding='utf-8'))['cases']
print(platform.system(), platform.machine(), cli.name, flush=True)


def invoke(*args, data='', status=0, code=None):
    p = subprocess.run(args, cwd=work, input=data.encode(), capture_output=True, timeout=20)
    assert p.returncode == status, (args, p)
    if code:
        assert p.stderr.startswith(code.encode() + b' '), p
    else:
        assert not p.stderr, p
    return p.stdout


for case in cases + regressions:
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        path = 'main file.ork'
        (work / path).write_bytes(case['source'].encode())
        for name, contents in case.get('files', {}).items():
            assert Path(name).name == name
            (work / name).write_bytes(contents.encode())
        code = case['diagnostic']
        static = (code or '').startswith('E')
        assert not invoke(cli, 'check', path, status=2 if static else 0, code=code if static else None)
        out = invoke(cli, 'run', path, data=case['stdin'], status=case['status'], code=code)
        assert out == case['stdout'].encode(), (case['id'], out)
print(f'{len(cases)} Core and {len(regressions)} regression programs passed in check and run')

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    assert invoke(cli, 'repl', data='x := 7\nx * 9\n') == b'63\n'
    for module in ['web', 'sqlite', 'postgres', 'mysql', 'http']:
        invoke(cli, 'check', '--stdin', 'demo.ork', data=f'use {module}', status=2, code='E022')
    src = work / 'demo.ork'
    src.write_bytes('use file\nout file.create("data.txt", "a\\nb")\nout file.exists("data.txt")'.encode())
    assert invoke(cli, 'run', src) == b'true\ntrue\n'
    assert invoke(cli, 'run', src) == b'false\ntrue\n'
    assert (work / 'data.txt').read_bytes() == b'a\nb'
    invoke(cli, 'build', src, status=2, code='E022')
    assert not (work / 'demo').exists()
    src.write_bytes('x: u64 := 18446744073709551615\nout x\nout 4.25\nout "🌍"'.encode())
    expected = '18446744073709551615\n4.25\n🌍\n'.encode()
    assert invoke(cli, 'run', src) == expected
    for _ in range(2):
        invoke(cli, 'build', '--target', 'wasm', src)
        assert invoke('node', ROOT / 'tools/run-wasm.mjs', 'demo.wasm') == expected
    assert not list(work.glob('.orku-*'))
    print('REPL, unsupported operations, binary file I/O, 64-bit values and WebAssembly passed')
    src.write_bytes(b'use json\nout 0.00000001\nout 123456789012345678901.0\nout valueOr(json.decode("1.25e2", 0.0), 0.0)\nout present(json.decode("1e9999", 0.0))')
    assert invoke(cli, 'run', src) == b'0.00000001\n123456789012345683968.0\n125.0\nfalse\n'
    print('Decimal formatting and JSON exponent checks passed')
