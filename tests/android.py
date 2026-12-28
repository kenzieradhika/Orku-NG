"""Test a native Orku CLI in a disposable emulator via adb shell protocol v2."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import uuid

from regression import cases as regressions
from run import ROOT


def adb(*args, data=b'', status=0):
    p = subprocess.run(['adb', '-e', *args], input=data, capture_output=True, timeout=45)
    assert p.returncode == status, (args, p)
    return p


abi = adb('shell', '-T', 'getprop ro.product.cpu.abi').stdout.decode().strip()
print('Android', abi, 'API', adb('shell', '-T', 'getprop ro.build.version.sdk').stdout.decode().strip(), flush=True)
assert abi in ('arm64-v8a', 'x86_64')
remote = '/data/local/tmp/orku-' + uuid.uuid4().hex
cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text(encoding='utf-8'))['cases'] + regressions

with tempfile.TemporaryDirectory() as temp:
    work = Path(temp)
    for i, case in enumerate(cases):
        folder = work / str(i)
        folder.mkdir()
        (folder / 'main.ork').write_bytes(case['source'].encode())
        for name, contents in case.get('files', {}).items():
            assert Path(name).name == name
            (folder / name).write_bytes(contents.encode())
    (work / 'order.ork').write_bytes((ROOT / 'examples/order.ork').read_bytes())
    adb('shell', '-T', 'mkdir ' + remote)
    try:
        adb('push', str(work) + '/.', remote + '/')
        adb('push', sys.argv[1], remote + '/orku')
        adb('shell', '-T', 'chmod 700 ' + remote + '/orku')
        for i, case in enumerate(cases):
            for mode in ('check', 'run'):
                code = case['diagnostic']
                expected = case['stdout'].encode()
                status = case['status']
                if mode == 'check' and not (code or '').startswith('E'):
                    status, expected, code = 0, b'', None
                p = adb('shell', '-T', f'cd {remote}/{i} && ../orku {mode} main.ork',
                        data=case['stdin'].encode(), status=status)
                assert p.stdout == expected, (case['id'], p)
                if code:
                    assert p.stderr.startswith(code.encode() + b' '), (case['id'], p)
                else:
                    assert not p.stderr, (case['id'], p)
        print(f'{len(cases)} Android Core and regression programs passed in check and run')
        adb('shell', '-T', f'cd {remote} && ./orku build --target wasm order.ork')
        adb('pull', remote + '/order.wasm', str(work / 'order.wasm'))
        from wasm import invoke, w, engine
        status, result, err = invoke(w.Module.from_file(engine, work / 'order.wasm'), work)
        assert status == 0 and not err
        assert result == b'Buku\nSudah dibayar\n20000\n17500\n'
        print('Android-generated Wasm executed on WASI host')
    finally:
        adb('shell', '-T', 'rm -rf ' + remote)
