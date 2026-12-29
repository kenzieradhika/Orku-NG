"""Differential Core tests with a WASI host. Only the test harness uses Python."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import wasmtime as w
from regression import cases as extra
from run import ROOT

engine = w.Engine()
linker = w.Linker(engine)
linker.define_wasi()


def invoke(module, cwd, args=(), stdin='', allow=True):
    config = w.WasiConfig()
    config.argv = ['orku', *args]
    (cwd/'stdin').write_bytes(stdin.encode())
    config.stdin_file = str(cwd/'stdin')
    config.stdout_file = str(cwd/'stdout')
    config.stderr_file = str(cwd/'stderr')
    if allow:
        config.preopen_dir(str(cwd), '.')
    status = 0
    with w.Store(engine) as store:
        store.set_wasi(config)
        try:
            linker.instantiate(store, module).exports(store)['_start'](store)
        except w.ExitTrap as exc:
            status = exc.code
    return status, (cwd/'stdout').read_bytes(), (cwd/'stderr').read_bytes()


def native(cwd, *args):
    p = subprocess.run([ROOT/'orku', *args], cwd=cwd, env={'PATH': ''},
                       capture_output=True, timeout=15)
    return p.returncode, p.stdout, p.stderr


def check(case, compiler=None):
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder/'main.ork').write_bytes(case['source'].encode())
        for key, data in case.get('files', {}).items():
            (folder/key).write_bytes(data.encode())
        args = ['build','main.ork','--target','wasm']
        result = native(folder, *args) if compiler is None else invoke(compiler, folder, args)
        diag = (case['diagnostic'] or '').encode()
        if not diag.startswith(b'E'):
            assert result == (0,b'',b''), (case['id'],result)
            module = w.Module.from_file(engine, folder/'main.wasm')
            result = invoke(module,folder,case.get('args',[]),case['stdin'])
        else:
            assert not (folder/'main.wasm').exists()
        status, out, err = result
        assert (status, out, err[:4]) == (case['status'],case['stdout'].encode(),diag), (case['id'], result)


cases = json.loads((ROOT/'tests/Orku-cases-v0.1.json').read_text(encoding='utf-8'))['cases'] + extra

if __name__ == '__main__':
    for case in cases:
        check(case)
    print(len(cases),'Wasm cases passed')
